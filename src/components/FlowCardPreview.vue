<template>
    <BmpCanvas v-if="preview" :bmp="preview" class="flow-preview" />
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
