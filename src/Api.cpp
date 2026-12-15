#include "FirmwareState.h"
#include "Tools.h"
#include "Webinterface.h"
#include "PixelItHttpBody.h"
#include "PixelItTransport.h"
#include <new>

namespace
{
class ScreenJsonBuffer : public DynamicJsonBuffer
{
public:
    bool allocationFailed = false;
    void *alloc(size_t bytes) override
    {
        void *memory = DynamicJsonBuffer::alloc(bytes);
        if (!memory) allocationFailed = true;
        return memory;
    }
};
}

void HandleGetMainPage()
{
    server.sendHeader(F("Connection"), F("close"));
    server.send_P(200, PSTR("text/html"), mainPage);
}

void HandleNotFound()
{
    if (server.method() == HTTP_OPTIONS)
    {
        server.sendHeader(F("Access-Control-Allow-Origin"), "*");
        server.send(204);
    }

    server.sendHeader("Location", "/update", true);
    server.send(302, F("text/plain"), "");
}

bool PublishMqtt(const char *topic, const char *payload, bool retained)
{
    if (!topic || !client.connected())
        return false;
    const size_t needed = MQTT_MAX_HEADER_SIZE + 2 + strlen(topic) + (payload ? strlen(payload) : 0);
    if (needed > MQTT_BUFFER_SIZE)
        return false;
    const uint16_t previousSize = client.getBufferSize();
    if (needed > previousSize && !client.setBufferSize(static_cast<uint16_t>(needed)))
        return false;
    const bool result = client.publish(topic, payload, retained);
    if (client.getBufferSize() != previousSize)
        client.setBufferSize(previousSize);
    return result;
}

bool PrepareBitmapStorage()
{
    if (!bmpArray)
        bmpArray.reset(new (std::nothrow) uint16_t[MAX_BITMAP_PIXELS]());
    return static_cast<bool>(bmpArray);
}

bool PrepareBitmapAnimation(JsonObject &screen)
{
    if (!IsValidBitmapAnimation(screen))
        return false;
    if (screen.containsKey("bitmapAnimation") && !animationBmpList)
    {
#if defined(ESP8266)
        const size_t bytes = MAX_ANIMATION_PIXELS * sizeof(uint16_t);
        if (ESP.getFreeHeap() < bytes + esp8266NetworkHeapReserve ||
            ESP.getMaxFreeBlockSize() < bytes + 64)
            return false;
#endif
        // Allocate while the incoming packet occupies the large heap block.
        // Keeping pixel storage in the remaining heap avoids splitting the
        // contiguous block needed by subsequent HTTP/MQTT/WebSocket packets.
        animationBmpList.reset(new (std::nothrow) uint16_t[MAX_ANIMATION_PIXELS]);
        if (!animationBmpList)
            return false;
    }
    return !screen.containsKey("bitmapAnimation") || PrepareBitmapStorage();
}

void SendWebSocketJson(uint8_t num, const String &payload)
{
#if defined(ESP32)
    // Initial state already supplies these snapshots; avoid periodic bursts
    // while its ordered messages are still draining.
    if (num < 5 && socketOutput[num].initialStep) return;
#endif
    webSocket.sendTXT(num, payload.c_str(), payload.length());
}

void HandleScreen()
{
    if (!server.hasArg("plain"))
    {
        server.send(400, F("application/json"), F("{\"response\":\"Missing request body\"}"));
        return;
    }
    ScreenJsonBuffer jsonBuffer;
#if defined(ESP8266)
    // The server owns a mutable request String; reuse its buffer to avoid a
    // second full copy of the animation in the ESP8266's limited heap.
    String &args = const_cast<String &>(server.arg("plain"));
#else
    String &args = server.screenBody();
#endif
    struct ReleaseRequestBody
    {
        String &body;
        // A null C string releases retained receive capacity on both cores.
        ~ReleaseRequestBody() { body = static_cast<const char *>(nullptr); }
    } releaseBody{args};
    char *payload = args.begin();
    if (!PackAnimationData(payload, args.length()))
    {
        server.send(406, F("application/json"), F("{\"response\":\"Invalid animation data\"}"));
        return;
    }
    JsonObject &json = jsonBuffer.parseObject(payload);
#if defined(ESP8266) || defined(ESP32)
    SampleHttpUploadMemory();
#endif
    server.sendHeader(F("Connection"), F("close"));
    server.sendHeader(F("Access-Control-Allow-Origin"), "*");

    const bool valid = json.success() && IsValidBitmapAnimation(json);
    if (valid && !PrepareBitmapAnimation(json))
    {
#if defined(ESP8266) || defined(ESP32)
        httpUploadStats.status = 503;
#endif
        server.send(503, F("application/json"), F("{\"response\":\"Insufficient memory for animation storage\"}"));
        return;
    }
    if (valid)
    {
        Log(F("HandleScreen"), "Incoming JSON length: " + String(json.measureLength()));
        CreateFrames(json);
#if defined(ESP8266) || defined(ESP32)
        SampleHttpUploadMemory();
#endif
        // Release the large input before acknowledging the command, so the
        // sender cannot overlap its next request with this retained buffer.
        args = static_cast<const char *>(nullptr);
        server.send(200, F("application/json"), F("{\"response\":\"OK\"}"));
    }
    else
    {
        const int status = jsonBuffer.allocationFailed ? 503 : 406;
#if defined(ESP8266) || defined(ESP32)
        httpUploadStats.status = status;
#endif
        server.send(status, F("application/json"), jsonBuffer.allocationFailed ?
                    F("{\"response\":\"Insufficient memory for screen JSON\"}") :
                    F("{\"response\":\"Not Acceptable\"}"));
    }
}

void HandleSetConfig()
{
    DynamicJsonBuffer jsonBuffer;
    JsonObject &json = jsonBuffer.parseObject(server.arg("plain"));
    server.sendHeader(F("Connection"), F("close"));

    if (json.success())
    {
        Log(F("SetConfig"), "Incoming JSON length: " + String(json.measureLength()));
        SetConfig(json);
        server.send(200, F("application/json"), F("{\"response\":\"OK\"}"));
        delay(500);
        ESP.restart();
    }
    else
    {
        server.send(406, F("application/json"), F("{\"response\":\"Not Acceptable\"}"));
    }
}

void HandleGetConfig()
{
    server.sendHeader(F("Connection"), F("close"));
    server.send(200, F("application/json"), GetConfig());
}

void HandleGetLuxSensor()
{
    server.sendHeader(F("Connection"), F("close"));
    server.send(200, F("application/json"), GetLuxSensor());
}

void HandleGetBrightness()
{
    server.sendHeader(F("Connection"), F("close"));
    server.send(200, F("application/json"), GetBrightness());
}

void HandleGetDHTSensor() // Legancy
{
    server.sendHeader(F("Connection"), F("close"));
    server.send(200, F("application/json"), GetSensor());
}

void HandleGetSensor()
{
    server.sendHeader(F("Connection"), F("close"));
    server.send(200, F("application/json"), GetSensor());
}

void HandleGetButtons()
{
    server.sendHeader(F("Connection"), F("close"));
    server.send(200, F("application/json"), GetButtons());
}

void HandleGetAnimationInfo()
{
    DynamicJsonBuffer jsonBuffer;
    JsonObject &root = jsonBuffer.createObject();
    root["animationDelay"] = animateBMPDelay;
    root["animationRenderedFrames"] = animationRenderedFrames;
    root["animationMaxFrameGap"] = animationMaxFrameGap;
    root["animationFailedLedFrames"] = animationFailedLedFrames;
    root["slowestTask"] = animationSlowestTask;
    root["slowestTaskMillis"] = animationSlowestTaskMillis;
    root["webSocketClients"] = webSocket.connectedClients();
    JsonObject &mqttWork = root.createNestedObject("mqttWork");
    mqttWork["callbackMillis"] = mqttWorkStats.callbackMillis;
    mqttWork["screenMillis"] = mqttWorkStats.screenMillis;
    mqttWork["statusMillis"] = mqttWorkStats.statusMillis;
    mqttWork["reconnectMillis"] = mqttWorkStats.reconnectMillis;
    mqttWork["discoveryMillis"] = mqttWorkStats.discoveryMillis;
#if defined(ESP32)
    AddNetworkDiagnostics(root);
    unsigned previewSubscribers = 0;
    for (uint8_t n = 0; n < 5; ++n)
        if (socketOutput[n].enabled && !socketOutput[n].failed &&
            socketOutput[n].fd >= 0 && socketOutput[n].previewEnabled)
            ++previewSubscribers;
    root["previewSubscribers"] = previewSubscribers;
    JsonObject &send = root.createNestedObject("webSocketSend");
    send["failures"] = socketWriteStats.failures;
    send["client"] = socketWriteStats.client;
    send["status"] = socketWriteStats.status;
    send["error"] = socketWriteStats.error;
#endif
#if defined(ESP8266)
    root["ledFramesSent"] = _frame_cnt;
    root["ledFrameRetries"] = _retry_cnt;
#endif
#if defined(ESP8266) || defined(ESP32)
    root["httpUploadInputBytes"] = httpUploadStats.inputBytes;
    root["httpUploadCompactBytes"] = httpUploadStats.compactBytes;
    root["httpUploadMinHeap"] = httpUploadStats.minHeap;
    root["httpUploadMinBlock"] = httpUploadStats.minBlock;
    root["httpUploadStatus"] = httpUploadStats.status;
    for (unsigned i = 0; i < 2; ++i)
    {
        JsonObject &transport = root.createNestedObject(i ? "webSocketReceive" : "mqttReceive");
        transport["messages"] = transportReceiveStats[i].messages;
        transport["status"] = transportReceiveStats[i].status;
        transport["inputBytes"] = transportReceiveStats[i].inputBytes;
        transport["compactBytes"] = transportReceiveStats[i].compactBytes;
        transport["freeHeap"] = transportReceiveStats[i].freeHeap;
        transport["maxBlock"] = transportReceiveStats[i].maxBlock;
    }
#endif
    String json;
    root.printTo(json);
    server.send(200, F("application/json"), json);
}

void HandleGetMatrixInfo()
{
    server.sendHeader(F("Connection"), F("close"));
    server.send(200, F("application/json"), GetMatrixInfo());
}

void HandelWifiConfigReset()
{
    server.sendHeader(F("Connection"), F("close"));
    server.send(200, F("application/json"), F("{\"response\":\"OK\"}"));
    EraseWifiCredentials();
}

void HandleFactoryReset()
{
    server.sendHeader(F("Connection"), F("close"));
    server.send(200, F("application/json"), F("{\"response\":\"OK\"}"));
#if defined(ESP8266)
    File configFile = LittleFS.open("/config.json", "w");
#elif defined(ESP32)
    File configFile = SPIFFS.open("/config.json", "w");
#endif
    if (!configFile)
    {
        Log(F("Handle_factoryreset"), F("Failed to open config file for reset"));
    }
    configFile.println("");
    configFile.close();
    EraseWifiCredentials();
}

void ServiceSleepAnimation()
{
    if (!sleepAnimationActive) return;
    if (firmwareUpdateDisplayActive || !sleepMode)
    {
        sleepAnimationActive = false;
        return;
    }

    const uint32_t elapsed = static_cast<uint32_t>(millis()) - sleepAnimationStarted;
    if (elapsed >= 1680)
    {
        sleepAnimationActive = false;
        matrix->clear();
        matrix->setBrightness(0);
        matrix->show();
        return;
    }
    // Render only the latest due step; never catch up with a burst of LED writes.
    const uint8_t step = elapsed < 200 ? 0 : elapsed < 400 ? 1 : elapsed < 900 ? 2
        : 3 + (elapsed - 900) / 30;
    if (step == sleepAnimationStep) return;
    sleepAnimationStep = step;

    matrix->clear();
    const int left = (MATRIX_WIDTH / 2) - 6;
    DrawTextHelper("z", false, false, false, false, false, 255, 255, 255, left, 1);
    if (step >= 1)
        DrawTextHelper("Z", false, false, false, false, false, 255, 255, 255, left + 5, 1);
    if (step >= 2)
        DrawTextHelper("z", false, false, false, false, false, 255, 255, 255, left + 10, 1);
    ColorLogoText(left, 13);
    // Fade the existing pixel buffer so Liveview sees the fade as well.
    // Rebuild from the glyphs each step to avoid cumulative rounding or a snapshot.
    if (step >= 3)
    {
        const uint8_t level = 25 - (step - 3);
        for (int i = 0; i < MATRIX_WIDTH * MATRIX_HEIGHT; ++i)
        {
            leds[i].r = static_cast<uint16_t>(leds[i].r) * level / 25;
            leds[i].g = static_cast<uint16_t>(leds[i].g) * level / 25;
            leds[i].b = static_cast<uint16_t>(leds[i].b) * level / 25;
        }
    }
    matrix->show();
}

void SleepScreen(bool startSleep)
{
    static CRGB *sleepFrame = nullptr;
    CancelScreenTransition();
    if (startSleep && sleepAnimationActive) return;
    sleepAnimationActive = false;
    if (startSleep)
    {
        Log(F("SleepScreen"), F("Sleeping..."));
        // The clock is redrawn on wake. Only non-clock screens need a snapshot.
        if (restoreScreenOnWake && !sleepFrame && !clockAktiv && !forceClock && !firmwareUpdateDisplayActive)
        {
            sleepFrame = new (std::nothrow) CRGB[MATRIX_WIDTH * MATRIX_HEIGHT];
            if (sleepFrame)
                memcpy(sleepFrame, leds, sizeof(leds));
        }
        if (sleepScreenAktiv && !firmwareUpdateDisplayActive)
        {
            sleepAnimationStarted = static_cast<uint32_t>(millis());
            sleepAnimationStep = 255;
            sleepAnimationActive = true;
            matrix->setBrightness(currentMatrixBrightness);
            ServiceSleepAnimation();
        }
        else if (!firmwareUpdateDisplayActive)
        {
            matrix->clear();
            matrix->setBrightness(0);
            matrix->show();
        }
    }
    else
    {
        Log(F("SleepScreen"), F("Waking up..."));
        const bool restoreFrame = restoreScreenOnWake && sleepFrame && !firmwareUpdateDisplayActive;
        if (!firmwareUpdateDisplayActive)
        {
            matrix->setBrightness(currentMatrixBrightness);
            if (restoreFrame)
            {
                memcpy(leds, sleepFrame, sizeof(leds));
                lastScreenMessageMillis = millis();
                matrix->show();
            }
            else
            {
                matrix->clear();
            }
        }
        delete[] sleepFrame;
        sleepFrame = nullptr;
        forcedScreenIsActiveUntil = 0;
        forceClock = !restoreFrame;
    }
}

void HandleAndSendButtonPress(uint button, bool state)
{
    btnLastPublishState[button] = state;
    PublishButtonEvent(button, state ? "press" : "release");
    Log(F("Buttons"), btnLogNames[button] + " is now " + (state ? "true" : "false"));

    // Prüfen ob über MQTT versendet werden muss
    if (mqttAktiv == true && client.connected())
    {
        PublishMqtt((mqttMasterTopic + "buttons/button" + String(button)).c_str(), (state ? "true" : "false"), true);
        if (MqttDeviceTopicsEnabled())
        {
            PublishMqtt((mqttDeviceTopic + "buttons/button" + String(button)).c_str(), (state ? "true" : "false"), true);
        }
    }
    // Prüfen ob über Websocket versendet werden muss
    if (webSocket.connectedClients() > 0)
    {
        for (uint i = 0; i < sizeof websocketConnection / sizeof websocketConnection[0]; i++)
        {
            SendWebSocketJson(i, "{\"buttons\":{\"" + btnAPINames[button] + "\":" + (state ? "true" : "false") + "}}");
        }
    }

    if (state == false)
    {
        return;
    }

    if (btnAction[button] == btnAction_ToggleSleepMode)
    {
        sleepMode = !sleepMode;
        SleepScreen(sleepMode);
    }
    if (btnAction[button] == btnAction_GotoClock)
    {
        forceClock = true;
    }
    if (btnAction[button] == btnAction_MP3PlayPrevious)
    {
        mp3Player.playPrevious();
    }
    if (btnAction[button] == btnAction_MP3PlayNext)
    {
        mp3Player.playNext();
    }
    if (btnAction[button] == btnAction_MP3PlayPause)
    {
        if (mp3Player.isPlaying())
        {
            mp3Player.pause();
        }
        else
        {
            delay(200);
            mp3Player.resume();
        }
    }
}

void callback(char *topic, byte *payload, unsigned int length)
{
    MqttWorkTimer work(mqttWorkStats.callbackMillis);
    if (String(topic) == "homeassistant/status")
    {
        if (length == 6 && memcmp(payload, "online", 6) == 0) RequestHADiscovery();
        return;
    }
    if (QueueHATextCommand(topic, payload, length)) return;
    if (length > 0 && payload[0] == '{')
    {
        payload[length] = '\0';
        if (!PackAnimationData(reinterpret_cast<char *>(payload), length))
        {
            Log(F("MQTT_callback"), F("Invalid animation data"));
            return;
        }
        String channel = String(topic);
        int lastSlashIndex = channel.lastIndexOf('/');
        if (lastSlashIndex != -1)
        {
            channel = channel.substring(lastSlashIndex + 1);
        }

        DynamicJsonBuffer jsonBuffer;
        JsonObject &json = jsonBuffer.parseObject(payload);

        Log("MQTT_callback", "Incoming JSON (Topic: " + String(topic) + ", Cmd: " + channel + ", Bytes: " + String(length) + "/" + String(json.measureLength()) + ") ");

        if (!json.success() || json.measureLength() == 2)
        {
            Log("MQTT_callback", "JSON message empty or too long");
            return;
        }
        if (channel.equals("setScreen"))
        {
            {
                MqttWorkTimer screenWork(mqttWorkStats.screenMillis);
                CreateFrames(json);
            }
            SendMatrixInfo();
        }
        else if (channel.equals("getLuxsensor"))
        {
            mqttPendingResponses |= MqttResponseLux;
        }
        else if (channel.equals("getMatrixinfo"))
        {
            mqttPendingResponses |= MqttResponseMatrixQuery;
        }
        else if (channel.equals("getConfig"))
        {
            mqttPendingResponses |= MqttResponseConfig;
        }
        else if (channel.equals("setConfig"))
        {
            QueueMqttConfig(json);
        }
    }
}

void webSocketEvent(uint8_t num, WStype_t type, uint8_t *payload, size_t length)
{
    switch (type)
    {
    case WStype_DISCONNECTED:
    {
        webSocket.resetPreview(num);
#if defined(ESP32)
        ResetSocketOutput(num);
#endif
        Log("WebSocketEvent", "[" + String(num) + "] Disconnected!");
        websocketConnection[num] = "";
        break;
    }
    case WStype_CONNECTED:
    {
        webSocket.resetPreview(num);
#if defined(ESP32)
        ResetSocketOutput(num, true);
#endif
        // Remember for what the connection was established
        websocketConnection[num] = String((char *)payload);

        // get ip
        IPAddress ip = webSocket.remoteIP(num);

        // Logging
        Log(F("WebSocketEvent"), "[" + String(num) + "] Connected from " + ip.toString() + " url: " + websocketConnection[num]);

        // send message to client
        // Initial state belongs to the new viewer, not every existing viewer
        // or MQTT subscriber. Avoid repeated bursts during reconnect churn.
#if defined(ESP32)
        socketOutput[num].initialStep = 1;
#else
        SendWebSocketJson(num, "{\"sysinfo\":" + GetMatrixInfo() + "}");
        SendWebSocketJson(num, "{\"sensor\":" + GetLuxSensor() + "}");
        SendWebSocketJson(num, "{\"sensor\":" + GetSensor() + "}");
        SendWebSocketJson(num, "{\"config\":" + GetConfig() + "}");
        SendWebSocketJson(num, "{\"buttons\":" + GetButtons() + "}");
        SendWebSocketJson(num, "{\"telemetry\":" + GetTelemetry() + "}");
#endif
        break;
    }
    case WStype_TEXT:
    {
        if (length > 0)
        {
            size_t first = 0;
            while (first < length && AnimationWhitespace(static_cast<char>(payload[first])))
                first++;
            // The WebUI also sends non-JSON heartbeats. Preserve the original
            // behavior of ignoring them, while accepting whitespace before JSON.
            if (first == length || payload[first] != '{')
                break;
            if (length > MAX_SCREEN_MESSAGE_SIZE || !PackAnimationData(reinterpret_cast<char *>(payload), length))
            {
                webSocket.sendTXT(num, "{\"response\":\"Invalid or oversized animation data\"}");
                return;
            }
            ScreenJsonBuffer jsonBuffer;
            JsonObject &json = jsonBuffer.parseObject(payload);
            int forcedDuration = 0;

#if defined(ESP32)
            // Transient per-viewer subscription; no config/display changes.
            if (num < 5 && json.success() && json.size() == 1 && json["preview"].is<JsonObject &>())
            {
                JsonObject &preview = json["preview"];
                const bool compact = preview["compact"].is<bool>();
                if (preview["enabled"].is<bool>() && preview.size() == (compact ? 2 : 1))
                {
                    socketOutput[num].previewEnabled = preview["enabled"].as<bool>();
                    const bool compactPreview = compact && preview["compact"].as<bool>();
                    if (socketOutput[num].compactPreview != compactPreview)
                        socketOutput[num].transportReady = false;
                    socketOutput[num].compactPreview = compactPreview;
                    webSocket.resetPreview(num);
                    return;
                }
            }
#endif
            // Logging
            Log(F("WebSocketEvent"), "Incoming JSON (Length: " + String(length) + "/" + String(json.measureLength()) + ")");
            if (!json.success())
            {
                Log(F("WebSocketEvent"), F("Invalid JSON or insufficient memory"));
                webSocket.sendTXT(num, "{\"response\":\"Invalid JSON or insufficient memory\"}");
                return;
            }

            if (json.containsKey("forcedDuration"))
            {
                forcedDuration = json["forcedDuration"].as<int>();
            }

            if (json.containsKey("setScreen"))
            {
                JsonObject &screen = json["setScreen"].as<JsonObject>();
                if (!screen.success() || !PrepareBitmapAnimation(screen))
                {
#if defined(ESP32)
                    webSocket.sendTXT(num, "{\"response\":\"Invalid animation or insufficient memory; see matrixinfo limits\"}");
#else
                    webSocket.sendTXT(num, "{\"response\":\"Invalid animation: maximum 28 frames, 256 pixels per frame, 1792 pixels total\"}");
#endif
                    return;
                }
                CreateFrames(screen, forcedDuration);
                webSocket.sendTXT(num, "{\"response\":\"OK\"}");
            }
            else if (json.containsKey("setConfig"))
            {
                SetConfig(json["setConfig"]);
                delay(500);
                ESP.restart();
            }
            else if (json.containsKey("wifiReset"))
            {
                if (json["wifiReset"].as<bool>() == true)
                {
                    HandelWifiConfigReset();
                }
            }
            else if (json.containsKey("factoryReset"))
            {
                if (json["factoryReset"].as<bool>() == true)
                {
                    HandleFactoryReset();
                }
            }
            else if (json.containsKey("sendTelemetry"))
            {
                sendTelemetryPrevMillis = 0;
            }
        }
        break;
    }
    case WStype_BIN:
        break;
    case WStype_FRAGMENT_BIN_START:
        break;
    case WStype_FRAGMENT_TEXT_START:
        break;
    case WStype_FRAGMENT:
        break;
    case WStype_FRAGMENT_FIN:
        break;
    case WStype_PING:
        break;
    case WStype_PONG:
        break;
    case WStype_ERROR:
        break;
    }
}

