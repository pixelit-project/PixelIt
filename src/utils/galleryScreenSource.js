import { galleryMetadata } from './galleryCompatibility';
import { animationError, isBitmap } from './screenDesigner';

export function galleryId(value) {
    const input = String(value).trim().replace(/^#/, '');
    const id = Number(input);
    if (!/^\d+$/.test(input) || !Number.isSafeInteger(id) || id <= 0) {
        throw new Error('Enter a valid Gallery ID.');
    }
    return id;
}

export async function getGalleryScreenSource(id, cache, baseURL, signal) {
    const cached = cache.find(item => Number(item.id) === id);
    if (cached) return cached;
    const response = await fetch(`${baseURL.replace(/\/$/, '')}/GetBMPByID/${id}`, { signal });
    if (response.status === 400 || response.status === 404) throw new Error(`Gallery ID #${id} was not found.`);
    if (!response.ok) throw new Error(`The Gallery returned HTTP ${response.status}. Try again.`);
    return response.json();
}

export function galleryScreenBlock(item, animated, limits, animationDelay = 200) {
    const metadata = galleryMetadata(item);
    if (!metadata.valid || metadata.width > 32 || metadata.height > 8) {
        throw new Error('This Gallery item has invalid bitmap dimensions or data.');
    }
    if (animated && metadata.frames < 2) throw new Error('This Gallery item is a single image. Load it in the Bitmap block.');
    if (!animated && metadata.frames > 1) throw new Error('This Gallery item has multiple frames. Load it in the Animation block.');
    const size = { width: metadata.width, height: metadata.height };
    const frames = JSON.parse(`[${item.rgB565Array.trim().replace(/,$/, '')}]`);
    if (animated) {
        const block = { size, data: frames, animationDelay };
        const error = animationError(block, limits);
        if (error) throw new Error(error);
        return block;
    }
    const block = { size, data: frames[0] };
    if (!isBitmap(block)) throw new Error('This Gallery item contains invalid RGB565 pixels.');
    return block;
}
