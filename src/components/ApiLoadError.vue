<template>
    <v-alert type="error" text role="alert">
        <div class="d-flex flex-wrap align-center justify-space-between">
            <span>Could not load {{ resource }}. Try again in a moment.</span>
            <v-btn text @click="$emit('retry')">Retry</v-btn>
        </div>
    </v-alert>
</template>

<script>
export default {
    name: 'ApiLoadError',
    props: { resource: { type: String, required: true } },
};
</script>
