#include "FirmwareState.h"
#include "PixelItTransport.h"

#if defined(ESP32)
void ServiceSocketInitialState()
{
    // Send a complete startup sequence in one pass when TCP keeps up.
    // Bound work across concurrent reconnects to one sequence per pass.
    constexpr uint8_t lastStep = 6;
    uint8_t remaining = lastStep;
    for (uint8_t num = 0; num < 5 && remaining; ++num)
    {
        SocketOutputQueue &queue = socketOutput[num];
        if (!queue.initialStep || queue.failed || queue.size() ||
            !webSocket.clientIsConnected(num)) continue;
        while (queue.initialStep && !queue.failed && !queue.size() && remaining)
        {
            --remaining;
            String payload;
            switch (queue.initialStep)
            {
            case 1: payload = "{\"sysinfo\":" + GetMatrixInfo() + "}"; break;
            case 2: payload = "{\"sensor\":" + GetLuxSensor() + "}"; break;
            case 3: payload = "{\"sensor\":" + GetSensor() + "}"; break;
            case 4: payload = "{\"config\":" + GetConfig() + "}"; break;
            case 5: payload = "{\"buttons\":" + GetButtons() + "}"; break;
            case 6: payload = "{\"telemetry\":" + GetTelemetry() + "}"; break;
            default: queue.initialStep = 0; continue;
            }
            if (!webSocket.sendTXT(num, payload.c_str(), payload.length()))
                break;
            queue.initialStep = queue.initialStep == lastStep ? 0 : queue.initialStep + 1;
            FlushSocketClient(num);
            ServiceTransportReceive();
        }
    }
}
#endif
