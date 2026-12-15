#include "FirmwareState.h"
#include "Tools.h"

void DrawText(String text, int bigFont, int colorRed, int colorGreen, int colorBlue, int posX, int posY)
{
    DrawTextHelper(text, bigFont, false, false, false, false, colorRed, colorGreen, colorBlue, posX, posY);
}

namespace
{
constexpr unsigned maxCharacterColors = 64;

struct ColorEffect
{
    CRGB base;
    CRGB gradientEnd;
    bool gradient = false;
    bool rainbow = false;
    int8_t xAxis = 0, yAxis = 0;
    uint16_t cycleMs = 0;
};

struct TextColors : ColorEffect
{
    int16_t boundsX = 0, boundsY = 0;
    uint16_t boundsWidth = 0, boundsHeight = 0;
    uint16_t overrides[maxCharacterColors];
    uint64_t overrideMask = 0;

    bool active() const { return gradient || rainbow || overrideMask; }
};

TextColors scrollColors;

bool ParseTextHex(const char *hex, CRGB &color)
{
    if (!hex || *hex++ != '#')
        return false;

    uint32_t rgb = 0;
    for (unsigned i = 0; i < 6; ++i)
    {
        const char digit = hex[i];
        unsigned value;
        if (digit >= '0' && digit <= '9')
            value = digit - '0';
        else if (digit >= 'a' && digit <= 'f')
            value = digit - 'a' + 10;
        else if (digit >= 'A' && digit <= 'F')
            value = digit - 'A' + 10;
        else
            return false;
        rgb = (rgb << 4) | value;
    }
    if (hex[6] != '\0')
        return false;

    color = CRGB(rgb);
    return true;
}

void ReadColorEffect(ColorEffect &colors, const JsonObject &options)
{
    const JsonVariant rainbow = options["rainbow"];
    colors.rainbow = rainbow.is<bool>() && rainbow.as<bool>();
    colors.gradient = ParseTextHex(options["gradientEnd"].as<const char *>(), colors.gradientEnd);
    const char *direction = options["gradientDirection"].as<const char *>();
    if (direction)
    {
        static const struct
        {
            const char *name;
            int8_t x, y;
        } directions[] = {
            {"leftToRight", 1, 0}, {"rightToLeft", -1, 0},
            {"topToBottom", 0, 1}, {"bottomToTop", 0, -1},
            {"topLeftToBottomRight", 1, 1}, {"bottomRightToTopLeft", -1, -1},
            {"topRightToBottomLeft", -1, 1}, {"bottomLeftToTopRight", 1, -1}
        };
        for (const auto &entry : directions)
        {
            if (strcmp(direction, entry.name) == 0)
            {
                colors.xAxis = entry.x;
                colors.yAxis = entry.y;
                break;
            }
        }
    }
    const JsonVariant cycle = options["gradientCycleMs"];
    if ((colors.gradient || colors.rainbow) && !cycle.is<bool>() && cycle.is<unsigned long>())
    {
        const unsigned long duration = cycle.as<unsigned long>();
        if (duration >= 250 && duration <= 60000)
            colors.cycleMs = duration;
    }
}

void ReadTextColors(TextColors &colors, const JsonObject &options, unsigned length)
{
    ReadColorEffect(colors, options);
    if (colors.cycleMs && !colors.xAxis && !colors.yAxis)
        colors.xAxis = 1;
    const JsonArray &overrides = options["characterColors"].as<JsonArray>();
    unsigned index = 0;
    for (JsonVariant value : overrides)
    {
        if (index >= maxCharacterColors || index >= length)
            break;
        CRGB color;
        if (ParseTextHex(value.as<const char *>(), color))
        {
            colors.overrides[index] = matrix->Color(color.r, color.g, color.b);
            colors.overrideMask |= uint64_t{1} << index;
        }
        ++index;
    }
}

uint8_t MovingColorAmount(uint8_t position, uint8_t phase)
{
    const uint8_t shifted = position - phase;
    return shifted < 128 ? shifted * 2 : (255 - shifted) * 2;
}

uint16_t PositionedColor(const ColorEffect &colors, int32_t distance, int32_t span, uint8_t phase)
{
    const uint32_t clamped = std::max<int32_t>(0, std::min(distance, span));
    CRGB color = colors.base;
    if (colors.rainbow)
        hsv2rgb_rainbow(CHSV(static_cast<uint8_t>(256 * clamped / (span + 1) - phase), 255, 255), color);
    else if (colors.gradient && (span || colors.cycleMs))
    {
        const uint8_t position = span ? 255 * clamped / (span + (colors.cycleMs != 0)) : 0;
        const uint8_t amount = colors.cycleMs ? MovingColorAmount(position, phase) : position;
        color = blend(colors.base, colors.gradientEnd, amount);
    }
    return matrix->Color(color.r, color.g, color.b);
}

void PrintDirectionalText(const String &text, const TextColors &colors, uint8_t phase)
{
    // Project the current text bounds and the visible matrix onto the same axis.
    const int x = matrix->getCursorX() + colors.boundsX;
    const int y = matrix->getCursorY() + colors.boundsY;
    const int textWidth = colors.boundsWidth - 1;
    const int textHeight = colors.boundsHeight - 1;
    const int screenWidth = matrix->width() - 1;
    const int screenHeight = matrix->height() - 1;
    const int screenStart = (colors.xAxis < 0 ? -screenWidth : 0) +
                            (colors.yAxis < 0 ? -screenHeight : 0);
    const int textStart = (x + (colors.xAxis < 0 ? textWidth : 0)) * colors.xAxis +
                          (y + (colors.yAxis < 0 ? textHeight : 0)) * colors.yAxis;
    const int span = (colors.xAxis ? textWidth : 0) + (colors.yAxis ? textHeight : 0);
    const int screenSpan = (colors.xAxis ? screenWidth : 0) +
                           (colors.yAxis ? screenHeight : 0);
    uint16_t palette[MATRIX_WIDTH + MATRIX_HEIGHT - 1];
    for (int i = 0; i <= screenSpan; ++i)
    {
        const int distance = screenStart + i - textStart;
        palette[i] = PositionedColor(colors, distance, span, phase);
    }

    for (unsigned i = 0; i < text.length(); ++i)
    {
        const bool overridden = i < maxCharacterColors && (colors.overrideMask & (uint64_t{1} << i));
        matrix->setGlyphPalette(overridden ? nullptr : palette, colors.xAxis, colors.yAxis, -screenStart);
        if (overridden)
            matrix->setTextColor(colors.overrides[i]);

        matrix->write(static_cast<uint8_t>(text[i]));
    }
    matrix->setGlyphPalette(nullptr);
    matrix->setTextColor(matrix->Color(colors.base.r, colors.base.g, colors.base.b));
}

void PrintText(const String &text, const TextColors &colors, uint8_t phase = 0)
{
    if (!colors.active())
    {
        matrix->print(text);
        return;
    }

    if ((colors.gradient || colors.rainbow) && (colors.xAxis || colors.yAxis) &&
        colors.boundsWidth && colors.boundsHeight)
    {
        PrintDirectionalText(text, colors, phase);
        return;
    }

    const unsigned length = text.length();
    const uint32_t step = colors.rainbow
                              ? (256UL << 16) / (length ? length : 1)
                              : (length > 1 ? (255UL << 16) / (length - 1) : 0);
    uint32_t position = 0;
    for (unsigned i = 0; i < length; ++i, position += step)
    {
        uint16_t rgb565;
        if (i < maxCharacterColors && (colors.overrideMask & (uint64_t{1} << i)))
        {
            rgb565 = colors.overrides[i];
        }
        else
        {
            CRGB color = colors.base;
            if (colors.rainbow)
                hsv2rgb_rainbow(CHSV(position >> 16, 255, 255), color);
            else if (colors.gradient)
            {
                const uint8_t amount = length > 1 && i == length - 1 ? 255 : position >> 16;
                color = blend(colors.base, colors.gradientEnd, amount);
            }

            rgb565 = matrix->Color(color.r, color.g, color.b);
        }

        matrix->setTextColor(rgb565);
        matrix->write(static_cast<uint8_t>(text[i]));
    }
    matrix->setTextColor(matrix->Color(colors.base.r, colors.base.g, colors.base.b));
}
} // namespace

namespace
{
constexpr uint32_t colorFrameIntervalMs = 40;

struct MovingBar
{
    ColorEffect colors;
    int32_t start;
    int32_t span;
};

// Match the Screen Designer's line limit. Additional lines keep their static colors.
MovingBar movingBars[32];
uint8_t barOwners[MATRIX_WIDTH * MATRIX_HEIGHT];
uint16_t barPixels[MATRIX_WIDTH * MATRIX_HEIGHT];
constexpr uint8_t staticBarOwner = 255;
uint8_t movingBarCount;
uint32_t barPhaseStart, barFrameLast;
bool captureBarPixels;
bool screenHasBars;
bool restoreStationaryText;
uint16_t scrollingBackground[MATRIX_WIDTH * MATRIX_HEIGHT];
#if defined(ESP8266)
bool colorTransferPending;
uint32_t colorTransferAttempt;
uint8_t colorRetryDelay = 11;
#endif

constexpr int32_t BarPoint(int32_t x, int32_t y, const ColorEffect &colors)
{
    return x * colors.xAxis + y * colors.yAxis;
}

bool RedrawMovingBars(uint32_t now, bool repaint = false)
{
    if (!movingBarCount || clockAktiv || (!repaint && now - barFrameLast < colorFrameIntervalMs))
        return false;

    uint8_t phases[sizeof(movingBars) / sizeof(movingBars[0])];
    for (uint8_t i = 0; i < movingBarCount; ++i)
    {
        const uint16_t cycle = movingBars[i].colors.cycleMs;
        phases[i] = ((now - barPhaseStart) % cycle) * 256 / cycle;
    }
    barFrameLast = now;
    bool painted = false;
    for (int y = 0; y < MATRIX_HEIGHT; ++y)
    {
        for (int x = 0; x < MATRIX_WIDTH; ++x)
        {
            const uint8_t owner = barOwners[y * MATRIX_WIDTH + x];
            if (!owner || owner == staticBarOwner)
                continue;
            const MovingBar &bar = movingBars[owner - 1];
            matrix->drawPixel(x, y, PositionedColor(bar.colors, BarPoint(x, y, bar.colors) - bar.start,
                                                     bar.span, phases[owner - 1]));
            painted = true;
        }
    }
    return painted;
}

uint32_t colorPhaseStart, colorFrameLast;
int16_t animatedTextX, animatedTextY;
const GFXfont *animatedTextFont;
bool animatedTextVisible;
uint8_t colorPhase;

void DrawScrollingTextFrame(int x, bool fadeIn, bool show = true);

void UpdateTextColorPhase(uint32_t now)
{
    if (!scrollColors.cycleMs)
        return;
    const uint32_t elapsed = now - colorPhaseStart;
    const uint32_t position = elapsed % scrollColors.cycleMs;
    colorPhaseStart = now - position;
    colorPhase = (position * 256) / scrollColors.cycleMs;
    colorFrameLast = now;
}

bool RedrawAnimatedText(uint32_t now)
{
    if (!scrollColors.cycleMs || !animatedTextVisible)
        return false;
    UpdateTextColorPhase(now);
    matrix->setFont(animatedTextFont);
    matrix->setCursor(animatedTextX, animatedTextY);
    PrintText(scrollTextString, scrollColors, colorPhase);
    return true;
}
} // namespace

void DrawScreenBar(const JsonObject &options)
{
    screenHasBars = true;
    const auto position = options["position"];
    int32_t x = position["x"].as<int16_t>(), y = position["y"].as<int16_t>();
    int32_t x2 = position["x2"].as<int16_t>(), y2 = position["y2"].as<int16_t>();
    ColorEffect colors{};
    if (const char *hex = options["hexColor"].as<const char *>())
        HEXtoRGB(hex, colors.base.r, colors.base.g, colors.base.b);
    else
        colors.base = CRGB(options["color"]["r"].as<uint8_t>(), options["color"]["g"].as<uint8_t>(),
                           options["color"]["b"].as<uint8_t>());
    ReadColorEffect(colors, options);
    const JsonArray &overrides = options["pixelColors"].as<JsonArray>();

    const bool steep = abs(y2 - y) > abs(x2 - x);
    const bool reverse = steep ? y > y2 : x > x2;
    if (!colors.xAxis && !colors.yAxis)
    {
        colors.xAxis = steep ? 0 : (reverse ? -1 : 1);
        colors.yAxis = steep ? (reverse ? -1 : 1) : 0;
    }

    // Project the endpoints. With opposite diagonal axes the projection can
    // be constant; individual rasterized pixels may deviate by one step.
    const int32_t first = BarPoint(x, y, colors);
    const int32_t last = BarPoint(x2, y2, colors);
    const int32_t start = std::min(first, last);
    const int32_t span = abs(last - first);

    uint8_t owner = 0;
    if (colors.cycleMs && movingBarCount < sizeof(movingBars) / sizeof(movingBars[0]))
    {
        if (!movingBarCount)
        {
            barPhaseStart = barFrameLast = millis();
        }
        movingBars[movingBarCount++] = {colors, start, span};
        owner = movingBarCount;
    }
    else
    {
        colors.cycleMs = 0;
    }

    // Use the GFX line rasterization while skipping off-screen rows/columns.
    if (steep)
    {
        std::swap(x, y);
        std::swap(x2, y2);
    }
    if (reverse)
    {
        std::swap(x, x2);
        std::swap(y, y2);
    }
    const uint32_t length = x2 - x;
    const uint32_t rise = abs(y2 - y);
    const int step = y < y2 ? 1 : -1;
    const int limit = steep ? MATRIX_HEIGHT : MATRIX_WIDTH;
    for (int32_t column = std::max<int32_t>(0, x); column < limit && column <= x2; ++column)
    {
        const uint32_t distance = column - x;
        const int32_t offset = length ? (distance * rise + length - 1 - length / 2) / length : 0;
        const int32_t row = y + step * offset;
        if (row < 0 || row >= (steep ? MATRIX_WIDTH : MATRIX_HEIGHT))
            continue;

        const int px = steep ? row : column;
        const int py = steep ? column : row;
        const unsigned index = reverse ? length - distance : distance;
        CRGB custom;
        const bool overridden = index < 64 && ParseTextHex(overrides[index].as<const char *>(), custom);
        const int32_t projection = BarPoint(px, py, colors) - start;
        const uint16_t color = overridden ? matrix->Color(custom.r, custom.g, custom.b)
                                          : PositionedColor(colors, projection, span, 0);
        matrix->drawPixel(px, py, color);
        const int pixelIndex = py * MATRIX_WIDTH + px;
        barPixels[pixelIndex] = color;
        barOwners[pixelIndex] = owner && !overridden ? owner : staticBarOwner;
    }
}

void RestoreScreenBars()
{
    if (!screenHasBars)
        return;
    for (int y = 0; y < MATRIX_HEIGHT; ++y)
    {
        for (int x = 0; x < MATRIX_WIDTH; ++x)
        {
            const int index = y * MATRIX_WIDTH + x;
            if (barOwners[index] == staticBarOwner)
                matrix->drawPixel(x, y, barPixels[index]);
        }
    }
    RedrawMovingBars(millis(), true);
    matrix->setBarCoverage(barOwners);
    captureBarPixels = true;
}

void FinishScreenBars()
{
    if (captureBarPixels)
    {
        matrix->setBarCoverage(nullptr);
        captureBarPixels = false;
    }
}

void DrawTextHelper(String text, int bigFont, bool centerText, bool scrollText, bool autoScrollText, bool fadeInRequired, int colorRed, int colorGreen, int colorBlue, int posX, int posY, const JsonObject *options)
{
    uint16_t xTextWidth, xAvailableTextSpace;
    int16_t boundsx1, boundsy1;
    uint16_t boundsw, boundsh;

    text = Utf8ToAscii(text);

    // Debug function values
    // Serial.printf("DrawTextHelper: %s (bigFont: %s, centerText: %s, scrollText: %s, autoScrollText: %s: %s, fadeInRequired: %s)\n", text.c_str(), bigFont == 1 ? "true" : "false", centerText ? "true" : "false", scrollText ? "true" : "false", autoScrollText ? "true" : "false" ? "true" : "false", fadeInRequired ? "true" : "false");

    // Available text space depends on matrix size
    xAvailableTextSpace = MATRIX_WIDTH - posX;

    const GFXfont *font = nullptr;
    if (bigFont == 1)
    {
        // Set large font
        matrix->setFont();
        matrix->getTextBounds(text, 0, 0, &boundsx1, &boundsy1, &boundsw, &boundsh);
        xTextWidth = boundsw;

        // Position correction
        posY = posY - 1;
    }
    else if (bigFont == 2) // fat font, only to be used for time display
    {
        // Set fat font
        font = &FatPixels;
        matrix->setFont(font);

        matrix->getTextBounds(text, 0, 0, &boundsx1, &boundsy1, &boundsw, &boundsh);
        xTextWidth = boundsw;

        // Position correction
        posY = posY + 6;
    }
    else if (bigFont == 3) // very large font, only to be used for time display
    {
        // Set very large font
        font = &LargePixels;
        matrix->setFont(font);

        matrix->getTextBounds(text, 0, 0, &boundsx1, &boundsy1, &boundsw, &boundsh);
        xTextWidth = boundsw;

        // Position correction
        posY = posY + 6;
    }
    else
    {
        // Set small font
        font = &PixelItFont;
        matrix->setFont(font);
        matrix->getTextBounds(text, 0, 0, &boundsx1, &boundsy1, &boundsw, &boundsh);
        xTextWidth = boundsw - 4;

        // Position correction
        posY = posY + 5;
    }

    if (centerText && xTextWidth < xAvailableTextSpace) // center text if text is smaller than available pixels
    {
        // Calculation for the first pixel of the text
        posX = posX + ((xAvailableTextSpace - xTextWidth) / 2);
    }

    matrix->setCursor(posX, posY);

    TextColors colors{};
    colors.base = CRGB(colorRed, colorGreen, colorBlue);
    if (options)
    {
        ReadTextColors(colors, *options, text.length());
        colors.boundsX = boundsx1;
        colors.boundsY = boundsy1;
        colors.boundsWidth = boundsw;
        colors.boundsHeight = boundsh;
    }

    matrix->setTextColor(matrix->Color(colorRed, colorGreen, colorBlue));

    const bool willScroll = scrollText || (autoScrollText && xTextWidth > xAvailableTextSpace);
    if (options && screenHasBars && !willScroll && !colors.cycleMs)
    {
        restoreStationaryText = true;
        animatedTextX = posX;
        animatedTextY = posY;
        animatedTextFont = font;
        scrollTextString = text;
        scrollColors = colors;
    }
    if (colors.cycleMs && colors.boundsWidth && colors.boundsHeight)
    {
        animatedTextX = posX;
        animatedTextY = posY;
        animatedTextFont = font;
        animatedTextVisible = !willScroll;
        colorPhaseStart = colorFrameLast = millis();
        colorPhase = 0;
        if (!willScroll)
        {
            scrollTextString = text;
            scrollColors = colors;
        }
    }
    else
    {
        colors.cycleMs = 0;
    }

    if (willScroll)
    {
        FinishScreenBars();
        if (screenHasBars)
        {
            for (int y = 0; y < MATRIX_HEIGHT; ++y)
            {
                for (int x = 0; x < MATRIX_WIDTH; ++x)
                {
                    const CRGB &pixel = leds[matrix->XY(x, y)];
                    scrollingBackground[y * MATRIX_WIDTH + x] = matrix->Color(pixel.r, pixel.g, pixel.b);
                }
            }
        }
        matrix->setBrightness(currentMatrixBrightness);

        scrollTextString = text;
        scrollColors = colors;
        scrollposY = posY;
        scrollposX = posX;
        scrollxTextWidth = xTextWidth;
        scrollxAvailableTextSpace = xAvailableTextSpace;
        scrollCurPos = MATRIX_WIDTH + 1;

        scrollTextAktivLoop = true;
        scrollTextPrevMillis = millis();
        ScrollText(fadeInRequired);
    }
    // In case the text on the display fits!
    else if (autoScrollText)
    {
        PrintText(text, colors);
        // Here you have to check if the fade out was done,
        // then the brightness is too low (0),
        // but only if animateBMPAktivLoop is not active,
        // because otherwise it's already done.
        if (fadeInRequired && !animateBMPAktivLoop)
        {
            FadeIn();
        }
        else
        {
            ShowScreenContentFrame();
        }
    }
    else
    {
        PrintText(text, colors);
    }
}

void StopScreenColorAnimations()
{
#if defined(ESP8266)
    colorTransferPending = false;
#endif
    scrollColors.cycleMs = 0;
    animatedTextVisible = false;
    movingBarCount = 0;
    screenHasBars = false;
    restoreStationaryText = false;
    memset(barOwners, 0, sizeof(barOwners));
    FinishScreenBars();
}

void ServiceScreenColorAnimations(uint32_t now)
{
#if defined(ESP8266)
    if (colorTransferPending && now - colorTransferAttempt < colorRetryDelay)
        return;
    const uint32_t sentBefore = _frame_cnt;
#endif
    const bool betweenIconFrames = animateBMPAktivLoop;
    if (betweenIconFrames)
    {
        // Leave time for two LED attempts (about 16 ms on 32x8) and rendering.
        // Icon frames keep priority and their normal LED retry budget.
        constexpr unsigned long refreshBudgetMs = 45;
        const unsigned long elapsed = now - animateBMPPrevMillis;
        if (elapsed >= animateBMPDelay || animateBMPDelay - elapsed < refreshBudgetMs)
            return;
    }

    const bool textDue = scrollColors.cycleMs && now - colorFrameLast >= colorFrameIntervalMs;
    const bool barDue = movingBarCount && now - barFrameLast >= colorFrameIntervalMs;
#if defined(ESP8266)
    const bool retryColor = colorTransferPending && (scrollColors.cycleMs || movingBarCount);
#else
    constexpr bool retryColor = false;
#endif
    if (scrollTextAktivLoop)
    {
        const bool scrollDue = now - scrollTextPrevMillis >= scrollTextDelay;
        if (!scrollDue && !barDue && !textDue && !retryColor)
            return;
#if defined(ESP8266)
        ledColorRefresh = true;
#endif
        if (scrollDue)
        {
            scrollTextPrevMillis = now;
            ScrollText(false);
        }
        else
        {
            DrawScrollingTextFrame(animatedTextX, false);
        }
#if defined(ESP8266)
        ledColorRefresh = false;
        colorTransferPending = _frame_cnt == sentBefore;
        colorTransferAttempt = millis();
        colorRetryDelay = colorRetryDelay >= 19 ? 11 : colorRetryDelay + 2;
#endif
        return;
    }

    if (!barDue && !textDue && !retryColor)
        return;

    // Sample both phases for the same LED transfer, even if only one is due.
    const bool barsChanged = RedrawMovingBars(now, true);
    const bool textChanged = RedrawAnimatedText(now);
    if (barsChanged || textChanged)
    {
#if defined(ESP8266)
        ledColorRefresh = true;
#endif
        ShowScreenContentFrame();
#if defined(ESP8266)
        ledColorRefresh = false;
        colorTransferPending = _frame_cnt == sentBefore;
        colorTransferAttempt = millis();
        colorRetryDelay = colorRetryDelay >= 19 ? 11 : colorRetryDelay + 2;
#endif
    }
}

namespace
{
void DrawScrollingTextFrame(int x, bool fadeIn, bool show)
{
    const int xOffset = MATRIX_WIDTH - scrollxAvailableTextSpace;

    if (screenHasBars)
        matrix->drawRGBBitmap(0, 0, scrollingBackground, MATRIX_WIDTH, MATRIX_HEIGHT);
    else
        matrix->clear();
    DrawCachedBitmap();
    RestoreScreenBars();
    FinishScreenBars();
    matrix->setTextClipLeft(xOffset);
    animatedTextX = x;
    if (scrollColors.cycleMs)
    {
        animatedTextVisible = true;
        RedrawAnimatedText(millis());
    }
    else
    {
        matrix->setCursor(x, scrollposY);
        PrintText(scrollTextString, scrollColors);
    }

    matrix->setTextClipLeft(0);

    if (fadeIn)
        FadeIn();
    else if (show)
        ShowScreenContentFrame();
}

} // namespace

void ScrollText(bool isFadeInRequired, bool show)
{
    const int xOffset = MATRIX_WIDTH - scrollxAvailableTextSpace;
    if (scrollCurPos > ((scrollxTextWidth - xOffset) * -1))
        DrawScrollingTextFrame(--scrollCurPos, isFadeInRequired, show);
    else
        scrollCurPos = MATRIX_WIDTH;
}

namespace
{
void ComposeIconOverlays(uint32_t now)
{
    if (!scrollTextAktivLoop)
    {
        if (restoreStationaryText)
        {
            matrix->setFont(animatedTextFont);
            matrix->setCursor(animatedTextX, animatedTextY);
            PrintText(scrollTextString, scrollColors);
        }
        else
            RedrawAnimatedText(now);
    }
    else if (now - scrollTextPrevMillis >= scrollTextDelay)
    {
        scrollTextPrevMillis = now;
        ScrollText(false, false);
    }
    else if ((movingBarCount && now - barFrameLast >= colorFrameIntervalMs) ||
             (scrollColors.cycleMs && now - colorFrameLast >= colorFrameIntervalMs) || screenHasBars)
    {
        DrawScrollingTextFrame(animatedTextX, false, false);
    }
}
} // namespace

void AnimateBMP(bool isShowRequired)
{
    if (animationBmpCount == 0 || !animationBmpList || !bmpArray)
    {
        animateBMPAktivLoop = false;
        return;
    }

    if (animateBMPCounter >= static_cast<int>(animationBmpCount))
    {
        // Ist ein Repeat Limit übergeben worden.
        if (animateBMPLimitLoops > 0 && (!animateBMPRubberbandingAktiv || animationBmpCount == 1))
        {
            animateBMPLoopCount++;

            // Ist der Repeat Limit erreicht den AnimateBMP Loop deaktiveren.
            if (animateBMPLoopCount == animateBMPLimitLoops)
            {
                animateBMPAktivLoop = false;
                return;
            }
        }

        // Prüfen ob Rubberbanding aktiv und mehr wie 1 Frame vorhanden ist.
        if (animateBMPRubberbandingAktiv && animateBMPCounter > 1)
        {
            animateBMPReverse = true;

            // 2 abziehen da sonst der letzte Frame doppelt angezeigt wird.
            if (animateBMPCounter > 0)
            {
                animateBMPCounter = animateBMPCounter - 2;
            }
        }
        else
        {
            animateBMPCounter = 0;
        }
    }

    if (animateBMPCounter < 0)
    {
        // Auf 1 setzten da sons der erste Frame doppelt angezeigt wird.
        animateBMPCounter = 1;
        animateBMPReverse = false;

        // Ist ein Repeat Limit übergeben worden.
        if (animateBMPLimitLoops > 0)
        {
            animateBMPLoopCount++;
            // Ist der Repeat Limit erreicht den AnimateBMP Loop deaktiveren.
            if (animateBMPLoopCount >= animateBMPLimitLoops)
            {
                animateBMPAktivLoop = false;
                return;
            }
        }
    }

    const unsigned long frameMillis = millis();
    ClearBMPArea();
    if (animationRenderedFrames > 0 && frameMillis - animationLastRenderedMillis > animationMaxFrameGap)
        animationMaxFrameGap = frameMillis - animationLastRenderedMillis;
    animationLastRenderedMillis = frameMillis;
    animationRenderedFrames++;

    matrix->drawRGBBitmap(bmpPosX, bmpPosY, animationBmpList.get() + animateBMPCounter * animationBmpPixels, bmpWidth, bmpHeight);

    memcpy(bmpArray.get(), animationBmpList.get() + animateBMPCounter * animationBmpPixels, animationBmpPixels * sizeof(uint16_t));
    RestoreScreenBars();
    FinishScreenBars();

    // Soll der Loop wieder zurücklaufen?
    if (animateBMPReverse)
    {
        animateBMPCounter--;
    }
    else
    {
        animateBMPCounter++;
    }

    if (isShowRequired)
    {
        ComposeIconOverlays(frameMillis);
#if defined(ESP8266)
        const uint32_t sentBefore = _frame_cnt;
#endif
        matrix->show();
#if defined(ESP8266)
        if (_frame_cnt == sentBefore)
            animationFailedLedFrames++;
        else
            colorTransferPending = false;
#endif
    }
}

namespace
{
bool compositeBitmap = false;
static_assert(MATRIX_WIDTH <= 32, "Bitmap coverage uses one 32-bit mask per row");
uint32_t bitmapCoverage[MATRIX_HEIGHT];
}

void BeginBitmapSnapshot(bool composite)
{
    compositeBitmap = composite;
    if (composite)
        memset(bitmapCoverage, 0, sizeof(bitmapCoverage));
}

void DrawCachedBitmap()
{
    if (!withBMP || !bmpArray)
        return;
    if (!compositeBitmap)
    {
        matrix->drawRGBBitmap(bmpPosX, bmpPosY, bmpArray.get(), bmpWidth, bmpHeight);
        return;
    }

    // Keep text visible in gaps while still painting black bitmap pixels.
    for (int y = 0; y < MATRIX_HEIGHT; ++y)
    {
        for (uint32_t row = bitmapCoverage[y]; row; row &= row - 1)
        {
            const int x = __builtin_ctz(row);
            matrix->drawPixel(x, y, bmpArray[y * MATRIX_WIDTH + x]);
        }
    }
}

void DrawSingleBitmap(JsonObject &json)
{
    int16_t h = json["size"]["height"].as<int16_t>();
    int16_t w = json["size"]["width"].as<int16_t>();
    int16_t x = json["position"]["x"].as<int16_t>();
    int16_t y = json["position"]["y"].as<int16_t>();

    if (w <= 0 || h <= 0 || w > MATRIX_WIDTH || h > MATRIX_HEIGHT ||
        !json["data"].is<JsonArray>() || json["data"].as<JsonArray>().size() != static_cast<size_t>(w * h))
    {
        Log(F("Bitmap"), F("Invalid dimensions or pixel count"));
        return;
    }
    if (!PrepareBitmapStorage())
    {
        Log(F("Bitmap"), F("Insufficient snapshot memory"));
        return;
    }
    bmpHeight = h;
    bmpWidth = w;
    bmpPosX = x;
    bmpPosY = y;
    withBMP = true;

    JsonArray &pixels = json["data"].as<JsonArray>();
    auto it = pixels.begin();
    size_t index = 0;
    for (int row = 0; row < h; ++row)
    {
        const int pixelY = y + row;
        for (int col = 0; col < w; ++col, ++it, ++index)
        {
            const int pixelX = x + col;
            const uint16_t pixel = (*it).as<uint16_t>();
            matrix->drawPixel(pixelX, pixelY, pixel);
            if (!compositeBitmap)
            {
                bmpArray[index] = pixel;
            }
            else if (pixelX >= 0 && pixelX < MATRIX_WIDTH && pixelY >= 0 && pixelY < MATRIX_HEIGHT)
            {
                bmpArray[pixelY * MATRIX_WIDTH + pixelX] = pixel;
                bitmapCoverage[pixelY] |= uint32_t{1} << pixelX;
            }
        }
    }
}

void DrawClock(bool fromJSON)
{

    char date[14];
    char time[14];

    int xPosTime = 0;

    // use Adafruit 7px font as large clock font by default
    uint clockFontChoice = 1;
    if (clockFatFont) // use fat 8px clock font if set explicitly
    {
        clockFontChoice = 2;
    }
    else if (clockLargeFont) // use large 8px clock font if set explicitly
    {
        clockFontChoice = 3;
    }

    // check if a large font is set
    bool clockFontIsLarge = false;
    if (clockLargeFont || clockFatFont)
    {
        clockFontIsLarge = true;
    }

    if (clockDateDayMonth)
    {
        sprintf_P(date, PSTR("%02d.%02d."), day(), month());
    }
    else
    {
        sprintf_P(date, PSTR("%02d/%02d"), month(), day());
    }

    if (clock24Hours && clockWithSeconds && !clockFontIsLarge)
    {
        xPosTime = 2;
        sprintf_P(time, PSTR("%02d:%02d:%02d"), hour(), minute(), second());
    }
    else if (!clock24Hours)
    {
        xPosTime = 2;

        if (clockBlink && clockBlinkAnimated)
        {
            clockBlink = false;
            if (!clockFontIsLarge)
            {
                sprintf_P(time, PSTR("%2d %02d %s"), hourFormat12(), minute(), isAM() ? "AM" : "PM");
            }
            else
            {
                sprintf_P(time, PSTR("%2d %02d"), hourFormat12(), minute());
            }
        }
        else
        {
            clockBlink = !clockBlink;
            if (!clockFontIsLarge)
            {
                sprintf_P(time, PSTR("%2d:%02d %s"), hourFormat12(), minute(), isAM() ? "AM" : "PM");
            }
            else
            {
                sprintf_P(time, PSTR("%2d:%02d"), hourFormat12(), minute());
            }
        }
    }
    else
    {
        xPosTime = 7;

        if (clockBlink && clockBlinkAnimated)
        {
            clockBlink = false;
            sprintf_P(time, PSTR("%02d %02d"), hour(), minute());
        }
        else
        {
            clockBlink = !clockBlink;
            sprintf_P(time, PSTR("%02d:%02d"), hour(), minute());
        }
    }

    bool showDate = false;
    bool switchPage = false;
    if (clockSwitchAktiv && fromJSON)
    {
        clockCounterClock = clockSwitchSec > 0 ? 1 : 0;
        clockCounterDate = 0;
    }
    else if (clockSwitchAktiv)
    {
        if (clockCounterClock <= clockSwitchSec)
        {
            showDate = ++clockCounterClock > clockSwitchSec;
            switchPage = showDate;
            if (switchPage)
                clockCounterDate = 0;
        }
        else
        {
            switchPage = ++clockCounterDate >= clockSwitchSec;
            showDate = !switchPage;
            if (switchPage)
                clockCounterClock = 0;
        }
    }

    const bool transitionPrepared = switchPage && !fromJSON &&
        PrepareClockTransition(clockDateTransition, clockFontIsLarge, clockDrawWeekDays && !clockFontIsLarge);
    matrix->clear();
    const String text(showDate ? date : time);
    if (clockFontIsLarge)
        DrawTextHelper(text, clockFontChoice, true, false, false, false, clockColorR, clockColorG, clockColorB, 0, 1);
    else
        DrawText(text, false, clockColorR, clockColorG, clockColorB, showDate ? 7 : xPosTime, 1);

    if (!clockFontIsLarge && clockDrawWeekDays)
    {
        DrawWeekDay();
    }

    if (transitionPrepared)
        StartScreenTransition();
    else if (!fromJSON)
        ShowScreenContentFrame();
}

void DrawWeekDay()
{
    // The Libary works with dayOfWeek with Sunday = 1...
    // So Sunday = 1 <-> Saturday = 7
    int weekDayNumber = 0;
    if (clockDayOfWeekFirstMonday)
    {
        weekDayNumber = DayOfWeekFirstMonday(dayOfWeek(now()) - 1);
    }
    else
    {
        weekDayNumber = dayOfWeek(now()) - 1;
    }

    for (int i = 0; i <= 6; i++)
    {
        if (i == weekDayNumber)
        {
            matrix->drawLine(2 + i * 4, 7, i * 4 + 4, 7, matrix->Color(clockColorR, clockColorG, clockColorB));
        }
        else
        {
            matrix->drawLine(2 + i * 4, 7, i * 4 + 4, 7, 21162);
        }
    }
}

