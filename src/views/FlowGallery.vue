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
                    Contribute a flow
                </v-btn>
            </div>
            <p v-if="!limits" class="text-caption mb-0">Connect a device to check compatibility. Browsing and previews are available.</p>
            <p v-else-if="hiddenCount" class="text-caption mb-0">{{ hiddenCount }} incompatible flows hidden</p>
        </v-sheet>

        <v-alert v-if="error" type="error" text>{{ error }} <v-btn text @click="load(false)">Retry</v-btn></v-alert>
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
                            <v-btn v-if="!isNativeHomeAssistant(flow)" icon color="primary" title="Send to PixelIt" aria-label="Send to PixelIt"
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
        <div v-show="more" ref="moreFlows" class="text-center mt-4">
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
                        <p>Flow #{{ selected.id }} · {{ selected.author }} · {{ String(selected.createdAt).slice(0, 10) }}{{ !isNativeHomeAssistant(selected) ? ' · 32 × 8' : '' }}</p>
                    </template>
                    <template v-if="isNativeHomeAssistant(selected)">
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
                    <v-alert v-if="exportError" type="error" text>{{ exportError }}</v-alert>
                    <div v-else>
                        <label for="flow-export-configuration" class="text-caption">{{ exportLanguage }}</label>
                        <PrismEditor ref="exportEditor" class="editor flow-code-editor mt-1" :value="exportText"
                            :highlight="highlightConfiguration" readonly line-numbers ignore-tab-key
                            @hook:mounted="labelCodeEditor('exportEditor', 'flow-export-configuration')" />
                    </div>
                </v-card-text>
                <v-card-actions class="flow-actions">
                    <v-btn text @click="selected = null">Close</v-btn>
                    <v-spacer />
                    <v-btn v-if="!isNativeHomeAssistant(selected) && (selectionMode === 'details' || format === 'json')" text :disabled="!!exportError" @click="openDesigner">Open a copy in JSON Designer</v-btn>
                    <v-btn text :disabled="!exportText" @click="copy(exportText, exportLanguage)">Copy {{ exportLanguage }}</v-btn>
                    <v-btn v-if="selectionMode === 'details'" color="primary" text @click="selectionMode = 'export'">Export</v-btn>
                    <v-btn v-else color="primary" text :disabled="!exportText" @click="download">Download</v-btn>
                </v-card-actions>
            </v-card>
        </v-dialog>

        <v-dialog v-model="contributing" :persistent="submitting" max-width="800">
            <v-card>
                <v-card-title>Contribute a flow</v-card-title>
                <v-card-text>
                    <v-text-field v-model="form.name" label="Name" counter="64" maxlength="64" />
                    <v-text-field v-model="form.author" label="Author" counter="64" maxlength="64" />
                    <v-textarea v-model="form.description" label="Description" rows="2" maxlength="240" counter="240" />
                    <v-select v-model="form.source" label="Source" :items="sources" />
                    <div v-if="form.source !== 'draft'" class="mb-3">
                        <p id="flow-import-formats" class="text-subtitle-2 mb-1">Supported imports</p>
                        <ul class="text-body-2 mb-2" aria-labelledby="flow-import-formats">
                            <li><strong>PixelIt:</strong> JSON Designer screen or WebSocket <code>setScreen</code> message.</li>
                            <li><strong>Node-RED:</strong> JSON export of a manual PixelIt text alert or a Flow Gallery export.</li>
                            <li><strong>Home Assistant:</strong> A PixelIt screen or alert action, or a complete time-triggered PixelIt automation in YAML or JSON.</li>
                        </ul>
                        <p id="flow-import-note" class="text-caption mb-0">
                            Limit: 64 KB. Node-RED Core settings and Home Assistant display IDs are removed from contributions.
                        </p>
                    </div>
                    <v-file-input v-if="form.source === 'file'" v-model="form.file" accept=".json,.yaml,.yml,application/json,application/yaml,text/yaml"
                        label="JSON or YAML file" aria-describedby="flow-import-formats flow-import-note" />
                    <div v-if="form.source === 'clipboard'" class="mb-3">
                        <label for="flow-paste-configuration" class="text-caption">Flow configuration</label>
                        <PrismEditor ref="pasteEditor" v-model="form.json" class="editor flow-code-editor flow-paste-editor mt-1"
                            :highlight="highlightConfiguration" line-numbers ignore-tab-key
                            placeholder="Paste JSON or Home Assistant YAML" @input="submitError = ''"
                            @hook:mounted="labelCodeEditor('pasteEditor', 'flow-paste-configuration', 'flow-import-formats flow-import-note')" />
                    </div>
                    <div v-if="contributionPreview" class="mb-3">
                        <FlowCardPreview :flow="contributionPreview" />
                    </div>
                    <v-btn v-else-if="canPreviewContribution" small outlined color="primary" class="mb-3"
                        :loading="previewLoading" :disabled="submitting" @click="previewContribution">Preview flow</v-btn>
                    <p v-if="previewUnavailable" class="text-caption">This flow has no single screen to preview.</p>
                    <v-alert v-if="previewError" type="error" text role="alert">{{ previewError }}</v-alert>
                    <p class="text-caption mb-0">New flows appear in the gallery after validation.</p>
                    <v-alert v-if="clipboardError || submitError" type="error" text role="alert" class="mt-3 mb-0">
                        {{ clipboardError || submitError }}
                    </v-alert>
                </v-card-text>
                <v-card-actions>
                    <v-spacer />
                    <v-btn text :disabled="submitting" @click="contributing = false">Cancel</v-btn>
                    <v-btn text color="primary" :loading="submitting" :disabled="!!clipboardError" @click="submit">Submit flow</v-btn>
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
import { copyToClipboard } from '../utils/clipboard';
import { notify } from '../utils/feedback';
import { galleryDeviceLimits } from '../utils/galleryCompatibility';
import { exportFlow, flowCommand, importFlowSource, isNativeHomeAssistant } from '../utils/flowGallery';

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
    components: { ButtonBMPReport, FlowCardPreview, GalleryViewportItem, PrismEditor },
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
            sorts, flowTypes, motions, formats, flows: [], more: false, error: '', loading: false,
            selected: null, selectionMode: 'details', format: 'json',
            contributing: false, submitting: false, submitError: '', form: {},
            remotePreview: null, previewLoading: false, previewError: '', previewUnavailable: false,
            savingRating: false, ratingId: null, openReportId: null, sending: false,
            sources: [
                { text: 'Paste from clipboard', value: 'clipboard' },
                { text: 'Use JSON Designer draft', value: 'draft' },
                { text: 'Upload JSON or YAML file', value: 'file' },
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
                if (isNativeHomeAssistant(flow)) return;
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
            try {
                const format = isNativeHomeAssistant(this.selected) ? 'ha' : this.selectionMode === 'details' ? 'json' : this.format;
                const data = exportFlow(this.selected, format);
                return { text: typeof data === 'string' ? data : JSON.stringify(data, null, 2) };
            } catch (error) {
                return { error: error.message };
            }
        },
        exportLanguage() { return isNativeHomeAssistant(this.selected) ? 'YAML' : 'JSON'; },
        clipboardInput() {
            if (this.form.source !== 'clipboard' || !this.form.json.trim()) return {};
            try {
                if (new TextEncoder().encode(this.form.json).length > 65536) return { error: 'Paste up to 64 KB of JSON or YAML.' };
                const data = importFlowSource(this.form.json);
                if (data.screen) flowCommand(data, { frames: 65535, pixels: 12288 });
                return { data };
            } catch (error) {
                return { error: error instanceof SyntaxError ? 'Check the JSON syntax and try again.' : error.message };
            }
        },
        clipboardError() { return this.clipboardInput.error; },
        contributionPreview() {
            if (!this.contributing) return null;
            if (this.form.source === 'draft') {
                try {
                    return this.draftContribution();
                } catch {
                    return null;
                }
            }
            const { data } = this.clipboardInput;
            return data?.screen ? data : this.remotePreview;
        },
        canPreviewContribution() {
            return Boolean(this.form.source === 'file' ? this.form.file : this.clipboardInput.data);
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
        'form.source': 'clearContributionPreview',
        'form.json': 'clearContributionPreview',
        'form.file': 'clearContributionPreview',
        contributing(open) {
            if (!open) this.clearContributionPreview();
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
        clearTimeout(this.reloadTimer);
        this.moreObserver?.disconnect();
        this.listRequest?.abort();
        this.submitRequest?.abort();
        this.previewRequest?.abort();
        this.voteRequest?.abort();
    },
    methods: {
        isNativeHomeAssistant,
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
            this.error = '';
            if (!append) {
                this.flows = [];
                this.more = false;
                this.offset = 0;
            }
            const query = new URLSearchParams({ search: this.search.trim(), sort: this.sort, motion: this.motion, type: this.flowType, offset: this.offset });
            const headers = this.ratingUuid ? { 'X-PixelIt-Rating-UUID': this.ratingUuid } : {};
            try {
                const result = await this.request('?' + query, { headers, signal: controller.signal });
                if (controller.signal.aborted) return;
                const seen = new Set(this.flows.map(flow => flow.id));
                const list = result.flows.filter(flow => !seen.has(flow.id)).map(flow => Object.freeze(flow));
                this.flows = [...this.flows, ...list];
                this.offset += result.flows.length;
                this.more = result.more;
            } catch (error) {
                if (!controller.signal.aborted) this.error = error.message;
            } finally {
                if (this.listRequest === controller) this.loading = false;
            }
        },
        flowTypeLabel(flow) {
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
        select(flow, mode) {
            this.selectionMode = mode;
            this.format = isNativeHomeAssistant(flow) ? 'ha' : 'json';
            this.selected = flow;
        },
        closeSelection(open) { if (!open) this.selected = null; },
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
            this.form = { name: '', author, description: '', source: 'clipboard', file: null, json: '' };
            this.submitError = '';
            this.contributing = true;
        },
        clearContributionPreview() {
            this.previewRequest?.abort();
            this.remotePreview = null;
            this.previewLoading = false;
            this.previewError = '';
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
            if (this.form.source === 'draft') return this.draftContribution();
            if (this.form.source === 'clipboard') {
                if (!this.clipboardInput.data) throw new Error(this.clipboardError || 'Paste JSON or Home Assistant YAML before submitting.');
                return this.clipboardInput.data;
            }
            const { file } = this.form;
            if (!file || file.size > 65536) throw new Error('Select a JSON or YAML file of up to 64 KB.');
            const data = importFlowSource(await file.text());
            if (data.screen) flowCommand(data, { frames: 65535, pixels: 12288 });
            return data;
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
                    body: JSON.stringify(data),
                });
                if (controller.signal.aborted) return;
                this.remotePreview = result.flow;
                this.previewUnavailable = !result.flow;
            } catch (error) {
                if (!controller.signal.aborted) this.previewError = error instanceof SyntaxError ? 'Check the JSON syntax and try again.' : error.message;
            } finally {
                if (!controller.signal.aborted) this.previewLoading = false;
            }
        },
        async submit() {
            if (this.submitting || this.$demoMode || this.clipboardError) return;
            this.submitError = '';
            const controller = new AbortController();
            this.submitRequest = controller;
            this.submitting = true;
            try {
                const { name, author, description } = this.form;
                if (!name.trim() || !author.trim() || !description.trim()) throw new Error('Enter a name, author and description.');
                if (author.trim().length > 64) throw new Error('Use an author name with up to 64 characters.');
                const data = await this.contributionInput();
                const result = await this.request('', {
                    method: 'POST', signal: controller.signal, headers: { 'Content-Type': 'application/json' },
                    body: JSON.stringify({ name, author, description, ...data }),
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
.flow-code-editor { max-height: 280px; overflow: auto; }
</style>
