const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const vm = require('node:vm');

const context = vm.createContext({});
for (const file of ['screenPreviewFonts', 'screenDesigner', 'screenPreview']) {
    const source = fs.readFileSync(path.join(__dirname, '../src/utils', file + '.js'), 'utf8')
        .replace(/^import .*;$/gm, '').replace(/^export /gm, '');
    vm.runInContext(source, context);
}
const { layoutText, renderScreen } = vm.runInContext('({ layoutText, renderScreen })', context);

const text = { textString: 'A', position: { x: 4, y: 1 }, hexColor: '#FFFFFF', scrollText: 'auto' };
const layout = layoutText(text);
assert.equal(layout.width, 4);
assert.equal(layout.scrolls, false);
const pixels = renderScreen({ text }, layout);
const rows = Array.from({ length: 5 }, (_, row) =>
    Array.from(pixels.slice((row + 1) * 32 + 4, (row + 1) * 32 + 7), pixel => pixel ? '#' : '.').join(''));
assert.deepEqual(rows, ['##.', '#.#', '###', '#.#', '#.#']);
assert.equal(pixels[4], 0);

const largeText = { ...text, bigFont: true, centerText: true };
const largeLayout = layoutText(largeText);
assert.equal(largeLayout.width, 6);
assert.equal(largeLayout.origin, 15);
const largePixels = renderScreen({ text: largeText }, largeLayout);
assert.equal(largePixels[17], 65535);
assert.equal(largePixels[15], 0);

const longText = { ...text, textString: 'AAAAAAA' };
const longLayout = layoutText(longText);
assert.equal(longLayout.width, 28);
assert.equal(longLayout.scrolls, false);
assert.equal(layoutText({ ...longText, position: { x: 5, y: 1 } }).scrolls, true);
assert.equal(layoutText({ ...text, textString: '😀A' }).width, 10);

const bitmap = { data: [0xf800], size: { width: 1, height: 1 }, position: { x: 4, y: 1 } };
assert.equal(renderScreen({ text, bitmap }, layout)[36], 65535);
assert.equal(renderScreen({ text, bitmap }, layout, 4)[36], 65535);
assert.equal(renderScreen({ text }, layout, 3)[35], 0);
assert.equal(renderScreen({ text }, layout, 3)[36], 65535);
console.log('Screen preview: firmware glyphs, origin, centering, scroll clipping and bitmap composition passed.');

const extraBitmap = { ...bitmap, data: [0x001f], position: { x: 31, y: 1 } };
const secondOverlay = { ...bitmap, data: [0], position: { x: 4, y: 1 } };
const scrolling = renderScreen({ text, bitmap, bitmaps: [extraBitmap] }, layout, 4);
assert.equal(scrolling[36], 65535);
assert.equal(scrolling[37], 65535);
assert.equal(scrolling[63], 0x001f);
assert.equal(renderScreen({ text, bitmap, bitmaps: [extraBitmap, secondOverlay] }, layout, 4)[36], 65535);

const line = { hexColor: '#00FF00', position: { x: 31, y: 7, x2: 0, y2: 7 } };
const linePixels = renderScreen({ bar: line }, layoutText({}));
assert.deepEqual(Array.from(linePixels.slice(7 * 32)), Array(32).fill(0x07e0));
const diagonal = { ...line, position: { x: -1, y: -1, x2: 2, y2: 2 } };
const diagonalPixels = renderScreen({ bar: diagonal }, layoutText({}));
assert.deepEqual(Array.from(diagonalPixels).flatMap((pixel, index) => pixel ? [index] : []), [0, 33, 66]);

const colored = { ...text, textString: 'AA', hexColor: '#FF0000', gradientEnd: '#0000FF' };
const coloredPixels = renderScreen({ text: colored }, layoutText(colored));
assert.equal(coloredPixels[36], 0xf800);
assert.equal(coloredPixels[40], 0x001f);

const cycling = { ...colored, gradientCycleMs: 1000, characterColors: ['#00FF00'] };
const cyclingLayout = layoutText(cycling);
const initialColors = renderScreen({ text: cycling }, cyclingLayout, null, 0, 0);
const halfCycle = renderScreen({ text: cycling }, cyclingLayout, null, 0, 128);
assert.equal(initialColors[36], 0x07e0);
assert.equal(halfCycle[36], 0x07e0);
assert.notEqual(initialColors[40], halfCycle[40]);
assert.equal(renderScreen({ text: colored }, layoutText(colored), null, 0, 128)[40], coloredPixels[40]);

const rainbow = { ...cycling, rainbow: true };
assert.notEqual(renderScreen({ text: rainbow }, cyclingLayout, null, 0, 0)[40],
    renderScreen({ text: rainbow }, cyclingLayout, null, 0, 128)[40]);

context.TextEncoder = TextEncoder;
const { testMessage } = vm.runInContext('({ testMessage })', context);
assert.equal(testMessage({ clock: {} }, 5000).forcedDuration, 0);
assert.equal(testMessage({ bars: [line] }, 5000).forcedDuration, 5000);
assert.throws(() => testMessage({ clock: {}, text }, 5000), /whole display/);
assert.throws(() => testMessage({ bar: { position: {} } }, 5000), /coordinates/);
const sequence = { animationDelay: 100, data: [Array(64).fill(0), Array(64).fill(65535)] };
assert.equal(testMessage({ bitmapAnimation: sequence }, 5000).setScreen.bitmapAnimation, sequence);
assert.throws(() => testMessage({ bitmapAnimation: sequence }, 5000, { frames: 1, pixels: 1792 }), /up to 1 frames/);
assert.throws(() => testMessage({ bitmapAnimation: sequence }, 5000, { messageBytes: 256 }), /device limit/);

const gradientLine = {
    hexColor: '#ff0000', gradientEnd: '#0000ff', position: { x: 7, y: 7, x2: 0, y2: 7 },
    pixelColors: [null, '#00ff00'],
};
const noText = layoutText({});
const gradientPixels = renderScreen({ bar: gradientLine }, noText);
assert.equal(gradientPixels[231], 0xf800);
assert.equal(gradientPixels[230], 0x07e0);
assert.equal(gradientPixels[224], 0x001f);
const directed = { ...gradientLine, gradientDirection: 'leftToRight' };
assert.equal(renderScreen({ bars: [directed] }, noText)[224], 0xf800);
const movingLine = { ...gradientLine, rainbow: true, gradientCycleMs: 1000 };
const t0 = renderScreen({ bar: movingLine }, noText, null, 0, 0, 0);
const t1 = renderScreen({ bar: movingLine }, noText, null, 0, 0, 500);
assert.notEqual(t0[231], t1[231]);
assert.equal(t1[230], 0x07e0);
const cover = { size: { width: 1, height: 1 }, position: { x: 7, y: 7 }, data: [0] };
assert.equal(renderScreen({ bar: movingLine, bitmap: cover }, noText, null, 0, 0, 500)[231], t1[231]);
assert.equal(renderScreen({ bar: movingLine }, noText, 0, 0, 0, 500)[231], t1[231]);
console.log('Line effects: direction, LED overrides, animated rainbow and composition passed.');
