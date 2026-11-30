import { largeColumns, smallGlyphs } from './screenPreviewFonts';
import { animationSize, isBitmap, isLine } from './screenDesigner';

const axes = {
    leftToRight: [1, 0], rightToLeft: [-1, 0],
    topToBottom: [0, 1], bottomToTop: [0, -1],
    topLeftToBottomRight: [1, 1], bottomRightToTopLeft: [-1, -1],
    topRightToBottomLeft: [-1, 1], bottomLeftToTopRight: [1, -1],
};

const symbols = '€←↑→↓★📄♥↧🚗😀📁';
const symbolCodes = new Map(Array.from(symbols, (symbol, index) => [symbol, 0xde + index]));

function textCode(character) {
    const code = character.codePointAt(0);
    if (code > 0 && code <= 127) return code;
    if (code >= 0xa1 && code <= 0xff) return code - 34;
    return symbolCodes.get(character);
}

export function supportedCharacters(value) {
    return typeof value === 'string' ? Array.from(value).filter(character => textCode(character) !== undefined) : [];
}

export function coordinate(block, axis) {
    const value = Number(block.position && block.position[axis]);
    return Number.isFinite(value) ? Math.trunc(value) : 0;
}

export function layoutText(text) {
    const large = text.bigFont === true || text.bigFont === 1;
    const dots = [];
    let width = 0;
    let x = 0;
    let y = coordinate(text, 'y') + (large ? -1 : 5);
    const value = typeof text.textString === 'string' ? text.textString : '';
    let index = 0;
    for (const character of value) {
        const code = textCode(character);
        if (code === undefined) continue;
        const colorIndex = index++;
        if (code === 10) {
            x = 0;
            y += large ? 8 : 6;
        } else if (code !== 13 && large) {
            // Adafruit GFX's default CP437 compatibility skips glyph 176.
            const start = ((code >= 176 ? code + 1 : code) & 255) * 5;
            for (let column = 0; column < 5; column++) {
                for (let row = 0; row < 8; row++) {
                    if (largeColumns[start + column] & (1 << row)) dots.push([x + column, y + row, colorIndex]);
                }
            }
            x += 6;
            width = Math.max(width, x);
        } else if (code >= 32 && code <= 0xe9) {
            const [advance, offsetY, ...rows] = smallGlyphs[code - 32];
            rows.forEach((bits, row) => {
                for (let column = 0; column < 8; column++) {
                    if (bits & (128 >> column)) dots.push([x + column, y + offsetY + row, colorIndex]);
                }
            });
            // PixelIt subtracts four columns from the custom font's GFX bounds.
            width = Math.max(width, x + 4);
            x += advance;
        }
    }
    const left = coordinate(text, 'x');
    const available = (32 - left) & 65535;
    if (!large && width === 0) width = 65532;
    const centered = text.centerText && width < available ? Math.floor((available - width) / 2) : 0;
    return {
        dots, width, left, origin: left + centered,
        scrolls: text.scrollText === true || (text.scrollText === 'auto' && width > available),
    };
}

export function rgb565(red, green, blue) {
    return ((red & 248) << 8) | ((green & 252) << 3) | (blue >> 3);
}

function hexChannels(value) {
    if (typeof value !== 'string' || !/^#[a-f\d]{6}$/i.test(value)) return null;
    const rgb = parseInt(value.slice(1), 16);
    return [rgb >> 16, (rgb >> 8) & 255, rgb & 255];
}

export function textColorCycleDuration(text) {
    const duration = text.gradientCycleMs;
    return Number.isInteger(duration) && duration >= 250 && duration <= 60000 &&
        (text.rainbow === true || hexChannels(text.gradientEnd)) ? duration : 0;
}

function previewTextColors(text, dots, phase) {
    const { color, hexColor, characterColors, gradientDirection, gradientEnd, rainbow } = text;
    const { r = 0, g = 0, b = 0 } = color || {};
    const base = hexChannels(hexColor) || [r, g, b];
    const end = hexChannels(gradientEnd);
    const moving = textColorCycleDuration(text) > 0;
    const direction = typeof gradientDirection === 'string' && Object.prototype.hasOwnProperty.call(axes, gradientDirection);
    const [dx, dy] = direction ? axes[gradientDirection] : moving ? axes.leftToRight : [0, 0];
    let first = Infinity;
    let last = -Infinity;
    if (dx || dy) {
        for (const [column, y] of dots) {
            const point = column * dx + y * dy;
            first = Math.min(first, point);
            last = Math.max(last, point);
        }
    }
    const length = supportedCharacters(text.textString).length;
    const colorAt = colorEffect(base, end, rainbow === true, moving, phase);
    return (column, y, index) => {
        const override = Array.isArray(characterColors) && index < 64 ? hexChannels(characterColors[index]) : null;
        if (override) return rgb565(...override);
        const span = dx || dy ? last - first : length - 1;
        const distance = dx || dy ? column * dx + y * dy - first : index;
        return colorAt(distance, span);
    };
}

function colorEffect(base, end, rainbow, moving, phase) {
    const solid = rgb565(...base);
    return (distance, span) => {
        if (!end && !rainbow) return solid;
        if (!rainbow) {
            const position = Math.floor(255 * distance / Math.max(1, span + Number(moving)));
            const shifted = (position - phase) & 255;
            const amount = (moving ? Math.min(shifted, 255 - shifted) * 2 : position) / 255;
            return rgb565(...base.map((channel, offset) => Math.round(channel + (end[offset] - channel) * amount)));
        }
        // FastLED's rainbow palette differs from browser HSV.
        const hue = ((Math.floor(256 * distance / (span + 1)) - phase) & 255) / 256 * 6;
        const channel = (offset) => {
            const position = (offset + hue) % 6;
            return Math.round(255 * (1 - Math.max(0, Math.min(position, 4 - position, 1))));
        };
        return rgb565(channel(5), channel(3), channel(1));
    };
}

export function linePixels(line) {
    if (!isLine(line)) return [];
    let { x, y, x2, y2 } = line.position;
    const steep = Math.abs(y2 - y) > Math.abs(x2 - x);
    if (steep) [x, y, x2, y2] = [y, x, y2, x2];
    const reverse = x > x2;
    if (reverse) [x, y, x2, y2] = [x2, y2, x, y];
    const length = x2 - x;
    const rise = Math.abs(y2 - y);
    const step = y < y2 ? 1 : -1;
    const dots = [];
    // Rasterize only the visible portion, keeping indices anchored to the start.
    for (let column = Math.max(0, x); column <= Math.min(steep ? 7 : 31, x2); column++) {
        const distance = column - x;
        const count = length ? Math.floor((distance * rise + length - 1 - Math.floor(length / 2)) / length) : 0;
        const row = y + step * count;
        if (row < 0 || row >= (steep ? 32 : 8)) continue;
        dots.push([steep ? row : column, steep ? column : row, reverse ? length - distance : distance]);
    }
    return reverse ? dots.reverse() : dots;
}

function previewLineColors(line, elapsed, animate) {
    const { x, y, x2, y2 } = line.position;
    const { r = 0, g = 0, b = 0 } = line.color || {};
    const duration = animate ? textColorCycleDuration(line) : 0;
    const phase = duration ? Math.floor((elapsed % duration) * 256 / duration) : 0;
    const colorAt = colorEffect(hexChannels(line.hexColor) || [r, g, b], hexChannels(line.gradientEnd),
        line.rainbow === true, Boolean(duration), phase);
    const direction = Object.prototype.hasOwnProperty.call(axes, line.gradientDirection) ? axes[line.gradientDirection] : null;
    const first = direction ? x * direction[0] + y * direction[1] : 0;
    const last = direction ? x2 * direction[0] + y2 * direction[1] : Math.max(Math.abs(x2 - x), Math.abs(y2 - y));
    const span = Math.abs(last - first);
    return (column, row, index) => {
        const override = Array.isArray(line.pixelColors) && index < 64 ? hexChannels(line.pixelColors[index]) : null;
        if (override) return rgb565(...override);
        const distance = direction ? column * direction[0] + row * direction[1] - Math.min(first, last) : index;
        return colorAt(Math.max(0, Math.min(distance, span)), span);
    };
}

export function previewHex(pixel) {
    const r = (pixel >> 11) & 31;
    const g = (pixel >> 5) & 63;
    const b = pixel & 31;
    const rgb = (((r << 3) | (r >> 2)) << 16) | (((g << 2) | (g >> 4)) << 8) | (b << 3) | (b >> 2);
    return rgb.toString(16).padStart(6, '0');
}

export function renderScreen(screen, layout, scrollX = null, frame = 0, phase = 0, elapsed = 0) {
    const pixels = new Uint16Array(32 * 8);
    const plot = (x, y, pixel) => {
        if (x >= 0 && x < 32 && y >= 0 && y < 8) pixels[y * 32 + x] = pixel;
    };
    const bitmap = (image) => {
        if (!isBitmap(image)) return;
        const { data, size } = image;
        const x = coordinate(image, 'x');
        const y = coordinate(image, 'y');
        data.forEach((pixel, index) => plot(x + index % size.width, y + Math.floor(index / size.width), pixel));
    };
    const lines = [screen.bar, ...(Array.isArray(screen.bars) ? screen.bars : [])];
    const images = [screen.bitmap, ...(Array.isArray(screen.bitmaps) ? screen.bitmaps : [])];
    if (screen.bitmapAnimation && Array.isArray(screen.bitmapAnimation.data)) {
        const animation = screen.bitmapAnimation;
        images.push({ ...animation, size: animationSize(animation), data: animation.data[frame] });
    }
    if (scrollX === null) {
        let movingLines = 0;
        for (const line of lines) {
            if (!isLine(line)) continue;
            const animated = textColorCycleDuration(line) && ++movingLines <= 32;
            const lineColor = previewLineColors(line, elapsed, animated);
            for (const [x, y, index] of linePixels(line)) plot(x, y, lineColor(x, y, index));
        }
        images.forEach(bitmap);
    }
    if (screen.text) {
        const textColor = previewTextColors(screen.text, layout.dots, phase);
        for (const [column, y, index] of layout.dots) {
            const x = column + (scrollX === null ? layout.origin : scrollX);
            if (scrollX !== null && x < layout.left) continue;
            plot(x, y, textColor(column, y, index));
        }
    }
    if (scrollX !== null) {
        if (screen.bitmapAnimation) bitmap(images[images.length - 1]);
        else images.forEach(bitmap);
    }
    return pixels;
}
