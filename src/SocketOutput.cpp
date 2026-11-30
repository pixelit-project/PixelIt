#include "FirmwareState.h"
#include "PixelItTransport.h"

#if defined(ESP32)
#include <lwip/sockets.h>
#include <errno.h>

static_assert(WEBSOCKETS_SERVER_CLIENT_MAX == 5, "Review bounded ESP32 output queue budget");

void ResetSocketOutput(uint8_t client, bool enabled)
{
    if (client < 5)
    {
        socketOutput[client].reset();
        socketOutput[client].enabled = enabled;
    }
}

bool SocketOutputEnabled(uint8_t client)
{
    return client < 5 && socketOutput[client].enabled;
}

bool SocketPreviewReady(uint8_t client)
{
    // Preview samples are replaceable; status and acknowledgements take priority.
    return client < 5 && socketOutput[client].previewEnabled && !socketOutput[client].failed && socketOutput[client].initialStep == 0 &&
           socketOutput[client].transportReady && socketOutput[client].size() == 0;
}

static uint8_t PreviewHexDigit(char digit)
{
    return digit <= '9' ? digit - '0' : digit - 'A' + 10;
}

static bool QueueSocketPreview(uint8_t client, const char *data, size_t length)
{
    if (!socketOutput[client].compactPreview || length != _LIVEVIEW_BUFFER_LENGHT)
        return webSocket.sendTXT(client, data, length);

    // Liveview emits six uppercase hex digits per RGB pixel.
    constexpr char alphabet[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    char message[compactLiveviewLength];
    memcpy(message, compactLiveviewPrefix, sizeof(compactLiveviewPrefix) - 1);
    char *output = message + sizeof(compactLiveviewPrefix) - 1;
    const char *pixel = data + _LIVEVIEW_PREFIX_LENGHT;
    for (size_t i = 0; i < MATRIX_WIDTH * MATRIX_HEIGHT; ++i, pixel += 6)
    {
        const uint8_t red = (PreviewHexDigit(pixel[0]) << 4) | PreviewHexDigit(pixel[1]);
        const uint8_t green = (PreviewHexDigit(pixel[2]) << 4) | PreviewHexDigit(pixel[3]);
        const uint8_t blue = (PreviewHexDigit(pixel[4]) << 4) | PreviewHexDigit(pixel[5]);
        *output++ = alphabet[red >> 2];
        *output++ = alphabet[((red & 3) << 4) | (green >> 4)];
        *output++ = alphabet[((green & 15) << 2) | (blue >> 6)];
        *output++ = alphabet[blue & 63];
    }
    *output++ = '"';
    *output = '}';
    return webSocket.sendTXT(client, message, sizeof(message));
}

bool SendSocketPreview(uint8_t client, const char *data, size_t length)
{
    SocketOutputQueue &queue = socketOutput[client];
    const bool wasEmpty = queue.size() == 0;
    const bool queued = QueueSocketPreview(client, data, length);
    // Admission starts with an empty ring and the complete frame fits in it.
    // Until the first TCP write, the whole frame can safely be replaced.
    queue.replaceablePreview = queued && wasEmpty && queue.size() != 0;
    return queued;
}

size_t QueueSocketWrite(uint8_t client, int fd, const uint8_t *data, size_t length)
{
    if (client >= 5 || fd < 0) return 0;
    SocketOutputQueue &queue = socketOutput[client];
    // Keep a failed established client on the nonblocking path until the
    // outer loop retires it. sendFrame may still try its payload after failure.
    if (queue.failed) return 0;
    if (queue.fd >= 0 && queue.fd != fd) queue.reset();
    queue.fd = fd;
    queue.enabled = true;
    if (queue.replaceablePreview)
    {
        queue.consume(queue.size());
        queue.replaceablePreview = false;
        queue.writeLimited = false;
        queue.retryPending = false;
        // Deliver the newest sample again once the reply has drained.
        webSocket.resetPreview(client);
    }
    // Initial state can arrive in a burst larger than the ring. Make bounded
    // nonblocking progress before rejecting; never increase the allocation.
    for (unsigned attempt = 0; attempt < 3 && length <= SocketOutputQueue::capacity &&
         length > SocketOutputQueue::capacity - queue.size(); ++attempt)
    {
        const size_t before = queue.size();
        FlushSocketClient(client);
        if (queue.fd != fd) return 0;
        if (queue.size() == before) break;
        ServiceTransportReceive();
    }
    const bool empty = queue.size() == 0;
    if (!queue.append(data, length))
    {
        RecordSocketWriteError(client, 503, ENOBUFS);
        ::shutdown(fd, SHUT_RDWR);
        queue.reset();
        queue.enabled = true;
        queue.failed = true;
        return 0;
    }
    ++queue.writes;
    queue.transportReady = false;
    if (empty) queue.progress = millis();
    return length;
}

void FlushSocketClient(uint8_t client)
{
    SocketOutputQueue &queue = socketOutput[client];
    if (!queue.size()) return;
    const unsigned long now = millis();
    if (queue.retryPending && now - queue.lastRetry < 4)
        return;

    constexpr size_t normalChunk = 1460;
    constexpr size_t smallChunk = 512;
    const size_t limit = queue.writeLimited ? smallChunk : normalChunk;
    const size_t length = queue.contiguous() < limit ? queue.contiguous() : limit;
    const int sent = ::send(queue.fd, queue.data(), length, MSG_DONTWAIT);
    if (sent > 0)
    {
        ++queue.writes;
        queue.transportReady = false;
        queue.consume(static_cast<size_t>(sent));
        queue.replaceablePreview = false;
        queue.progress = now;
        queue.retryPending = false;
        if (!queue.size())
            queue.writeLimited = false;
        return;
    }

    const int error = sent < 0 ? errno : 0;
    const bool backpressure = error == EAGAIN || error == EWOULDBLOCK;
    if ((error && !backpressure && error != EINTR) || now - queue.progress > 5000)
    {
        RecordSocketWriteError(client, 408, error);
        ::shutdown(queue.fd, SHUT_RDWR);
        queue.reset();
        queue.enabled = true;
        queue.failed = true;
        return;
    }

    // Try smaller writes for this burst and give lwIP time to drain.
    if (backpressure && length > smallChunk)
        queue.writeLimited = true;
    queue.retryPending = true;
    queue.lastRetry = now;
}

void FlushSocketOutput()
{
    ServiceSocketTransportProbe();
    uint8_t previewClients = 0;
    for (uint8_t client = 0; client < 5; ++client)
    {
        if (socketOutput[client].replaceablePreview)
        {
            previewClients |= 1U << client;
            continue;
        }
        FlushSocketClient(client);
        // Keep cleanup outside sendFrame and QueueSocketWrite.
        if (socketOutput[client].failed)
            webSocket.disconnect(client);
        ServiceTransportReceive();
    }
    for (uint8_t client = 0; client < 5; ++client)
    {
        if (!(previewClients & (1U << client)))
            continue;
        FlushSocketClient(client);
        if (socketOutput[client].failed)
            webSocket.disconnect(client);
        ServiceTransportReceive();
    }
}
#endif
