<template>
    <div class="Liveview">
        <canvas ref="canvas" class="matrix-canvas" role="img" :aria-label="label" :width="canvasSize.width" :height="canvasSize.height" v-on="$listeners"></canvas>
    </div>
</template>

<script>
import { drawMatrix, matrixCanvasSize, matrixPixelStyle } from '../utils/matrixCanvas';

export default {
    name: 'Liveview',
    props: {
        label: {
            type: String,
            default: 'Live preview of the PixelIt display',
        },
        data: {
            type: Array,
            required: true,
        },
        options: {
            type: Object,
            default: () => {},
        },
    },
    mounted() {
        this.canvas = this.$refs.canvas;
        this.ctx = this.canvas.getContext('2d');
        this.drawCanvas(); // Call the drawing method
    },
    watch: {
        data: 'drawCanvas',
        canvasSettings() {
            this.$nextTick(this.drawCanvas);
        },
    },
    computed: {
        canvasSettings() {
            return { ...matrixPixelStyle, cols: 8, rows: 8, ...this.options };
        },
        canvasSize() {
            return matrixCanvasSize(this.canvasSettings);
        },
    },
    data() {
        return {
            canvas: null,
            ctx: null,
        };
    },
    methods: {
        drawCanvas() {
            drawMatrix(this.ctx, this.canvasSettings, index => '#' + (this.data[index] || '000000'));
        },
    },
};
</script>
