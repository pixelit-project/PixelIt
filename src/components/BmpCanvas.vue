<template>
    <canvas class="matrix-canvas" :width="canvasSize.width" :height="canvasSize.height"></canvas>
</template>

<script>
import { drawMatrix, matrixCanvasSize, matrixPixelStyle } from '../utils/matrixCanvas';

export default {
    props: {
        bmp: {
            type: Object,
            required: true,
        },
    },
    computed: {
        canvasSettings() {
            const cols = Number(this.bmp.sizeX);
            const rows = Number(this.bmp.sizeY);
            // Bound the backing canvas for oversized catalogue images.
            const scale = Math.min(1, 32 / Math.max(cols, rows));
            return {
                cols, rows,
                rectWidth: matrixPixelStyle.rectWidth * scale,
                rectHeight: matrixPixelStyle.rectHeight * scale,
                padding: matrixPixelStyle.padding * scale,
            };
        },
        canvasSize() {
            return matrixCanvasSize(this.canvasSettings);
        },
    },
    mounted() {
        // Keep parsed frames and timers outside Vue's reactive state.
        this.frames = null;
        this.frameIndex = 0;
        this.animationTimer = null;
        this.animationStarted = null;
        this.isVisible = false;
        document.addEventListener('visibilitychange', this.updateAnimation);

        if (typeof IntersectionObserver === 'undefined') {
            this.isVisible = true;
            this.prepareFrames();
            this.updateAnimation();
            return;
        }

        this.preloadObserver = new IntersectionObserver((entries) => {
            if (entries.some((entry) => entry.isIntersecting)) {
                this.prepareFrames();
                this.preloadObserver.disconnect();
            }
        }, { rootMargin: '800px' });
        this.preloadObserver.observe(this.$el);

        this.visibilityObserver = new IntersectionObserver((entries) => {
            this.isVisible = entries[0].isIntersecting;
            if (this.isVisible) {
                this.prepareFrames();
            }
            this.updateAnimation();
        });
        this.visibilityObserver.observe(this.$el);
    },
    beforeDestroy() {
        this.stopAnimation();
        if (this.preloadObserver) this.preloadObserver.disconnect();
        if (this.visibilityObserver) this.visibilityObserver.disconnect();
        document.removeEventListener('visibilitychange', this.updateAnimation);
        this.frames = null;
    },
    watch: {
        bmp: {
            deep: true,
            handler() {
                this.stopAnimation();
                this.frames = null;
                this.frameIndex = 0;
                this.animationStarted = null;
                if (this.isVisible) {
                    this.$nextTick(() => {
                        if (!this.$el.isConnected || !this.isVisible) return;
                        this.prepareFrames();
                        this.updateAnimation();
                    });
                }
            },
        },
    },
    methods: {
        prepareFrames() {
            if (this.bmp.renderPixels) {
                if (this.animationStarted === null) this.redraw();
                return;
            }
            if (this.frames) return;
            let bmpArrayString = this.bmp.rgB565Array;
            if (bmpArrayString.endsWith(',')) {
                bmpArrayString = bmpArrayString.slice(0, -1);
            }
            this.frames = JSON.parse(`[${bmpArrayString}]`);
            this.redraw();
        },
        stopAnimation() {
            if (this.animationTimer !== null) {
                clearInterval(this.animationTimer);
                this.animationTimer = null;
            }
        },
        updateAnimation() {
            this.stopAnimation();
            if (!this.isVisible || document.hidden) return;
            if (this.bmp.renderPixels) {
                if (this.animationStarted === null) this.animationStarted = performance.now();
                this.animationTimer = setInterval(this.redraw, 60);
                return;
            }
            if (!this.frames || this.frames.length <= 1) return;
            this.animationTimer = setInterval(() => {
                this.frameIndex = (this.frameIndex + 1) % this.frames.length;
                this.redraw();
            }, 250);
        },
        redraw() {
            const { renderPixels } = this.bmp;
            const elapsed = this.animationStarted === null ? 0 : performance.now() - this.animationStarted;
            const bmp = renderPixels ? renderPixels(elapsed) : this.frames?.[this.frameIndex];
            if (!bmp) return;
            drawMatrix(this.$el.getContext('2d'), this.canvasSettings, index => {
                const [r, g, b] = RGB565IntToRGB(bmp[index]);
                return RGBToHEX(r, g, b);
            });
        },
    },
};

function RGB565IntToRGB(color) {
    const r = (((color >> 11) & 0x1f) * 527 + 23) >> 6;
    const g = (((color >> 5) & 0x3f) * 259 + 33) >> 6;
    const b = ((color & 0x1f) * 527 + 23) >> 6;
    return [r, g, b];
}

function RGBToHEX(red, green, blue) {
    const rgb = blue | (green << 8) | (red << 16);
    return '#' + (0x1000000 + rgb).toString(16).slice(1);
}
</script>
