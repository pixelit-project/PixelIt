<template>
    <form class="gallery-source" @submit.prevent="load">
        <v-text-field v-model="input" :label="animated ? 'Animation Gallery ID' : 'Bitmap Gallery ID'"
            inputmode="numeric" dense outlined hide-details :disabled="loading" @input="error = ''" />
        <v-btn text small type="submit" :loading="loading" :disabled="!input.trim()">Load</v-btn>
        <p v-if="error" role="alert" class="error--text text-caption mb-0">{{ error }}</p>
    </form>
</template>

<script>
import { galleryId, galleryScreenBlock, getGalleryScreenSource } from '../utils/galleryScreenSource';

export default {
    name: 'GalleryIdInput',
    props: {
        animated: Boolean,
        limits: { type: Object, required: true },
        delay: { type: Number, default: 200 },
    },
    data() {
        return { input: '', error: '', loading: false, controller: null };
    },
    beforeDestroy() {
        this.cancel();
    },
    methods: {
        cancel() {
            if (this.controller) this.controller.abort();
            this.controller = null;
            this.loading = false;
        },
        async load() {
            if (this.loading) return;
            this.error = '';
            let controller;
            try {
                const id = galleryId(this.input);
                controller = new AbortController();
                this.controller = controller;
                this.loading = true;
                const item = await getGalleryScreenSource(id, this.$store.state.bmpsFromAPI, this.$apiServerBaseURL, controller.signal);
                if (this.controller !== controller) return;
                this.$emit('loaded', galleryScreenBlock(item, this.animated, this.limits, this.delay), id);
            } catch (error) {
                if (!controller || this.controller === controller) {
                    this.error = error instanceof TypeError || error instanceof SyntaxError
                        ? 'Could not load this Gallery item. Check the ID and try again.' : error.message;
                }
            } finally {
                if (controller && this.controller === controller) this.cancel();
            }
        },
    },
};
</script>

<style scoped>
.gallery-source {
    display: grid;
    grid-template-columns: minmax(0, 1fr) auto;
    align-items: center;
    gap: 8px;
    margin: 10px 0;
}
.gallery-source p { grid-column: 1 / -1; }
.gallery-source ::v-deep .v-input__slot { box-sizing: border-box; }
</style>
