"""Exercise the generated ESP32 upgrade reader with split and stalled headers."""
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

root = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(root))
from transport_patches import patch_esp32_websocket_server

upstream = root / '.pio/libdeps/ESP32_generic/WebSockets/src/WebSocketsServer.cpp'
patched = patch_esp32_websocket_server(upstream.read_text())
state = patched[patched.index('namespace {\nstruct PendingUpgrade'):patched.index('WSclient_t * WebSocketsServerCore::newClient')]
reader = patched[patched.index('void WebSocketsServerCore::handleClientData'):].split('#endif', 1)[0]
program = r'''
#include <cassert>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>
#define WEBSOCKETS_SERVER_CLIENT_MAX 2
#define WEBSOCKETS_TCP_TIMEOUT 5000
#define WEBSOCKETS_YIELD()
#define DEBUG_WEBSOCKETS(...)
uint32_t now;
uint32_t millis() { return now; }
enum { WSC_NOT_CONNECTED, WSC_HEADER, WSC_CONNECTED };

struct String : std::string {
    bool concat(char byte) { push_back(byte); return true; }
};
struct Socket {
    std::string input;
    size_t readCount = 0;
    int available() { return input.size(); }
    int read() {
        assert(!input.empty());
        const unsigned char byte = input.front();
        input.erase(0, 1);
        ++readCount;
        return byte;
    }
};
struct WSclient_t {
    Socket *tcp;
    int status;
    uint8_t num;
};
''' + state + r'''
struct WebSockets {
    static unsigned serviced;
    static void clientDisconnect(WSclient_t *, int) { assert(false); }
    static void handleWebsocket(WSclient_t *client) {
        client->tcp->read();
        ++serviced;
    }
};
unsigned WebSockets::serviced;
struct WebSocketsServerCore {
    Socket sockets[2];
    WSclient_t _clients[2] = {{&sockets[0], WSC_HEADER, 0},
                             {&sockets[1], WSC_CONNECTED, 1}};
    std::vector<std::string> lines;
    bool clientIsConnected(WSclient_t *client) { return client->status != WSC_NOT_CONNECTED; }
    void clientDisconnect(WSclient_t *client) {
        pendingUpgrade[client->num].line = String();
        client->status = WSC_NOT_CONNECTED;
    }
    void clientDisconnect(WSclient_t *client, int) { clientDisconnect(client); }
    void handleHeader(WSclient_t *client, String *line) {
        lines.push_back(*line);
        if (*line == "\r") client->status = WSC_CONNECTED;
    }
    void handleHBPing(WSclient_t *) {}
    void handleHBTimeout(WSclient_t *) {}
    void handleClientData();
};
''' + reader + r'''
int main() {
    WebSocketsServerCore server;
    server.sockets[0].input = "GET / HTTP/1.";
    server.sockets[1].input = "abc";
    server.handleClientData();
    assert(server.lines.empty() && WebSockets::serviced == 1);

    server.sockets[0].input = "1\r\n\r\nx";
    server.handleClientData();
    assert(server.lines == std::vector<std::string>{"GET / HTTP/1.1\r"});
    server.handleClientData();
    assert(server.lines.back() == "\r" && server.sockets[0].input == "x");
    assert(WebSockets::serviced == 3);
    server.handleClientData();
    assert(WebSockets::serviced == 4);

    server._clients[0].status = WSC_HEADER;
    pendingUpgrade[0].started = UINT32_MAX - 100;
    now = pendingUpgrade[0].started + 4999u;
    server.sockets[0].input = std::string(4097, 'a');
    const size_t before = server.sockets[0].readCount;
    server.handleClientData();
    assert(server.sockets[0].readCount - before == 256);
    for (int i = 0; i < 16; ++i) server.handleClientData();
    assert(server._clients[0].status == WSC_NOT_CONNECTED);

    server._clients[0].status = WSC_HEADER;
    server.sockets[0].input.clear();
    ++now;
    server.handleClientData();
    assert(server._clients[0].status == WSC_NOT_CONNECTED);
}
'''
with tempfile.TemporaryDirectory() as directory:
    source = Path(directory) / 'test.cpp'
    binary = Path(directory) / 'test'
    source.write_text(program)
    compiler = shutil.which('clang++') or 'c++'
    subprocess.run([compiler, '-std=c++11', str(source), '-o', str(binary)], check=True)
    subprocess.run([str(binary)], check=True)

print('ESP32 upgrade reader: split lines, concurrent socket service, read budget, limits and timeout passed')
