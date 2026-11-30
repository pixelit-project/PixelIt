<template>
    <v-dialog v-model="dialog" width="500">
        <template v-slot:activator="{ on, attrs }">
            <v-btn icon v-bind="attrs" v-on="on" class="float-left" title="More information" aria-label="More information">
                <v-icon>mdi-information-outline</v-icon>
            </v-btn>
        </template>
        <v-card>
            <v-card-title>
                <div class="text-center">
                    {{ bmp.name }}
                </div>
            </v-card-title>
            <v-divider></v-divider>

            <v-card-text>
                <BmpCanvas class="float-right bitmap-preview" :bmp="bmp" />
                <p></p>
                Icon-ID: {{ bmp.id }}<br />
                Added by: {{ bmp.username }}<br />
                Added on: {{ bmp.dateTime.split('T')[0] }}<br />
                Animated: {{ bmp.animated ? 'Yes' : 'No' }}<br />
                <br />
                <v-textarea filled outlined label="RGB565 data" :value="bmp.rgB565Array" readonly rows="8" hide-details></v-textarea>
                <v-btn small outlined color="primary" class="mt-2" @click="copyData">
                    <v-icon left small>mdi-content-copy</v-icon>Copy RGB565 data
                </v-btn>
            </v-card-text>
            <v-divider></v-divider>
            <v-card-actions>
                <v-spacer></v-spacer>
                <v-btn color="primary" text @click="dialog = false"> close </v-btn>
            </v-card-actions>
        </v-card>
    </v-dialog>
</template>

<script>
import BmpCanvas from './BmpCanvas';
import { copyToClipboard } from '../utils/clipboard';
import { notify } from '../utils/feedback';
export default {
    props: {
        bmp: {
            type: Object,
            required: true,
        },
    },
    components: {
        BmpCanvas,
    },
    methods: {
        async copyData() {
            try {
                await copyToClipboard(this.bmp.rgB565Array);
                notify('RGB565 data copied.', 'success');
            } catch (error) {
                notify('Could not copy the data. Select and copy it manually.', 'error');
            }
        },
    },
    watch: {
        dialog(value) {
            this.$emit('dialog-change', value);
        },
    },
    data: function () {
        return {
            dialog: false,
        };
    },
};
</script>

<style scoped>
.bitmap-preview {
    max-width: min(160px, 50%);
    max-height: 80px;
}
</style>
