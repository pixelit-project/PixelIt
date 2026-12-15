#pragma once

// FastLED 3.7.0 uses WAIT_TIME both for reset and its interrupt deadline.
// Keep these coupled: a longer reset must NOT permit longer inter-pixel gaps.
#if defined(ESP8266)
constexpr int ledColorRefreshRetries = 3;

#define FASTLED_ALLOW_INTERRUPTS 1
#define INTERRUPT_THRESHOLD 260
#endif

#include <FastLED.h>

#if defined(ESP8266)
extern bool ledColorRefresh;

// Preserve NEOPIXEL bit timing and GRB order. Older WS2812B can latch after
// 50 us low; newer revisions need up to 300 us reset before another frame.
// With INTERRUPT_THRESHOLD=260 the driver's deadline is 300-260 = 40 us.
// Interrupt-stretched frames are retried, rather than accepted as successful.
template<uint8_t DATA_PIN>
class PixelItLEDController : public ClocklessController<DATA_PIN,
    C_NS(250), C_NS(625), C_NS(375), GRB, 0, false, 300>
{
    CMinWait<300> wait;

protected:
    void showPixels(PixelController<GRB> &pixels) override
    {
        // Share the reset timer across regular frames and optional refreshes.
        wait.wait();
        int retries = ledColorRefresh ? ledColorRefreshRetries : FASTLED_INTERRUPT_RETRY_COUNT;
        while (this->showRGBInternal(pixels) == 0 && retries > 0)
        {
            --retries;
#ifdef FASTLED_DEBUG_COUNT_FRAME_RETRIES
            ++_retry_cnt;
#endif
            delayMicroseconds(300);
        }
        wait.mark();
    }
};
#else
template<uint8_t DATA_PIN>
class PixelItLEDController : public NEOPIXEL<DATA_PIN> {};
#endif
