export const transitions = [
    ['Random', 'random'], ['Fade', 'fade'], ['Colored Bar Wipe', 'coloredBarWipe'],
    ['Zigzag Wipe', 'zigzagWipe'], ['Curtain', 'curtain'], ['Pixel Dissolve', 'pixelDissolve'],
    ['Slide', 'slide'], ['Vertical Slide', 'verticalSlide'], ['Blinds', 'blinds'],
    ['CRT', 'crt'], ['Glitch', 'glitch'], ['Bitmap Wipe', 'bitmapWipe'],
].map(([text, value]) => ({ text, value }));

export function isObject(value) {
    return value !== null && typeof value === 'object' && !Array.isArray(value);
}

export function importScreenCall(source) {
    const payload = JSON.parse(source);
    if (!isObject(payload) || ('setScreen' in payload && !isObject(payload.setScreen))) {
        throw new Error('Enter a screen object or a WebSocket message with a setScreen object.');
    }
    return 'setScreen' in payload
        ? { screen: payload.setScreen, envelope: payload }
        : { screen: payload, envelope: null };
}

export function isBitmap(bitmap) {
    if (!isObject(bitmap) || !isObject(bitmap.size) || !Array.isArray(bitmap.data)) return false;
    const { width, height } = bitmap.size;
    return Number.isInteger(width) && width > 0 && width <= 32 &&
        Number.isInteger(height) && height > 0 && height <= 8 && bitmap.data.length === width * height &&
        bitmap.data.every(pixel => Number.isInteger(pixel) && pixel >= 0 && pixel <= 65535);
}

export function isDuration(value) {
    return Number.isInteger(value) && value >= 0 && value <= 2147483647;
}

export function animationSize(animation) {
    return animation.size === undefined ? { width: 8, height: 8 } : animation.size;
}

export function animationError(animation, limits = {}) {
    if (!isObject(animation) || !Array.isArray(animation.data) || !animation.data.length) {
        return 'Add animation frames in Pixel Creator.';
    }
    const size = animationSize(animation);
    if (!isBitmap({ size, data: animation.data[0] })) return 'Animation frames must match their RGB565 dimensions.';
    const maximum = Math.min(limits.frames || 28, Math.floor((limits.pixels || 1792) / (size.width * size.height)));
    if (animation.data.length > maximum) return `This device supports up to ${maximum} frames at ${size.width}×${size.height}.`;
    if (!animation.data.every(data => isBitmap({ size, data }))) return 'Animation frames must match their RGB565 dimensions.';
    if (!Number.isInteger(animation.animationDelay) || animation.animationDelay <= 0 || animation.animationDelay > 65535) {
        return 'Enter a frame delay from 1 to 65535 ms.';
    }
    if (animation.limitLoops !== undefined && !isDuration(animation.limitLoops)) return 'Enter a non-negative loop count.';
    return '';
}

export function isLine(line) {
    if (!isObject(line) || !isObject(line.position)) return false;
    return ['x', 'y', 'x2', 'y2'].every((key) => {
        const value = line.position[key];
        return Number.isInteger(value) && value >= -32768 && value <= 32767;
    });
}

const screenKeys = ['text', 'bitmap', 'bitmaps', 'bitmapAnimation', 'bar', 'bars', 'clock', 'switchAnimation'];

export function testMessage(screen, duration, limits = {}) {
    if (Object.keys(screen).some(key => !screenKeys.includes(key))) {
        throw new Error('This import contains extra device commands. Use Test tools to send the full payload.');
    }
    const content = screenKeys.slice(0, 6).some(key => key in screen);
    if (!content && !('clock' in screen) && !screen.switchAnimation?.aktiv) throw new Error('Add a screen block first.');
    if ('clock' in screen && !isObject(screen.clock)) throw new Error('Use an object for clock settings.');
    if ('clock' in screen && content) throw new Error('The clock occupies the whole display. Use a screen with only the Clock and Transition blocks.');
    if ('text' in screen && (!isObject(screen.text) || typeof screen.text.textString !== 'string' || !screen.text.textString.trim())) {
        throw new Error('Enter text or remove the text block.');
    }
    if ('bitmap' in screen && !isBitmap(screen.bitmap)) throw new Error('Enter a valid RGB565 bitmap.');
    if ('bitmaps' in screen && (!Array.isArray(screen.bitmaps) || !screen.bitmaps.length || !screen.bitmaps.every(isBitmap))) {
        throw new Error('Each bitmap needs valid RGB565 pixel data and dimensions.');
    }
    const staticPixels = (screen.bitmap?.data.length || 0)
        + (screen.bitmaps || []).reduce((total, bitmap) => total + bitmap.data.length, 0);
    if (staticPixels > (limits.bitmapPixels || 256)) {
        throw new Error('For the device test, static bitmaps together must fit one matrix of RGB565 pixels.');
    }
    if (('bar' in screen && !isLine(screen.bar)) ||
        ('bars' in screen && (!Array.isArray(screen.bars) || !screen.bars.length || !screen.bars.every(isLine)))) {
        throw new Error('Set four whole-number coordinates for every line.');
    }
    if ('bitmapAnimation' in screen) {
        const error = animationError(screen.bitmapAnimation, limits);
        if (error) throw new Error(error);
    }
    if ('switchAnimation' in screen && (!isObject(screen.switchAnimation) ||
        (screen.switchAnimation.aktiv && !transitions.some(item => item.value === screen.switchAnimation.animation)))) {
        throw new Error('Choose a supported transition before testing.');
    }
    const lines = [...(screen.bar ? [screen.bar] : []), ...(screen.bars || [])];
    if (lines.length > 32 || lines.some(({ position }) =>
        Math.abs(position.x2 - position.x) > 64 || Math.abs(position.y2 - position.y) > 16)) {
        throw new Error('Keep test lines near the matrix and use at most 32 lines.');
    }
    const effect = screen.switchAnimation;
    if (effect?.aktiv && effect.animation === 'bitmapWipe' && !isBitmap({ size: { width: effect.width, height: 8 }, data: effect.data })) {
        throw new Error('Choose pixels for the bitmap wipe.');
    }
    if (!isDuration(duration)) throw new Error('Enter a whole duration from 0 to 2147483647 ms.');
    const message = { forcedDuration: content ? duration : 0, setScreen: screen };
    const maxBytes = limits.messageBytes || 12288;
    if (new TextEncoder().encode(JSON.stringify(message)).length > maxBytes) {
        throw new Error(`The test message exceeds the device limit of ${maxBytes} bytes.`);
    }
    return message;
}

export const icons = [
    { name: 'Check', symbol: 'mdi-check', color: 0x57EA, rows: [0, 2, 6, 140, 216, 112, 32, 0] },
    { name: 'Heart', symbol: 'mdi-heart', color: 0xFA8A, rows: [0, 108, 254, 254, 124, 56, 16, 0] },
    { name: 'Bell', symbol: 'mdi-bell', color: 0xFDC0, rows: [16, 56, 124, 124, 124, 254, 16, 0] },
    { name: 'Star', symbol: 'mdi-star', color: 0xFFE0, rows: [16, 16, 254, 124, 56, 108, 68, 0] },
];

export function buildIcon(icon, x = 0, y = 0) {
    return {
        size: { width: 8, height: 8 },
        position: { x, y },
        data: icon.rows.flatMap(row => Array.from({ length: 8 }, (_, column) =>
            row & (128 >> column) ? icon.color : 0)),
    };
}
