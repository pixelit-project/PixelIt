<template>
    <BmpCanvas v-if="preview" :bmp="preview" width="256" height="64" flush pixel-grid class="flow-preview" />
    <HomeAssistantFlowPreview v-else-if="flow.recipe && flow.recipe.preview" :example="flow.recipe.preview" />
</template>

<script>
import BmpCanvas from './BmpCanvas';
import HomeAssistantFlowPreview from './HomeAssistantFlowPreview';
import { flowPreview } from '../utils/flowGallery';

export default {
    name: 'FlowCardPreview',
    components: { BmpCanvas, HomeAssistantFlowPreview },
    props: {
        flow: { type: Object, required: true },
    },
    computed: {
        preview() { return flowPreview(this.flow); },
    },
};
</script>

<style scoped>
.flow-preview {
    display: block;
    width: 100%;
    height: auto;
    max-width: 384px;
    margin: 0 auto 8px;
    background: #111820;
    image-rendering: pixelated;
}
</style>
