import { importScreenCall, testMessage } from './screenDesigner';
import { layoutText, renderScreen, rgb565, textColorCycleDuration } from './screenPreview';

const normalizeFont = 'msg.text.bigFont = msg.text.bigFont === true || msg.text.bigFont === "true";\nreturn msg;';
const target = { entity_id: 'light.pixelit' };

export function isNativeHomeAssistant(flow) {
    return flow?.recipe?.platform === 'home-assistant';
}

export function isCompleteFlow(flow) {
    return flow?.recipe?.kind === 'complete';
}

export function flowPreview(flow, originalFrameTiming = false) {
    const previewScreen = flow.previewScreen ?? flow.screen;
    if (!previewScreen || (!flow.previewScreen && isNativeHomeAssistant(flow) && !isCompleteFlow(flow))) return null;
    const clock = { textString: '12:34', hexColor: '#FFFFFF', position: { x: 7, y: 1 } };
    const screen = previewScreen.clock ? { text: clock } : previewScreen;
    const text = screen.text || {};
    const layout = layoutText(text);
    const scrolling = layout.scrolls && layout.dots.length > 0;
    const total = screen.bitmapAnimation?.data?.length || 1;
    const previewFrames = scrolling ? 8 : Math.min(total, 8);
    if (originalFrameTiming && total > 1) {
        const { animationDelay, limitLoops } = screen.bitmapAnimation;
        return {
            sizeX: 32, sizeY: 8,
            renderPixels: elapsed => {
                const index = Math.floor(elapsed / animationDelay);
                const frame = limitLoops && index >= total * limitLoops ? total - 1 : index % total;
                const scrollX = scrolling ? 24 - (Math.floor(elapsed / 250) % previewFrames) * Math.ceil((layout.width + 24) / previewFrames) : null;
                return renderScreen(screen, layout, scrollX, frame);
            },
        };
    }
    const textCycle = textColorCycleDuration(text);
    const bars = [screen.bar, ...(Array.isArray(screen.bars) ? screen.bars : [])];
    const hasColorCycle = textCycle || bars.some(bar => bar && textColorCycleDuration(bar));
    const draw = (index, elapsed) => {
        const scrollX = scrolling ? 24 - index * Math.ceil((layout.width + 24) / previewFrames) : null;
        const phase = textCycle ? Math.floor((elapsed % textCycle) * 256 / textCycle) : 0;
        return renderScreen(screen, layout, scrollX, Math.floor(index * total / previewFrames), phase, elapsed);
    };
    if (hasColorCycle) {
        return {
            sizeX: 32, sizeY: 8,
            renderPixels: elapsed => draw(Math.floor(elapsed / 250) % previewFrames, elapsed),
        };
    }
    const frames = Array.from({ length: previewFrames }, (_, index) => Array.from(draw(index, 0)));
    return { sizeX: 32, sizeY: 8, rgB565Array: frames.map(frame => JSON.stringify(frame)).join(',') };
}

export async function imageExampleScreen(file) {
    if (!['image/png', 'image/jpeg', 'image/webp'].includes(file.type) || file.size > 4 * 1024 * 1024) {
        throw new Error('Select a PNG, JPEG or WebP image of up to 4 MB.');
    }
    const url = URL.createObjectURL(file);
    const image = new Image();
    try {
        image.src = url;
        try {
            await image.decode();
        } catch {
            throw new Error('The preview image could not be read.');
        }
        const width = 32;
        const height = 8;
        const scale = Math.min(width / image.naturalWidth, height / image.naturalHeight);
        const imageWidth = Math.max(1, Math.round(image.naturalWidth * scale));
        const imageHeight = Math.max(1, Math.round(image.naturalHeight * scale));
        const canvas = document.createElement('canvas');
        canvas.width = width;
        canvas.height = height;
        const context = canvas.getContext('2d', { alpha: false });
        if (!context) throw new Error('This browser could not create an image preview.');
        context.fillStyle = '#000000';
        context.fillRect(0, 0, width, height);
        context.imageSmoothingEnabled = scale < 1;
        context.drawImage(image, Math.floor((width - imageWidth) / 2), Math.floor((height - imageHeight) / 2), imageWidth, imageHeight);
        const { data } = context.getImageData(0, 0, width, height);
        const pixels = Array.from({ length: width * height }, (_, index) => {
            const offset = index * 4;
            return rgb565(data[offset], data[offset + 1], data[offset + 2]);
        });
        return { bitmap: { position: { x: 0, y: 0 }, size: { width, height }, data: pixels } };
    } finally {
        URL.revokeObjectURL(url);
    }
}

export function flowCommand(flow, limits) {
    if (limits?.width && (limits.width < 32 || limits.height < 8)) {
        throw new Error('This flow is designed for a 32 × 8 matrix.');
    }
    return testMessage(flow.screen, flow.duration * 1000, limits);
}

function yamlRootKeys(source) {
    // Read only mapping keys at the smallest indentation. The API parses and validates the full YAML.
    const keys = new Set();
    let indentation = Infinity;
    for (const match of source.matchAll(/^( *)(?:"([a-z_]+)"|'([a-z_]+)'|([a-z_]+))[ \t]*:(?=\s|$)/gm)) {
        const indent = match[1].length;
        if (indent < indentation) {
            keys.clear();
            indentation = indent;
        }
        if (indent === indentation) keys.add(match[2] || match[3] || match[4]);
    }
    return keys;
}

function validateAutomationKeys(keys) {
    const hasTrigger = keys.has('triggers') || keys.has('trigger');
    const hasActions = keys.has('actions') || keys.has('action');
    if (!hasTrigger && !keys.has('sequence') && !keys.has('choose')) {
        if (!hasActions || (keys.has('action') && keys.has('data') && !keys.has('actions'))) return;
    }
    if (!hasTrigger || !hasActions || keys.has('sequence') || keys.has('choose')) {
        throw new Error('Paste a complete Home Assistant automation with top-level triggers and actions. A sequence or Choose fragment is incomplete.');
    }
}

export function importFlowSource(source) {
    let parsed;
    try {
        parsed = JSON.parse(source);
    } catch (error) {
        if (/^\s*(?:(?:[a-z_]+|["'][a-z_]+["'])\s*:|#|---)/m.test(source) && !['[', '{'].includes(source.trim()[0])) {
            const keys = yamlRootKeys(source);
            validateAutomationKeys(keys);
            return { homeAssistant: source };
        }
        throw error;
    }
    if (parsed && (parsed.triggers || parsed.trigger || parsed.sequence || parsed.choose || parsed.actions || Array.isArray(parsed.action))) {
        validateAutomationKeys(new Set(Object.keys(parsed)));
        return { homeAssistant: source };
    }
    if (Array.isArray(parsed)) return { nodeRed: parsed };
    if (['pixelit.set_screen', 'pixelit.show_alert'].includes(parsed?.action)) {
        return { homeAssistant: source };
    }
    const { screen, envelope } = importScreenCall(source);
    const hold = envelope?.forcedDuration ?? 0;
    if (!Number.isInteger(hold) || hold % 1000 || (envelope && Object.keys(envelope).some(key => !['setScreen', 'forcedDuration'].includes(key)))) {
        throw new Error('Use a screen with a hold in whole seconds.');
    }
    return { screen, duration: hold / 1000 };
}

function nodeRedFlow(flow) {
    const prefix = 'pixelit-' + Date.now().toString(36) + '-' + Math.random().toString(36).slice(2);
    const id = name => prefix + '-' + name;
    const nodes = [{ id: id('tab'), type: 'tab', label: flow.name, disabled: false }];
    function add(type, key, next, fields = {}) {
        nodes.push({
            id: id(key), z: id('tab'), type, x: 140 + (nodes.length - 1) * 200, y: 100,
            wires: next ? [[id(next)]] : type === 'http request' ? [[]] : [], ...fields,
        });
    }
    const payload = { props: [{ p: 'payload' }], once: false, repeat: '', crontab: '' };
    if (flow.recipe) {
        const { text } = flow.screen;
        const color = text.hexColor.slice(1);
        const channel = offset => String(parseInt(color.slice(offset, offset + 2), 16));
        add('inject', 'start', 'init', { ...payload, payloadType: 'str', payload: flow.recipe.payload, name: 'Display text' });
        add('Screen Init', 'init', 'text', { inscreenName: 'flow-' + flow.id, induration: String(flow.duration) });
        add('Text', 'text', flow.recipe.normalizeFont ? 'font' : 'alert', {
            intextString: flow.recipe.usesPayload ? '{{msg.payload}}' : text.textString,
            inbigFont: String(text.bigFont), inscrollText: String(text.scrollText), inscrollTextDelay: String(text.scrollTextDelay),
            incenterText: String(text.centerText), inposX: String(text.position.x), inposY: String(text.position.y), incolorHex: text.hexColor,
            incolorR: channel(0), incolorG: channel(2), incolorB: channel(4),
        });
        if (flow.recipe.normalizeFont) {
            add('function', 'font', 'alert', { name: 'Normalize font flag', func: normalizeFont, outputs: 1, initialize: '', finalize: '', libs: [] });
        }
        add('Alert Screen', 'alert', 'core');
        add('Core', 'core', 'debug', { name: 'Set your PixelIt IP', ip: '', uuid: '', masterTopic: 'pixelit' });
        add('debug', 'debug', null, { name: 'PixelIt MQTT message', active: true, tosidebar: true, complete: 'true', targetType: 'full' });
    } else {
        add('inject', 'start', 'http', { ...payload, payloadType: 'json', payload: JSON.stringify(flow.screen), name: 'Display screen' });
        if (flow.duration) {
            nodes[1].props = Object.entries({ ...flow.screen, duration: flow.duration, screenName: 'flow-' + flow.id })
                .map(([p, value]) => ({ p, v: JSON.stringify(value), vt: 'json' }));
            nodes[1].wires = [[id('alert')]];
            add('Alert Screen', 'alert', 'core');
            add('Core', 'core', null, { name: 'Set your PixelIt IP', ip: '', uuid: '', masterTopic: 'pixelit', wires: [[]] });
        } else {
            add('http request', 'http', null, { name: 'Set the PixelIt URL', method: 'POST', ret: 'txt', url: 'http://pixelit.local/api/screen' });
        }
    }
    return nodes;
}

export function exportFlow(flow, format) {
    if (isCompleteFlow(flow)) {
        const nativeFormat = isNativeHomeAssistant(flow) ? 'ha' : 'node';
        if (format !== nativeFormat || !flow.recipe.source) throw new Error('The complete flow export is unavailable.');
        return flow.recipe.source;
    }
    if (isNativeHomeAssistant(flow)) {
        if (format !== 'ha') throw new Error('This automation runs in Home Assistant.');
        return flow.recipe.yaml;
    }
    if (format === 'json') return flow.screen;
    if (format === 'node') return nodeRedFlow(flow);
    if (format === 'ha') {
        if (flow.screen.bitmaps || Object.keys(flow.screen).every(key => key === 'switchAnimation')) {
            throw new Error('This Home Assistant integration requires a screen with one static bitmap at most, or other screen content.');
        }
        if (/{{|{%|{#/.test(JSON.stringify(flow.screen)) || /{{|{%|{#/.test(flow.name)) {
            throw new Error('Home Assistant treats template delimiters as expressions. Remove them before exporting.');
        }
        return flow.duration
            ? { action: 'pixelit.show_alert', target, data: { screen: flow.screen, duration: flow.duration } }
            : { action: 'pixelit.set_screen', target, data: { name: flow.name, screen: flow.screen } };
    }
    throw new Error('Unknown flow export format.');
}
