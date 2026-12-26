"""Host regression test for screen text color parsing and rendering."""
from pathlib import Path
import shutil
import subprocess
import tempfile

root = Path(__file__).resolve().parents[2]
source = (root / "src/Display.cpp").read_text()
renderer = source[source.index("namespace\n{"):source.index("} // namespace") + len("} // namespace")]
bar_state = source[source.index("constexpr uint32_t colorFrameIntervalMs"):source.index("uint32_t colorPhaseStart")]
bar_renderer = source[source.index("void DrawScreenBar"):source.index("void DrawTextHelper")]
color_service = source[source.index("void ServiceScreenColorAnimations"):source.index("\nnamespace", source.index("void ServiceScreenColorAnimations"))]
scroll_step = source[source.index("void ScrollText("):source.index("\nnamespace", source.index("void ScrollText("))]
icon_overlays = source[source.index("void ComposeIconOverlays"):source.index("void AnimateBMP")]
icon_overlays = icon_overlays[:icon_overlays.index("} // namespace")]
matrix_header = (root / "include/TextGradientMatrix.h").read_text()
matrix_class = matrix_header[matrix_header.index("class TextGradientMatrix"):]
json_include = next((root / ".pio/libdeps").glob("*/ArduinoJson/src"))

stubs = r"""
#include <ArduinoJson.h>
#include <cassert>
#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

using String = std::string;
constexpr int MATRIX_WIDTH = 32, MATRIX_HEIGHT = 8;
struct CRGB {
    uint8_t r, g, b;
    CRGB() = default;
    CRGB(unsigned rgb) : r(rgb >> 16), g(rgb >> 8), b(rgb) {}
    CRGB(uint8_t r, uint8_t g, uint8_t b) : r(r), g(g), b(b) {}
};
struct CHSV {
    uint8_t hue;
    CHSV(uint8_t hue, int, int) : hue(hue) {}
};
void hsv2rgb_rainbow(CHSV hsv, CRGB &rgb) { rgb = CRGB(0, hsv.hue, 255); }
CRGB blend(CRGB from, CRGB to, uint8_t amount) {
    if (amount == 0) return from;
    if (amount == 255) return to;
    return CRGB(0x808080);
}
struct FastLED_NeoMatrix {
    uint16_t color = 0;
    unsigned prints = 0;
    int16_t cursorX = 0, cursorY = 0;
    int16_t width() { return MATRIX_WIDTH; }
    int16_t height() { return MATRIX_HEIGHT; }
    int16_t getCursorX() { return cursorX; }
    int16_t getCursorY() { return cursorY; }
    String written;
    std::vector<uint16_t> colors;
    static uint16_t Color(uint8_t r, uint8_t g, uint8_t b) {
        return ((r & 0xf8) << 8) | ((g & 0xfc) << 3) | (b >> 3);
    }
    void setTextColor(uint16_t value) { color = value; }
    void setFont(const void *) {}
    void setCursor(int x, int y) { cursorX = x; cursorY = y; }
    void write(uint8_t value) {
        written += value;
        if (value == '?') {
            writePixel(cursorX, cursorY, color);
            writePixel(cursorX + 1, cursorY, color);
            writePixel(cursorX, cursorY + 1, color);
            writePixel(cursorX + 1, cursorY + 1, color);
        } else {
            colors.push_back(color);
        }
        cursorX += 2;
    }
    uint16_t pixels[MATRIX_HEIGHT][MATRIX_WIDTH]{};
    virtual void drawPixel(int16_t x, int16_t y, uint16_t color) {
        if (x >= 0 && y >= 0 && x < width() && y < height()) {
            colors.push_back(color);
            pixels[y][x] = color;
        }
    }
    virtual void writePixel(int16_t x, int16_t y, uint16_t color) { drawPixel(x, y, color); }

    void print(const String &) { ++prints; }
};
"""

matrix_instance = "TextGradientMatrix display; TextGradientMatrix *matrix = &display;\n"
bar_stubs = r"""
bool scrollTextAktivLoop = false, clockAktiv = false;
bool animateBMPAktivLoop = false, ledColorRefresh = false;
uint32_t _frame_cnt = 0;
bool failColorTransfer = false;
bool animatedTextVisible = false;
unsigned long animateBMPDelay = 300, animateBMPPrevMillis = 1500;
unsigned colorFrames = 0;
uint32_t colorFrameLast = 0;
bool RedrawAnimatedText(uint32_t now) {
    if (!scrollColors.cycleMs) return false;
    colorFrameLast = now;
    return true;
}
int animatedTextX = 0;
int animatedTextY = 0;
const void *animatedTextFont = nullptr;
String scrollTextString;
unsigned long scrollTextDelay = 100, scrollTextPrevMillis = 1750;
int scrollCurPos = 32, scrollxAvailableTextSpace = 24, scrollxTextWidth = 64;
unsigned overlays = 0;
void ShowScreenContentFrame() {
    assert(ledColorRefresh);
    ++colorFrames;
    if (!failColorTransfer) ++_frame_cnt;
}
void DrawScrollingTextFrame(int x, bool, bool show = true) {
    animatedTextX = x;
    if (show) ShowScreenContentFrame();
    else ++overlays;
}
void ScrollText(bool, bool show = true);
uint32_t testMillis = 1000;
uint32_t millis() { return testMillis; }
void HEXtoRGB(String hex, uint8_t &r, uint8_t &g, uint8_t &b) {
    const auto rgb = strtoul(hex.c_str() + 1, nullptr, 16);
    r = rgb >> 16;
    g = rgb >> 8;
    b = rgb;
}
"""
checks = r"""
int main() {
    DynamicJsonBuffer buffer;
    const auto &options = buffer.parseObject(R"({
        "gradientEnd": "#0000ff",
        "characterColors": ["#000000", null, "#fF0", "#00FF00"]
    })");
    TextColors colors{};
    colors.base = CRGB(0xff0000);
    ReadTextColors(colors, options, 5);
    const auto expected = std::vector<uint16_t>{0, 0x8410, 0x8410, 0x07e0, 0x001f};
    PrintText("A BCD", colors);
    assert(display.written == "A BCD" && display.colors == expected);
    assert(display.color == 0xf800);

    // A scrolling frame reuses the copied colors after the JSON has expired.
    scrollColors = colors;
    buffer.clear();
    display.colors.clear();
    PrintText("A BCD", scrollColors);
    assert(display.colors == expected);

    display.colors.clear();
    PrintText("x", TextColors{CRGB(0xff0000), CRGB(0x0000ff), true});
    assert(display.colors == std::vector<uint16_t>{0xf800});

    const auto &rainbow = buffer.parseObject(R"({"rainbow": true, "gradientEnd": "#00ff00"})");
    colors = TextColors{};
    ReadTextColors(colors, rainbow, 2);
    display.colors.clear();
    PrintText("AB", colors);
    assert((display.colors == std::vector<uint16_t>{0x001f, 0x041f}));

    auto &many = buffer.createObject();
    auto &array = many.createNestedArray("characterColors");
    for (unsigned i = 0; i < 65; ++i) array.add("#ffffff");
    colors = TextColors{};
    ReadTextColors(colors, many, 65);
    display.colors.clear();
    PrintText(String(65, 'x'), colors);
    assert(display.colors[63] == 0xffff && display.colors[64] == 0);

    const auto checkDirection = [&](const char *direction, std::vector<uint16_t> expected) {
        DynamicJsonBuffer json;
        auto &options = json.createObject();
        options["gradientDirection"] = direction;
        options["gradientEnd"] = "#0000ff";
        colors = TextColors{};
        colors.base = CRGB(0xff0000);
        colors.boundsWidth = 2;
        colors.boundsHeight = 2;
        ReadTextColors(colors, options, 1);
        display.colors.clear();
        display.cursorX = 7;
        display.cursorY = 2;
        PrintText("?", colors);
        assert(display.colors == expected);

        // Repainting at a different X keeps the gradient attached to the text.
        display.colors.clear();
        display.cursorX = 2;
        PrintText("?", colors);
        assert(display.colors == expected);
    };
    checkDirection("leftToRight", {0xf800, 0x001f, 0xf800, 0x001f});
    checkDirection("rightToLeft", {0x001f, 0xf800, 0x001f, 0xf800});
    checkDirection("topToBottom", {0xf800, 0xf800, 0x001f, 0x001f});
    checkDirection("bottomToTop", {0x001f, 0x001f, 0xf800, 0xf800});
    checkDirection("topLeftToBottomRight", {0xf800, 0x8410, 0x8410, 0x001f});
    checkDirection("bottomRightToTopLeft", {0x001f, 0x8410, 0x8410, 0xf800});
    checkDirection("topRightToBottomLeft", {0x8410, 0xf800, 0x001f, 0x8410});
    checkDirection("bottomLeftToTopRight", {0x8410, 0x001f, 0xf800, 0x8410});
    checkDirection("invalid", {0xf800, 0xf800, 0xf800, 0xf800});

    DynamicJsonBuffer directional;
    auto &overrides = directional.parseObject(R"({
        "gradientDirection": "leftToRight", "gradientEnd": "#0000ff",
        "characterColors": ["#00ff00", null]
    })");
    colors = TextColors{};
    colors.base = CRGB(0xff0000);
    colors.boundsWidth = 4;
    colors.boundsHeight = 2;
    ReadTextColors(colors, overrides, 2);
    display.colors.clear();
    display.cursorX = 0;
    PrintText("??", colors);
    assert((display.colors == std::vector<uint16_t>{
        0x07e0, 0x07e0, 0x07e0, 0x07e0, 0x8410, 0x001f, 0x8410, 0x001f
    }));
    display.colors.clear();
    display.cursorX = -3;
    PrintText("??", colors);
    assert((display.colors == std::vector<uint16_t>{0x001f, 0x001f}));

    auto &motion = directional.parseObject(R"({"gradientEnd":"#0000ff","gradientCycleMs":1800})");
    colors = TextColors{};
    ReadTextColors(colors, motion, 2);
    assert(colors.cycleMs == 1800 && colors.xAxis == 1 && colors.yAxis == 0);
    for (const char *invalid : {"true", "0", "249", "60001", "500.5", "\"1800\""}) {
        DynamicJsonBuffer json;
        const String input = String("{\"rainbow\":true,\"gradientCycleMs\":") + invalid + "}";
        colors = TextColors{};
        ReadTextColors(colors, json.parseObject(input.c_str()), 2);
        assert(colors.cycleMs == 0 && colors.xAxis == 0);
    }
    assert(MovingColorAmount(0, 0) == 0);
    assert(MovingColorAmount(64, 0) == MovingColorAmount(128, 64));
    assert(MovingColorAmount(1, 255) == MovingColorAmount(2, 0));

    DynamicJsonBuffer bars;
    auto &reverse = bars.parseObject(R"({
        "hexColor":"#ff0000","gradientEnd":"#0000ff","pixelColors":[null,"#00ff00"],
        "position":{"x":3,"y":3,"x2":0,"y2":3}
    })");
    DrawScreenBar(reverse);
    display.drawPixel(3, 3, 0xffff);  // An icon covers a static bar.
    RestoreScreenBars();
    FinishScreenBars();
    assert(display.pixels[3][3] == 0xf800);
    assert(display.pixels[3][2] == 0x07e0);
    assert(display.pixels[3][0] == 0x001f);

    auto &moving = bars.parseObject(R"({
        "rainbow":true,"gradientCycleMs":1000,"pixelColors":["#00ff00"],
        "position":{"x":0,"y":0,"x2":7,"y2":0}
    })");
    DrawScreenBar(moving);
    // Bitmap pixels may cover the bar before the overlay is restored.
    display.drawPixel(3, 0, 0xffff);
    RestoreScreenBars();
    assert(display.pixels[0][3] != 0xffff);
    display.writePixel(1, 0, 0xffff);  // A glyph covers the bar.
    display.drawPixel(2, 0, 0);        // An opaque black bitmap pixel covers it too.
    FinishScreenBars();
    const auto initial = display.pixels[0][3];
    assert(!RedrawMovingBars(1039));
    assert(RedrawMovingBars(1500));
    assert(display.pixels[0][0] == 0x07e0);
    assert(display.pixels[0][1] == 0xffff);
    assert(display.pixels[0][2] == 0);
    assert(display.pixels[0][3] != initial);
    clockAktiv = true;
    assert(!RedrawMovingBars(2000));
    clockAktiv = false;
    animateBMPAktivLoop = true;
    ServiceScreenColorAnimations(1539);
    assert(colorFrames == 0);
    ServiceScreenColorAnimations(1540);
    assert(colorFrames == 1 && !ledColorRefresh);
    ServiceScreenColorAnimations(1786);
    ServiceScreenColorAnimations(1800);
    assert(colorFrames == 1 && animateBMPPrevMillis == 1500);
    ServiceScreenColorAnimations(1785);
    assert(colorFrames == 2);
    scrollTextAktivLoop = true;
    animateBMPPrevMillis = 1800;
    ServiceScreenColorAnimations(1820);
    assert(colorFrames == 3 && scrollCurPos == 32 && scrollTextPrevMillis == 1750);
    ServiceScreenColorAnimations(1850);
    assert(colorFrames == 4 && scrollCurPos == 31 && scrollTextPrevMillis == 1850);
    ServiceScreenColorAnimations(2090);
    assert(colorFrames == 4 && scrollCurPos == 31 && !ledColorRefresh);
    ComposeIconOverlays(2100);
    assert(colorFrames == 4 && scrollCurPos == 30 && scrollTextPrevMillis == 2100);
    ComposeIconOverlays(2110);
    assert(overlays == 2 && scrollCurPos == 30 && colorFrames == 4);
    animateBMPAktivLoop = false;
    scrollTextAktivLoop = false;
    scrollColors.cycleMs = 800;
    colorFrameLast = 2195;
    barFrameLast = 2180;
    ServiceScreenColorAnimations(2220);
    assert(colorFrames == 5 && barFrameLast == 2220 && colorFrameLast == 2220);
    ServiceScreenColorAnimations(2235);
    assert(colorFrames == 5);
    failColorTransfer = true;
    testMillis = 2260;
    ServiceScreenColorAnimations(2260);
    assert(colorFrames == 6);
    ServiceScreenColorAnimations(2270);
    assert(colorFrames == 6);
    failColorTransfer = false;
    testMillis = 2280;
    ServiceScreenColorAnimations(2280);
    assert(colorFrames == 7);
    ServiceScreenColorAnimations(2290);
    assert(colorFrames == 7);

    auto &clipped = bars.parseObject(R"({
        "hexColor":"#ff0000","pixelColors":[null,null,"#0000ff"],
        "position":{"x":-2,"y":7,"x2":32767,"y2":7}
    })");
    DrawScreenBar(clipped);
    assert(display.pixels[7][0] == 0x001f);
    assert(display.pixels[7][31] == 0xf800);

    scrollTextAktivLoop = true;
    scrollCurPos = -55;
    ServiceScreenColorAnimations(2400);
    assert(animatedTextX == -56);
    ServiceScreenColorAnimations(2500);
    assert(animatedTextX == 31 && colorFrames == 9);

    PrintText("solid", TextColors{});
    assert(display.prints == 1);
}
"""

with tempfile.TemporaryDirectory() as temp:
    cpp = Path(temp) / "text_colors.cpp"
    binary = Path(temp) / "text_colors"
    cpp.write_text(stubs + matrix_class + matrix_instance + renderer + bar_stubs + bar_state
                   + bar_renderer + scroll_step + color_service + icon_overlays + checks)
    subprocess.run([shutil.which("clang++") or "c++", "-std=c++17", "-DESP8266", "-I", str(json_include),
                    str(cpp), "-o", str(binary)], check=True)
    subprocess.run([str(binary)], check=True)
print("Text and bar color parsing and rendering tests passed")
