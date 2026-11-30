<template>
    <v-container class="app-page flow-page">
        <v-sheet rounded elevation="2" class="pa-4 mb-4" aria-label="Flow Gallery filters">
            <div class="flow-filters">
                <v-text-field v-model="search" label="Search for name or ID" maxlength="64" outlined dense hide-details />
                <v-select v-model="flowType" :items="flowTypes" label="Flow type" outlined dense hide-details />
                <v-select v-model="motion" :items="motions" label="Animation" outlined dense hide-details />
                <v-select :value="'32 × 8'" :items="['32 × 8']" label="Matrix size" outlined dense hide-details disabled />
                <v-select v-model="sort" :items="sorts" label="Sort by" outlined dense hide-details />
            </div>
            <div class="flow-filter-actions">
                <v-checkbox v-model="showIncompatible" :disabled="!limits" label="Also show flows incompatible with this device"
                    class="mt-0" hide-details />
                <v-btn small depressed color="primary" class="flow-contribute" :disabled="$demoMode" @click="openContribution">
                    <v-icon small left>mdi-plus</v-icon>
                    Add screen or flow
                </v-btn>
            </div>
            <p v-if="!limits" class="text-caption mb-0">Connect a device to check compatibility. Browsing and previews are available.</p>
            <p v-else-if="hiddenCount" class="text-caption mb-0">{{ hiddenCount }} incompatible flows hidden</p>
        </v-sheet>

        <ApiLoadError resource="the gallery" v-if="error && !retryAppend" @retry="load(false)" />
        <v-progress-linear v-if="loading" indeterminate aria-label="Loading flows" />
        <p v-if="!loading && !error && !visible.length">No matching flows found.</p>
        <div class="flow-grid">
            <GalleryViewportItem v-for="flow in visible" :key="flow.id"
                :pinned="ratingId === flow.id || openReportId === flow.id || (selected && selected.id === flow.id)">
                <v-card class="ui-panel gallery-card flow-card">
                    <v-card-title class="flow-card-heading">
                        <span class="flow-card-name" :title="flow.name">{{ flow.name }}</span>
                        <v-chip small outlined>{{ flowTypeLabel(flow) }}</v-chip>
                    </v-card-title>
                    <v-card-text class="flow-card-content">
                        <FlowCardPreview :flow="flow" />
                        <p>{{ flow.description }}</p>
                        <details v-if="problems[flow.id]">
                            <summary>Not compatible</summary>{{ problems[flow.id] }}
                        </details>
                        <div class="flow-rating">
                            <div class="gallery-rating-controls" role="group" :aria-label="'Rating for ' + flow.name"
                                :aria-describedby="ratingHint ? 'flow-rating-hint-' + flow.id : null">
                                <v-btn v-if="ratingId !== flow.id" text small class="gallery-rate-button"
                                    :disabled="!ratingUuid || savingRating"
                                    :title="flow.myRating ? 'Edit your vote: ' + flow.myRating + ' stars' : 'Rate flow'"
                                    :aria-label="'Rate ' + flow.name" @click="ratingId = flow.id">
                                    <span class="d-sr-only">{{ Number(flow.average).toFixed(1) }} out of 5 stars. {{ voteLabel(flow) }}</span>
                                    <span class="gallery-rating-stars" aria-hidden="true">
                                        <span v-for="star in 5" :key="star" class="gallery-rating-star">
                                            <v-icon class="gallery-community-icon">mdi-star-outline</v-icon>
                                            <v-icon class="gallery-community-icon" :style="{ clipPath: starClip(flow.average, star) }">mdi-star</v-icon>
                                        </span>
                                    </span>
                                </v-btn>
                                <div v-else class="gallery-rating-editor" role="group" :aria-label="'Choose your rating for ' + flow.name">
                                    <v-btn v-for="star in 5" :key="star" icon small color="primary" :disabled="savingRating || !ratingUuid"
                                        :aria-label="star + (star === 1 ? ' star' : ' stars')" :aria-pressed="flow.myRating === star" @click="rate(flow, star)">
                                        <v-icon small aria-hidden="true">{{ flow.myRating >= star ? 'mdi-star' : 'mdi-star-outline' }}</v-icon>
                                    </v-btn>
                                    <v-btn icon small aria-label="Cancel rating" title="Cancel rating" @click="ratingId = null">
                                        <v-icon small aria-hidden="true">mdi-close</v-icon>
                                    </v-btn>
                                </div>
                            </div>
                            <div v-if="ratingHint" :id="'flow-rating-hint-' + flow.id" class="gallery-rating-hint">{{ ratingHint }}</div>
                            <p class="gallery-summary">{{ voteLabel(flow) }}</p>
                        </div>
                    </v-card-text>
                    <div class="gallery-footer">
                        <v-btn text small class="gallery-copy" @click="copy(String(flow.id), 'Flow ID')"
                            :title="'Copy ID ' + flow.id" :aria-label="'Copy ID ' + flow.id">
                            <span>#{{ flow.id }}</span><v-icon small right>mdi-content-copy</v-icon>
                        </v-btn>
                        <div class="gallery-report">
                            <ButtonBMPReport compact flow :bmp="flow" @dialog-change="openReportId = $event ? flow.id : null" />
                        </div>
                        <div class="gallery-actions">
                            <v-btn icon title="More information" aria-label="More information" @click="select(flow, 'details')">
                                <v-icon>mdi-information-outline</v-icon>
                            </v-btn>
                            <v-btn v-if="!isNativeHomeAssistant(flow) && !isCompleteFlow(flow)" icon color="primary" title="Send to PixelIt" aria-label="Send to PixelIt"
                                :disabled="!limits || !!problems[flow.id] || sending" @click="send(flow)">
                                <v-icon>mdi-arrow-right-circle-outline</v-icon>
                            </v-btn>
                            <v-btn icon title="Export flow" aria-label="Export flow" @click="select(flow, 'export')">
                                <v-icon>mdi-tray-arrow-down</v-icon>
                            </v-btn>
                        </div>
                    </div>
                </v-card>
            </GalleryViewportItem>
        </div>
        <ApiLoadError resource="the gallery" v-if="error && retryAppend" class="mt-4" @retry="load(true)" />
        <div v-show="more && !error" ref="moreFlows" class="text-center mt-4">
            <v-btn text :loading="loading" @click="load(true)">Load more</v-btn>
        </div>

        <v-dialog :value="selected !== null" max-width="800" @input="closeSelection">
            <v-card v-if="selected">
                <v-card-title class="flow-heading">
                    <span>{{ selected.name }}</span>
                    <v-chip small outlined>{{ flowTypeLabel(selected) }}</v-chip>
                </v-card-title>
                <v-card-text>
                    <template v-if="selectionMode === 'details'">
                        <FlowCardPreview :flow="selected" />
                        <p>{{ selected.description }}</p>
                        <p>Flow #{{ selected.id }} · {{ selected.author }} · {{ String(selected.createdAt).slice(0, 10) }}{{ selected.screen && (!isNativeHomeAssistant(selected) || isCompleteFlow(selected)) ? ' · 32 × 8' : '' }}</p>
                    </template>
                    <template v-if="isCompleteFlow(selected)">
                        <p>Review the code before importing. Configure any required devices, integrations and credentials in {{ isNativeHomeAssistant(selected) ? 'Home Assistant' : 'Node-RED' }}.</p>
                    </template>
                    <template v-else-if="isNativeHomeAssistant(selected)">
                        <p v-if="selected.recipe.kind === 'choose'">This older entry is a Choose option. Add it to a full Home Assistant automation before use and replace light.pixelit with your display.</p>
                        <p v-else-if="selected.recipe.kind === 'action'">Paste into a Home Assistant action in YAML mode and replace light.pixelit with your display.</p>
                        <p v-else>Paste into the Home Assistant automation YAML editor and replace light.pixelit with your display.</p>
                    </template>
                    <template v-else-if="selectionMode === 'export'">
                        <v-select v-model="format" :items="formats" label="Export format" />
                        <p v-if="format === 'json'">
                            Use this JSON with <code>POST /api/screen</code> or the MQTT topic <code>&lt;MasterTopic&gt;/setScreen</code>.
                            <span v-if="selected.duration">Use the Node-RED or Home Assistant export to keep the alert duration.</span>
                        </p>
                        <p v-if="format === 'node'">Import in Node-RED, configure the device address, then start the flow manually.</p>
                        <p v-if="format === 'ha'">Paste into a Home Assistant action in YAML mode and select your PixelIt light.</p>
                    </template>
                    <v-progress-linear v-if="isCompleteFlow(selected) && !exportText && !exportError" indeterminate />
                    <v-alert v-if="exportError" type="error" text>{{ exportError }}</v-alert>
                    <div v-else-if="exportText">
                        <label for="flow-export-configuration" class="text-caption">{{ exportLanguage }}</label>
                        <PrismEditor ref="exportEditor" class="editor flow-code-editor mt-1" :value="exportText"
                            :highlight="highlightConfiguration" readonly line-numbers ignore-tab-key
                            @hook:mounted="labelCodeEditor('exportEditor', 'flow-export-configuration')" />
                    </div>
                </v-card-text>
                <v-card-actions class="flow-actions">
                    <v-btn text @click="closeSelection(false)">Close</v-btn>
                    <v-spacer />
                    <v-btn v-if="selected.screen && (isCompleteFlow(selected) || (!isNativeHomeAssistant(selected) && (selectionMode === 'details' || format === 'json')))" text @click="openDesigner">{{ isCompleteFlow(selected) ? 'Open example in JSON Designer' : 'Open a copy in JSON Designer' }}</v-btn>
                    <v-btn text :disabled="!exportText" @click="copy(exportText, exportLanguage)">Copy {{ exportLanguage }}</v-btn>
                    <v-btn v-if="selectionMode === 'details'" color="primary" text @click="selectionMode = 'export'">Export</v-btn>
                    <v-btn v-else color="primary" text :disabled="!exportText" @click="download">Download</v-btn>
                </v-card-actions>
            </v-card>
        </v-dialog>

        <v-dialog v-model="contributing" :persistent="submitting" max-width="760" scrollable>
            <v-card>
                <v-card-title>Add screen or flow</v-card-title>
                <v-card-text class="contribution-body">
                    <fieldset :disabled="submitting" class="contribution-section">
                        <legend class="text-subtitle-1 font-weight-medium">What are you sharing?</legend>
                        <v-radio-group v-model="form.complete" row hide-details class="mt-1">
                            <v-radio label="PixelIt screen" :value="false" />
                            <v-radio label="Complete flow" :value="true" />
                        </v-radio-group>
                        <p id="flow-import-note" class="mb-2 mt-3">
                            {{ completeContribution
                                ? 'Use a Node-RED JSON export or a Home Assistant automation in YAML or JSON.'
                                : 'Use a PixelIt screen, a supported Node-RED text alert, or a supported Home Assistant action.' }}
                        </p>

                        <v-select v-model="form.source" label="Import from" :items="availableSources" outlined dense hide-details class="mb-3" />
                        <v-file-input v-if="form.source === 'file'" v-model="form.file" accept=".json,.yaml,.yml,application/json,application/yaml,text/yaml"
                            label="Choose a configuration file" hint="JSON or YAML up to 64 KB" persistent-hint show-size
                            outlined dense aria-describedby="flow-import-note" />
                        <div v-else-if="form.source === 'clipboard'">
                            <label for="flow-paste-configuration" class="text-caption">Configuration</label>
                            <PrismEditor ref="pasteEditor" v-model="form.json" class="editor flow-code-editor flow-paste-editor mt-1"
                                :highlight="highlightConfiguration" line-numbers ignore-tab-key
                                :placeholder="completeContribution ? 'Paste a Node-RED flow or Home Assistant automation' : 'Paste a PixelIt screen or supported alert'"
                                @hook:mounted="labelCodeEditor('pasteEditor', 'flow-paste-configuration', 'flow-import-note')" />
                        </div>
                        <v-alert v-else-if="!contributionPreview" type="info" text dense class="mb-0">
                            Create a screen in JSON Designer to use it here.
                        </v-alert>
                        <v-alert v-if="clipboardError" type="error" text dense role="alert" class="mt-3 mb-0">{{ clipboardError }}</v-alert>
                    </fieldset>

                    <fieldset :disabled="submitting" class="contribution-section">
                        <legend class="text-subtitle-1 font-weight-medium">Gallery preview</legend>
                        <div v-if="completeContribution || nativePreviewAvailable">
                            <v-file-input v-model="form.exampleImage" label="Add a preview image (optional)" accept="image/png,image/jpeg,image/webp"
                                hint="PNG, JPEG or WebP up to 4 MB. Fits the 32 × 8 matrix." persistent-hint
                                :loading="imageLoading" :error-messages="imageError" show-size outlined dense class="mt-2" />
                            <v-expansion-panels v-if="completeContribution && !form.exampleImage" flat>
                                <v-expansion-panel>
                                    <v-expansion-panel-header class="px-0">Use PixelIt screen JSON for the preview</v-expansion-panel-header>
                                    <v-expansion-panel-content eager>
                                        <v-textarea v-model="form.example" label="Example screen JSON" rows="2" outlined dense hide-details />
                                    </v-expansion-panel-content>
                                </v-expansion-panel>
                            </v-expansion-panels>
                        </div>
                        <FlowCardPreview v-if="contributionPreview" :flow="contributionPreview" class="mt-2" />
                        <p v-else class="mb-0 mt-2" aria-live="polite">
                            {{ previewLoading ? 'Checking the configuration for a preview…'
                                : previewUnavailable ? 'A matrix preview is unavailable for this flow.'
                                : completeContribution ? 'Without an image or example screen, the gallery uses a preview from the flow when available.'
                                    : 'The preview appears here after you add a screen.' }}
                        </p>
                        <v-btn v-if="canPreviewContribution && !completeContribution && previewError" small outlined color="primary" class="mt-3"
                            :loading="previewLoading" :disabled="submitting" @click="previewContribution">Retry preview</v-btn>
                    </fieldset>

                    <fieldset :disabled="submitting" class="contribution-section">
                        <legend class="text-subtitle-1 font-weight-medium">Gallery details</legend>
                        <div class="contribution-details mt-2">
                            <v-text-field v-model="form.name" label="Name" counter="64" maxlength="64" outlined dense />
                            <v-text-field v-model="form.author" label="Author" counter="64" maxlength="64" outlined dense />
                        </div>
                        <v-textarea v-model="form.description" label="Description" rows="2" maxlength="240" counter="240" outlined dense />
                    </fieldset>

                    <fieldset v-if="preparedExport" ref="preparedReview" :disabled="submitting" class="contribution-section" tabindex="-1">
                        <legend class="text-subtitle-1 font-weight-medium">Review before publishing</legend>
                        <label for="prepared-flow-configuration" class="text-caption">Public configuration</label>
                        <PrismEditor ref="preparedEditor" class="editor flow-code-editor mt-1" :value="preparedExport.source"
                            :highlight="highlightConfiguration" readonly line-numbers ignore-tab-key
                            @hook:mounted="labelCodeEditor('preparedEditor', 'prepared-flow-configuration')" />
                        <v-checkbox v-model="confirmedExport" hide-details label="I checked the public configuration for credentials and private data." />
                    </fieldset>
                    <v-alert v-if="previewError || submitError" type="error" text role="alert" class="mt-3 mb-0">
                        {{ previewError || submitError }}
                    </v-alert>
                </v-card-text>
                <v-card-actions class="flow-actions">
                    <v-spacer />
                    <v-btn text :disabled="submitting" @click="contributing = false">Cancel</v-btn>
                    <v-btn v-if="completeContribution && !preparedExport" color="primary" :loading="previewLoading"
                        :disabled="!canPreviewContribution || imageLoading || !!imageError" @click="previewContribution">Review flow</v-btn>
                    <v-btn v-else color="primary" :loading="submitting" :disabled="!canPublishContribution" @click="submit">Publish</v-btn>
                </v-card-actions>
            </v-card>
        </v-dialog>
    </v-container>
</template>

<script>
import { PrismEditor } from 'vue-prism-editor';
import { highlight, languages, util } from 'prismjs/components/prism-core';
import 'prismjs/components/prism-json';
import 'prismjs/components/prism-yaml';
import ButtonBMPReport from '../components/ButtonBMPReport';
import FlowCardPreview from '../components/FlowCardPreview';
import GalleryViewportItem from '../components/GalleryViewportItem';
import ApiLoadError from '../components/ApiLoadError';
import { copyToClipboard } from '../utils/clipboard';
import { notify } from '../utils/feedback';
import { galleryDeviceLimits } from '../utils/galleryCompatibility';
import { exportFlow, flowCommand, imageExampleScreen, importFlowSource, isCompleteFlow, isNativeHomeAssistant } from '../utils/flowGallery';

const preferences = 'pixelit-flow-gallery-filters-v1';
const formats = [
    { text: 'JSON', value: 'json' },
    { text: 'Node-RED', value: 'node' },
    { text: 'Home Assistant', value: 'ha' },
];
const sorts = [
    { text: 'Default', value: '' },
    { text: 'Name (A–Z)', value: 'name-asc' },
    { text: 'Name (Z–A)', value: 'name-desc' },
    { text: 'ID (ascending)', value: 'id-asc' },
    { text: 'ID (descending)', value: 'id-desc' },
    { text: 'Rating (ascending)', value: 'rating-asc' },
    { text: 'Rating (descending)', value: 'rating-desc' },
];
const flowTypes = [
    { text: 'All types', value: '' },
    { text: 'Universal screen', value: 'universal' },
    { text: 'Native Node-RED flow', value: 'node-red' },
    { text: 'Native Home Assistant', value: 'home-assistant' },
];
const motions = [
    { text: 'All flows', value: '' },
    { text: 'Animated', value: 'animated' },
    { text: 'Not animated', value: 'static' },
];

export default {
    name: 'FlowGallery',
    components: { ApiLoadError, ButtonBMPReport, FlowCardPreview, GalleryViewportItem, PrismEditor },
    data() {
        let saved = {};
        try {
            saved = JSON.parse(localStorage.getItem(preferences)) || {};
        } catch (error) {
            // Storage is optional.
        }
        return {
            search: '', sort: sorts.some(item => item.value === saved.sort) ? saved.sort : '',
            flowType: flowTypes.some(item => item.value === saved.flowType) ? saved.flowType : '',
            motion: motions.some(item => item.value === saved.motion) ? saved.motion : '',
            showIncompatible: saved.showIncompatible === true,
            sorts, flowTypes, motions, formats, flows: [], more: false, error: false, retryAppend: false, loading: false,
            selected: null, completeExport: null, completeExportError: '', selectionMode: 'details', format: 'json',
            contributing: false, submitting: false, submitError: '', form: {},
            nativePreviewAvailable: false, exampleImageScreen: null, imageLoading: false, imageError: '',
            remotePreview: null, preparedExport: null, confirmedExport: false, previewLoading: false, previewError: '', previewUnavailable: false,
            savingRating: false, ratingId: null, openReportId: null, sending: false,
            sources: [
                { text: 'Paste configuration', value: 'clipboard' },
                { text: 'JSON Designer draft', value: 'draft' },
                { text: 'Choose a configuration file', value: 'file' },
            ],
        };
    },
    computed: {
        connected() { return this.$store.state.socket.isConnected && !this.$demoMode; },
        limits() { return this.connected ? galleryDeviceLimits(this.$store.state) : null; },
        ratingUuid() { return this.connected ? this.$store.state.deviceUuid : null; },
        ratingHint() {
            if (this.ratingUuid) return '';
            return this.$demoMode ? 'Vote on your PixelIt.' : 'Connect your PixelIt to vote.';
        },
        problems() {
            if (!this.limits) return {};
            const failures = {};
            this.flows.forEach(flow => {
                if (isNativeHomeAssistant(flow) || isCompleteFlow(flow)) return;
                try {
                    flowCommand(flow, this.limits);
                } catch (error) {
                    failures[flow.id] = error.message;
                }
            });
            return failures;
        },
        visible() { return this.showIncompatible ? this.flows : this.flows.filter(flow => !this.problems[flow.id]); },
        hiddenCount() { return this.showIncompatible ? 0 : this.flows.length - this.visible.length; },
        output() {
            if (!this.selected) return {};
            if (isCompleteFlow(this.selected)) {
                return { text: this.completeExport?.source, error: this.completeExportError };
            }
            try {
                const format = isNativeHomeAssistant(this.selected) ? 'ha' : this.selectionMode === 'details' ? 'json' : this.format;
                const data = exportFlow(this.selected, format);
                return { text: typeof data === 'string' ? data : JSON.stringify(data, null, 2) };
            } catch (error) {
                return { error: error.message };
            }
        },
        exportLanguage() { return isNativeHomeAssistant(this.selected) ? 'YAML' : 'JSON'; },
        completeContribution() { return this.form.complete === true; },
        availableSources() {
            return this.completeContribution
                ? this.sources.filter(source => source.value !== 'draft')
                : this.sources;
        },
        clipboardInput() {
            if (this.form.source !== 'clipboard' || !this.form.json.trim()) return {};
            try {
                if (new TextEncoder().encode(this.form.json).length > 65536) return { error: 'Paste up to 64 KB of JSON or YAML.' };
                const data = importFlowSource(this.form.json);
                if (data.screen && this.completeContribution) throw new Error('Switch to PixelIt screen to share this configuration.');
                if (data.screen) flowCommand(data, { frames: 65535, pixels: 12288 });
                return { data };
            } catch (error) {
                return { error: error instanceof SyntaxError ? 'Check the JSON syntax and try again.' : error.message };
            }
        },
        clipboardError() { return this.clipboardInput.error; },
        contributionPreview() {
            if (!this.contributing) return null;
            if (this.form.exampleImage && this.exampleImageScreen) return { screen: this.exampleImageScreen };
            if (this.form.source === 'draft') {
                try {
                    return this.draftContribution();
                } catch {
                    return null;
                }
            }
            const { data } = this.clipboardInput;
            return data?.screen && !this.completeContribution ? data : this.remotePreview;
        },
        canPreviewContribution() {
            return Boolean(this.form.source === 'file' ? this.form.file : this.clipboardInput.data);
        },
        canPublishContribution() {
            const { name, description, author, source } = this.form;
            if (![name, description, author].every(value => value?.trim())) return false;
            if (this.imageLoading || this.imageError) return false;
            if (this.completeContribution) return this.confirmedExport;
            if (source !== 'draft') return this.canPreviewContribution;
            try {
                return Boolean(this.draftContribution().screen);
            } catch {
                return false;
            }
        },
        exportError() { return this.output.error; },
        exportText() { return this.output.text || ''; },
    },
    watch: {
        search() { this.reloadSoon(); },
        motion() { this.savePreferences(); this.reloadSoon(); },
        flowType() { this.savePreferences(); this.reloadSoon(); },
        sort() { this.savePreferences(); this.reloadSoon(); },
        showIncompatible() { this.savePreferences(); },
        ratingUuid() { this.ratingId = null; this.reloadSoon(); },
        'form.source': 'resetContributionSource',
        'form.json': 'resetContributionSource',
        'form.complete'(complete) {
            if (complete && this.form.source === 'draft') this.form.source = 'clipboard';
            this.resetContributionSource();
        },
        'form.example': 'clearContributionPreview',
        'form.exampleImage': 'prepareExampleImage',
        'form.file': 'resetContributionSource',
        contributing(open) {
            if (!open) this.resetContributionSource();
        },
    },
    created() { this.load(false); },
    mounted() {
        if (typeof IntersectionObserver === 'undefined') return;
        this.moreObserver = new IntersectionObserver(entries => {
            if (entries.some(entry => entry.isIntersecting) && this.more && !this.loading && !this.error) {
                this.load(true);
            }
        });
        this.moreObserver.observe(this.$refs.moreFlows);
    },
    beforeDestroy() {
        clearTimeout(this.contributionPreviewTimer);
        clearTimeout(this.reloadTimer);
        this.moreObserver?.disconnect();
        this.listRequest?.abort();
        this.submitRequest?.abort();
        this.previewRequest?.abort();
        this.exportRequest?.abort();
        this.voteRequest?.abort();
    },
    methods: {
        isNativeHomeAssistant,
        isCompleteFlow,
        labelCodeEditor(ref, id, description) {
            const input = this.$refs[ref].$el.querySelector('textarea');
            input.id = id;
            if (description) input.setAttribute('aria-describedby', description);
        },
        highlightConfiguration(code) {
            if (code.length > 65536) return util.encode(code);
            const language = ['[', '{'].includes(code.trim()[0]) ? 'json' : 'yaml';
            return highlight(code, languages[language], language);
        },
        reloadSoon() {
            clearTimeout(this.reloadTimer);
            this.listRequest?.abort();
            this.reloadTimer = setTimeout(() => this.load(false), 250);
        },
        savePreferences() {
            try {
                const { motion, sort, showIncompatible, flowType } = this;
                localStorage.setItem(preferences, JSON.stringify({ motion, sort, showIncompatible, flowType }));
            } catch (error) {
                // Storage is optional.
            }
        },
        async request(path, options) {
            const response = await fetch(this.$apiServerBaseURL.replace(/\/$/, '') + '/flows' + path, options);
            if (!response.ok) {
                const body = await response.json().catch(() => ({}));
                throw new Error(body.error || 'The Flow Gallery request failed. Try again.');
            }
            return response.status === 204 ? null : response.json();
        },
        async load(append) {
            this.listRequest?.abort();
            const controller = new AbortController();
            this.listRequest = controller;
            this.loading = true;
            this.error = false;
            if (!append) {
                this.flows = [];
                this.more = false;
                this.offset = 0;
            }
            const query = new URLSearchParams({ search: this.search.trim(), sort: this.sort, motion: this.motion, type: this.flowType, offset: this.offset, complete: 1 });
            const headers = this.ratingUuid ? { 'X-PixelIt-Rating-UUID': this.ratingUuid } : {};
            try {
                const result = await this.request('?' + query, { headers, signal: controller.signal });
                if (controller.signal.aborted) return;
                const seen = new Set(this.flows.map(flow => flow.id));
                const list = result.flows.filter(flow => !seen.has(flow.id)).map(flow => Object.freeze(flow));
                this.flows = [...this.flows, ...list];
                this.offset += result.flows.length;
                this.more = result.more;
            } catch {
                if (!controller.signal.aborted) {
                    this.retryAppend = append;
                    this.error = true;
                }
            } finally {
                if (this.listRequest === controller) this.loading = false;
            }
        },
        flowTypeLabel(flow) {
            if (isCompleteFlow(flow)) return isNativeHomeAssistant(flow) ? 'Home Assistant automation' : 'Complete Node-RED flow';
            if (isNativeHomeAssistant(flow)) return 'Native Home Assistant';
            return flow.recipe ? 'Native Node-RED' : 'Universal screen';
        },
        voteLabel(flow) {
            const count = Number(flow.votes);
            return count + (count === 1 ? ' vote' : ' votes');
        },
        starClip(average, star) {
            const fill = Math.min(1, Math.max(0, average - star + 1));
            return `inset(0 ${100 - fill * 100}% 0 0)`;
        },
        async rate(flow, stars) {
            if (!this.ratingUuid || this.savingRating) return;
            if (flow.myRating === stars) {
                this.ratingId = null;
                return;
            }
            const controller = new AbortController();
            const uuid = this.ratingUuid;
            this.voteRequest = controller;
            this.savingRating = true;
            try {
                const rating = await this.request('/' + flow.id + '/rating', {
                    method: 'POST', signal: controller.signal,
                    headers: { 'Content-Type': 'application/json', 'X-PixelIt-Rating-UUID': uuid },
                    body: JSON.stringify({ stars }),
                });
                if (!controller.signal.aborted && uuid === this.ratingUuid) {
                    this.ratingId = null;
                    if (this.sort.startsWith('rating-')) await this.load(false);
                    else this.flows = this.flows.map(item => item.id === flow.id ? Object.freeze({ ...item, ...rating }) : item);
                }
            } catch (error) {
                if (!controller.signal.aborted) notify(error.message, 'error');
            } finally {
                this.savingRating = false;
            }
        },
        async copy(value, label) {
            try {
                await copyToClipboard(value);
                notify(label + ' copied.', 'success');
            } catch (error) {
                notify(error.message, 'error');
            }
        },
        async select(flow, mode) {
            this.exportRequest?.abort();
            this.completeExport = null;
            this.completeExportError = '';
            this.selectionMode = mode;
            this.format = isNativeHomeAssistant(flow) ? 'ha' : isCompleteFlow(flow) ? 'node' : 'json';
            this.selected = flow;
            if (!isCompleteFlow(flow)) return;
            const controller = new AbortController();
            this.exportRequest = controller;
            try {
                const result = await this.request('/' + flow.id + '/export', { signal: controller.signal });
                if (!controller.signal.aborted) this.completeExport = result;
            } catch (error) {
                if (!controller.signal.aborted) this.completeExportError = error.message;
            }
        },
        closeSelection(open) {
            if (open) return;
            this.exportRequest?.abort();
            this.selected = null;
        },
        openDesigner() {
            try {
                const flow = this.selected;
                const payload = flow.duration ? flowCommand(flow, { frames: 65535, pixels: 12288 }) : flow.screen;
                this.$router.push({ name: 'JsonDesigner', params: { flowImport: JSON.stringify(payload, null, 2) } });
            } catch (error) {
                notify(error.message, 'error');
            }
        },
        download() {
            const native = isNativeHomeAssistant(this.selected);
            const type = native ? 'application/yaml' : 'application/json';
            const url = URL.createObjectURL(new Blob([this.exportText], { type }));
            const anchor = document.createElement('a');
            anchor.href = url;
            anchor.download = 'pixelit-flow-' + this.selected.id + '-' + this.format + (native ? '.yaml' : '.json');
            anchor.click();
            setTimeout(() => URL.revokeObjectURL(url), 1000);
        },
        send(flow) {
            if (!this.limits || this.sending) return;
            if (this.$socket?.readyState !== 1) {
                notify('Reconnect to PixelIt and try again.', 'error');
                return;
            }
            this.sending = true;
            try {
                this.$socket.sendObj(flowCommand(flow, this.limits));
                notify('Flow sent to PixelIt.', 'success');
            } catch (error) {
                notify(error.message, 'error');
            } finally {
                this.$nextTick(() => { this.sending = false; });
            }
        },
        openContribution() {
            const savedUsername = this.$cookies.get('userNameForUpload');
            const author = typeof savedUsername === 'string' ? savedUsername.trim() : '';
            this.form = { name: '', author, description: '', source: 'clipboard', file: null, json: '', complete: false, example: '', exampleImage: null };
            this.nativePreviewAvailable = false;
            this.submitError = '';
            this.contributing = true;
        },
        resetContributionSource() {
            if (this.nativePreviewAvailable || !this.completeContribution) this.form.exampleImage = null;
            this.nativePreviewAvailable = false;
            this.clearContributionPreview();
            if (!this.contributing || this.completeContribution || this.submitting) return;
            if (this.form.source === 'file' && this.form.file) {
                this.contributionPreviewTimer = setTimeout(() => this.previewContribution(), 350);
            } else if (this.form.source === 'clipboard' && this.clipboardInput.data && !this.clipboardInput.data.screen) {
                this.contributionPreviewTimer = setTimeout(() => this.previewContribution(), 350);
            }
        },
        async prepareExampleImage(file) {
            if (this.completeContribution) this.clearContributionPreview();
            this.submitError = '';
            this.exampleImageScreen = null;
            this.imageError = '';
            this.imageLoading = !!file;
            if (!file) return;
            try {
                const screen = await imageExampleScreen(file);
                if (file === this.form.exampleImage) this.exampleImageScreen = screen;
            } catch (error) {
                if (file === this.form.exampleImage) this.imageError = error.message;
            } finally {
                if (file === this.form.exampleImage) this.imageLoading = false;
            }
        },
        clearContributionPreview() {
            clearTimeout(this.contributionPreviewTimer);
            this.previewRequest?.abort();
            this.remotePreview = null;
            this.preparedExport = null;
            this.confirmedExport = false;
            this.previewLoading = false;
            this.previewError = '';
            this.submitError = '';
            this.previewUnavailable = false;
        },
        draftContribution() {
            const { screen, envelope, duration, format } = this.$store.state.screenDesigner;
            const payload = format === 'websocket' ? { ...envelope, setScreen: screen, forcedDuration: duration } : screen;
            const data = importFlowSource(JSON.stringify(payload));
            flowCommand(data, { frames: 65535, pixels: 12288 });
            return data;
        },
        async contributionInput() {
            let data;
            if (this.form.source === 'draft') {
                data = this.draftContribution();
            } else if (this.form.source === 'clipboard') {
                if (!this.clipboardInput.data) throw new Error(this.clipboardError || 'Paste JSON or Home Assistant YAML before submitting.');
                data = this.clipboardInput.data;
            } else {
                const { file } = this.form;
                if (!file || file.size > 65536) throw new Error('Select a JSON or YAML file of up to 64 KB.');
                data = importFlowSource(await file.text());
                if (data.screen) flowCommand(data, { frames: 65535, pixels: 12288 });
            }
            if (!this.completeContribution) {
                return this.nativePreviewAvailable && this.exampleImageScreen ? { ...data, exampleScreen: this.exampleImageScreen } : data;
            }
            if (data.screen) throw new Error('Choose a Node-RED flow or a complete Home Assistant automation.');
            if (this.form.exampleImage) {
                if (!this.exampleImageScreen) throw new Error(this.imageError || 'Wait for the preview image to finish loading.');
                return { ...data, complete: true, exampleScreen: this.exampleImageScreen };
            }
            const example = this.form.example.trim();
            if (!example) return { ...data, complete: true };
            const parsed = importFlowSource(example);
            if (!parsed.screen) throw new Error('Use PixelIt screen JSON for the example.');
            flowCommand(parsed, { frames: 65535, pixels: 12288 });
            return { ...data, complete: true, exampleScreen: parsed.screen };
        },
        async previewContribution() {
            if (this.previewLoading || this.submitting) return;
            this.clearContributionPreview();
            const controller = new AbortController();
            this.previewRequest = controller;
            this.previewLoading = true;
            try {
                const data = await this.contributionInput();
                if (controller.signal.aborted) return;
                const result = data.screen ? { flow: data } : await this.request('/preview', {
                    method: 'POST', signal: controller.signal, headers: { 'Content-Type': 'application/json' },
                    body: JSON.stringify({ ...data, includePreviewOptions: true }),
                });
                if (controller.signal.aborted) return;
                this.nativePreviewAvailable = result.native === true;
                this.remotePreview = result.flow;
                this.preparedExport = result.prepared ?? null;
                this.previewUnavailable = !result.flow;
                if (this.preparedExport) this.$nextTick(() => this.$refs.preparedReview?.focus());
            } catch (error) {
                if (!controller.signal.aborted) this.previewError = error instanceof SyntaxError ? 'Check the JSON syntax and try again.' : error.message;
            } finally {
                if (!controller.signal.aborted) this.previewLoading = false;
            }
        },
        async submit() {
            if (this.submitting || this.$demoMode || !this.canPublishContribution) return;
            this.submitError = '';
            const controller = new AbortController();
            this.submitRequest = controller;
            this.submitting = true;
            try {
                const { name, author, description } = this.form;
                if (!name.trim() || !author.trim() || !description.trim()) throw new Error('Enter a name, author and description.');
                if (author.trim().length > 64) throw new Error('Use an author name with up to 64 characters.');
                const data = await this.contributionInput();
                const confirmation = this.confirmedExport ? this.preparedExport?.confirmation : undefined;
                if (data.complete && !confirmation) throw new Error('Preview and review the prepared flow before publishing.');
                const result = await this.request('', {
                    method: 'POST', signal: controller.signal, headers: { 'Content-Type': 'application/json' },
                    body: JSON.stringify({ name, author, description, ...data, confirmation }),
                });
                if (!controller.signal.aborted) {
                    this.contributing = false;
                    if (result.status === 'published') {
                        notify('Flow published in the Flow Gallery.', 'success');
                        await this.load(false);
                    } else {
                        notify('Flow submitted for review.', 'success');
                    }
                }
            } catch (error) {
                if (!controller.signal.aborted) {
                    this.submitError = error instanceof SyntaxError ? 'Check the JSON syntax and try again.' : error.message;
                }
            } finally {
                this.submitting = false;
            }
        },
    },
};
</script>

<style scoped src="../styles/gallery-card-controls.css"></style>

<style scoped>
.flow-heading, .flow-actions { display: flex; align-items: center; flex-wrap: wrap; gap: 6px; }
.flow-heading { justify-content: space-between; }
.flow-filters, .flow-grid { display: grid; gap: 12px; }
.flow-filters { grid-template-columns: repeat(auto-fit, minmax(145px, 1fr)); }
.flow-filter-actions {
    display: flex;
    flex-wrap: wrap;
    gap: 4px 12px;
    align-items: center;
    margin-top: 10px;
}
.flow-filter-actions > .v-input { flex: 0 1 auto; }
.flow-contribute { margin-inline-start: auto; }
.flow-page { container: flow-page / inline-size; }
.flow-grid {
    grid-template-columns: repeat(auto-fill, minmax(min(100%, 280px), 1fr));
    grid-auto-rows: 1fr;
}
@container flow-page (min-width: 1156px) {
    .flow-grid { grid-template-columns: repeat(4, minmax(0, 1fr)); }
}
.app-page .flow-grid .flow-card {
    display: flex;
    flex-direction: column;
    min-width: 0;
    margin-top: 0;
    padding: 18px;
    container: gallery-card / inline-size;
}
.flow-card > .flow-card-heading {
    display: grid;
    justify-items: start;
    gap: 4px;
    margin-bottom: 12px;
}
.flow-card-name {
    display: block;
    width: 100%;
    overflow: hidden;
    text-overflow: ellipsis;
    white-space: nowrap;
}
.flow-card-content {
    display: flex;
    flex: 1 1 auto;
    flex-direction: column;
    align-items: stretch;
}
.flow-rating { margin-top: auto; }
.flow-card > .gallery-footer { margin-top: 4px; }
@media (max-width: 599px) {
    .flow-grid { grid-auto-rows: auto; }
}
.contribution-body { padding-top: 8px !important; }
.contribution-section {
    min-width: 0;
    margin: 0 0 16px;
    padding: 0 0 12px;
    border: 0;
    border-bottom: 1px solid rgba(128, 128, 128, 0.25);
}
.contribution-details { display: grid; grid-template-columns: repeat(auto-fit, minmax(min(100%, 210px), 1fr)); gap: 0 12px; }
.flow-code-editor { max-height: 280px; overflow: auto; }
</style>
