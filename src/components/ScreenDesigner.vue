<template>
    <div class="screen-builder">
        <v-alert v-if="draft.storageError" dense text type="warning">Browser storage is unavailable. Copy your JSON to keep this draft.</v-alert>
        <v-row>
            <v-col cols="12" md="7" :inert="editingJson ? '' : null">
                <v-card class="ui-panel" elevation="2">
                    <v-card-title><h2>Screen blocks</h2></v-card-title>
                    <v-card-text class="block-workspace" :class="{ 'block-drop-active': draggedBlock }"
                        @dragover.prevent @drop.prevent="dropBlock">
                        <div class="block-palette" aria-label="Available blocks">
                            <v-btn v-for="block in availableBlocks" :key="block.key" type="button"
                                outlined small class="palette-block" :class="'block-' + block.key" :disabled="blockAdded(block.key)"
                                :draggable="!blockAdded(block.key)" @click="addBlock(block.key)"
                                @dragstart="startBlockDrag($event, block.key)" @dragend="draggedBlock = null">
                                <v-icon small left>{{ block.icon }}</v-icon>{{ block.label }}
                            </v-btn>
                        </div>
                        <div class="block-stack">
                            <p v-if="!blockTypes.some(block => blockAdded(block.key))" class="block-placeholder mb-0">Add a block to start your screen.</p>
                            <section v-if="blockAdded('clock')" class="screen-block block-clock">
                                <div class="block-heading">
                                    <h3><v-icon small left>mdi-clock-outline</v-icon>Clock</h3>
                                    <v-btn icon small aria-label="Remove clock block" @click="removeBlock('clock')"><v-icon small>mdi-close</v-icon></v-btn>
                                </div>
                                <div class="text-options">
                                    <v-switch v-for="option in clockOptions" :key="option.key" :label="option.label"
                                        :input-value="clockValue(option.key)" dense hide-details @change="setField('clock', option.key, $event)" />
                                </div>
                                <div class="field-row">
                                    <v-select :value="clockFont" :items="clockFonts" label="Clock font" dense outlined hide-details @change="setClockFont" />
                                    <v-text-field v-if="clockValue('switchAktiv')" :value="clockValue('switchSec')"
                                        type="number" min="1" max="65535" label="Date interval (s)" dense outlined hide-details
                                        @change="setNumber('clock', 'switchSec', $event, 1, 65535)" />
                                    <label class="inline-color">Clock color
                                        <input type="color" :value="blockColor(clock, clockValue('clockColor') || '#FFFFFF')"
                                            @input="setClockColor($event.target.value)" />
                                    </label>
                                </div>
                            </section>
                            <section v-if="blockAdded('bars')" class="screen-block block-bars">
                                <div class="block-heading">
                                    <h3><v-icon small left>mdi-vector-line</v-icon>Lines</h3>
                                    <v-btn text small :disabled="lines.length >= 32" @click="addLine">Add line</v-btn>
                                </div>
                                <div v-for="(line, index) in lines" :key="index">
                                    <div class="layer-row">
                                        <input class="layer-color" type="color" :aria-label="'Line ' + (index + 1) + ' color'"
                                            :value="blockColor(line)" @input="editLine(index, 'hexColor', $event.target.value)" />
                                        <v-text-field v-for="axis in lineAxes" :key="axis.key" :aria-label="'Line ' + (index + 1) + ' ' + axis.label"
                                            :label="axis.label" :value="coordinate(line, axis.key)" type="number" dense outlined hide-details
                                            :min="0" :max="axis.max" @change="editLine(index, axis.key, $event, axis.max)" />
                                        <v-btn icon small :aria-label="'Remove line ' + (index + 1)" @click="removeLine(index)"><v-icon small>mdi-close</v-icon></v-btn>
                                    </div>
                                    <details class="block-details">
                                        <summary>Line {{ index + 1 }} color effects</summary>
                                        <div class="field-row effect-fields">
                                            <v-select :value="colorEffect(line)" :items="textEffects" label="Color effect"
                                                dense outlined hide-details @change="setLineEffect(index, $event)" />
                                            <v-select v-if="colorEffect(line) !== 'solid'" :value="line.gradientDirection || ''"
                                                :items="lineDirections" label="Direction" dense outlined hide-details
                                                @change="setLineField(index, 'gradientDirection', $event)" />
                                            <label v-if="colorEffect(line) === 'gradient'" class="inline-color">End color
                                                <input type="color" :value="line.gradientEnd"
                                                    @input="setLineField(index, 'gradientEnd', $event.target.value)" />
                                            </label>
                                            <v-text-field v-if="colorEffect(line) !== 'solid'" :value="line.gradientCycleMs"
                                                label="Color cycle (ms)" placeholder="Static" type="number" min="250" max="60000"
                                                dense outlined hide-details @change="setLineCycle(index, $event)" />
                                        </div>
                                        <div v-if="linePixelOptions[index].length" class="character-colors">
                                            <v-select :value="selectedLinePixel(index)" :items="linePixelOptions[index]" label="LED"
                                                dense outlined hide-details @change="$set(linePixelIndices, index, $event)" />
                                            <label class="inline-color">LED color
                                                <input type="color" :value="linePixelColor(index) || blockColor(line)"
                                                    @input="setLinePixelColor(index, $event.target.value)" />
                                            </label>
                                            <v-btn text small :disabled="!linePixelColor(index)"
                                                @click="setLinePixelColor(index, null)">Reset LED</v-btn>
                                        </div>
                                    </details>
                                </div>
                            </section>
                            <section v-if="hasBitmap" class="screen-block block-bitmap">
                                <div class="block-heading">
                                    <h3><v-icon small left>mdi-image-outline</v-icon>Bitmap</h3>
                                    <v-btn icon small aria-label="Remove bitmap block" @click="removeBlock('bitmap')"><v-icon small>mdi-close</v-icon></v-btn>
                                </div>
                                <div class="icon-choices">
                                    <v-btn v-for="icon in icons" :key="icon.name" text small @click="chooseIcon(icon)">
                                        <v-icon small left>{{ icon.symbol }}</v-icon>{{ icon.name }}
                                    </v-btn>
                                    <v-btn text small :to="{ name: 'Creator' }">Draw your own</v-btn>
                                </div>
                                <GalleryIdInput ref="bitmapGallery" :limits="limits" @loaded="useGalleryBitmap" />
                                <v-alert v-if="!bitmapValid" dense text type="warning">Choose an icon or replace the bitmap in Creator.</v-alert>
                                <v-btn text small :disabled="!bitmapValid" @click="duplicateBitmap"><v-icon left small>mdi-content-duplicate</v-icon>Add another bitmap</v-btn>
                            </section>
                            <section v-if="blockAdded('bitmaps')" class="screen-block block-bitmap">
                                <div class="block-heading">
                                    <h3><v-icon small left>mdi-image-multiple-outline</v-icon>Additional bitmaps</h3>
                                </div>
                                <div v-for="(image, index) in bitmaps" :key="index" class="layer-row">
                                    <v-select :items="icons.map(icon => icon.name)" :label="bitmapLayerLabel(index)"
                                        dense outlined hide-details @change="editBitmap(index, 'icon', $event)" />
                                    <v-text-field v-for="axis in lineAxes.slice(0, 2)" :key="axis.key" :label="axis.label"
                                        :value="coordinate(image, axis.key)" type="number" dense outlined hide-details
                                        :max="axis.max" @change="editBitmap(index, axis.key, $event)" />
                                    <v-btn icon small :aria-label="'Remove ' + bitmapLayerLabel(index).toLowerCase()" @click="removeBitmap(index)"><v-icon small>mdi-close</v-icon></v-btn>
                                </div>
                            </section>
                            <section v-if="blockAdded('bitmapAnimation')" class="screen-block block-bitmapAnimation">
                                <div class="block-heading">
                                    <h3><v-icon small left>mdi-filmstrip</v-icon>Bitmap animation</h3>
                                    <v-btn icon small aria-label="Remove animation block" @click="removeBlock('bitmapAnimation')"><v-icon small>mdi-close</v-icon></v-btn>
                                </div>
                                <GalleryIdInput ref="animationGallery" animated :limits="limits" :delay="animation.animationDelay"
                                    @loaded="useGalleryAnimation" />
                                <div class="animation-source">
                                    <span>{{ animationFrames }} frames</span>
                                    <v-btn text small :to="{ name: 'Creator' }">Open Pixel Creator</v-btn>
                                </div>
                                <div class="field-row">
                                    <v-text-field :value="animation.animationDelay" type="number" min="1" max="65535" label="Frame delay (ms)"
                                        dense outlined hide-details @change="setNumber('bitmapAnimation', 'animationDelay', $event, 1, 65535)" />
                                    <v-text-field :value="animation.limitLoops || 0" type="number" min="0" label="Loops (0 = repeat)"
                                        dense outlined hide-details @change="setNumber('bitmapAnimation', 'limitLoops', $event, 0, 2147483647)" />
                                    <v-switch :input-value="!!animation.rubberbanding" label="Back and forth" dense hide-details
                                        @change="setField('bitmapAnimation', 'rubberbanding', $event)" />
                                </div>
                            </section>
                            <section v-if="hasText" class="screen-block block-text">
                                <div class="block-heading">
                                    <h3><v-icon small left>mdi-format-text</v-icon>Text</h3>
                                    <v-btn icon small aria-label="Remove text block" @click="removeBlock('text')"><v-icon small>mdi-close</v-icon></v-btn>
                                </div>
                                <v-text-field :value="text.textString" label="Display text" dense outlined
                                    @input="setField('text', 'textString', $event)" />
                                <div class="color-swatches" role="group" aria-label="Text color">
                                    <button v-for="color in colors" :key="color.name" type="button" class="color-swatch"
                                        :style="{ background: color.value }" :aria-label="color.name"
                                        :aria-pressed="textColor.toLowerCase() === color.value.toLowerCase()"
                                        @click="setField('text', 'hexColor', color.value)"></button>
                                    <v-menu offset-y :close-on-content-click="false">
                                        <template v-slot:activator="{ on, attrs }">
                                            <button type="button" class="color-swatch custom-color" aria-label="Custom text color"
                                                title="Custom text color" v-bind="attrs" v-on="on"
                                                :style="customTextColor ? { backgroundColor: pickerColor } : null"
                                                :class="{ 'custom-color-selected': customTextColor }">
                                                <v-icon small>mdi-eyedropper</v-icon>
                                            </button>
                                        </template>
                                        <v-color-picker :value="pickerColor" mode="hexa" hide-mode-switch flat :width="260"
                                            @input="setCustomTextColor" />
                                    </v-menu>
                                </div>
                                <div class="text-options">
                                    <v-switch :input-value="!!text.bigFont" label="Large text" dense hide-details
                                        @change="setField('text', 'bigFont', $event)" />
                                    <v-switch :input-value="!!text.centerText" label="Center text" dense hide-details
                                        @change="setField('text', 'centerText', $event)" />
                                </div>
                                <div class="field-row scroll-fields">
                                    <v-select :value="text.scrollText === undefined ? false : text.scrollText" :items="scrollModes"
                                        label="Scroll" dense outlined hide-details @change="setField('text', 'scrollText', $event)" />
                                    <v-text-field v-if="text.scrollText" :value="text.scrollTextDelay" label="Scroll delay (ms)"
                                        placeholder="Device default" type="number" min="1" max="65535" dense outlined hide-details
                                        @change="setNumber('text', 'scrollTextDelay', $event, 1, 65535, true)" />
                                </div>
                                <details class="block-details">
                                    <summary>Text color effect</summary>
                                    <div class="field-row effect-fields">
                                        <v-select :value="textEffect" :items="textEffects" label="Color effect" dense outlined hide-details @change="setTextEffect" />
                                        <v-select v-if="textEffect !== 'solid'" :value="colorDirection" :items="directions"
                                            label="Direction" dense outlined hide-details @change="setField('text', 'gradientDirection', $event)" />
                                        <label v-if="textEffect === 'gradient'" class="inline-color">End color
                                            <input type="color" :value="validHex(text.gradientEnd) ? text.gradientEnd : '#FF0088'"
                                                @input="setField('text', 'gradientEnd', $event.target.value)" />
                                        </label>
                                        <v-text-field v-if="textEffect !== 'solid'" :value="text.gradientCycleMs" label="Color cycle (ms)"
                                            placeholder="Static" type="number" min="250" max="60000" dense outlined hide-details
                                            @change="setNumber('text', 'gradientCycleMs', $event, 250, 60000, true)" />
                                    </div>
                                </details>
                                <details v-if="characterOptions.length" class="block-details">
                                    <summary>Individual letter colors</summary>
                                    <div class="character-colors">
                                        <v-select v-model="characterIndex" :items="characterOptions" label="Letter"
                                            dense outlined hide-details />
                                        <label class="inline-color">Letter color
                                            <input type="color" :value="characterColor" @input="setCharacterColor($event.target.value)" />
                                        </label>
                                        <v-btn text small :disabled="!hasCharacterColor" @click="setCharacterColor(null)">Reset letter</v-btn>
                                    </div>
                                </details>
                            </section>
                            <section v-if="blockAdded('switchAnimation')" class="screen-block block-switchAnimation">
                                <div class="block-heading">
                                    <h3><v-icon small left>mdi-transition</v-icon>Transition</h3>
                                    <v-btn icon small aria-label="Remove transition block" @click="removeBlock('switchAnimation')"><v-icon small>mdi-close</v-icon></v-btn>
                                </div>
                                <v-select :value="transition" :items="transitionItems" label="Entrance effect" dense outlined hide-details @change="setTransition" />
                                <div v-if="transition === 'bitmapWipe'" class="icon-choices mt-2">
                                    <v-btn v-for="icon in icons" :key="icon.name" text small @click="setWipe(buildIcon(icon))">{{ icon.name }}</v-btn>
                                    <v-btn text small :disabled="!bitmapValid || bitmap.size.height !== 8" @click="setWipe(bitmap)">Use screen bitmap</v-btn>
                                </div>
                                <label v-if="transition === 'zigzagWipe'" class="inline-color mt-2">Wipe color
                                    <input type="color" :value="blockColor(screen.switchAnimation || {}, '#FFFFFF')"
                                        @input="setField('switchAnimation', 'hexColor', $event.target.value)" />
                                </label>
                            </section>
                            <section v-if="blockAdded('hold')" class="screen-block block-hold">
                                <div class="block-heading">
                                    <h3><v-icon small left>mdi-timer-outline</v-icon>WebSocket hold</h3>
                                    <v-btn icon small aria-label="Remove hold block" @click="draft.duration = 0"><v-icon small>mdi-close</v-icon></v-btn>
                                </div>
                                <v-select :value="draft.duration" :items="durationOptions"
                                    label="Duration" dense outlined hide-details @change="draft.duration = $event" />
                                <p class="text-caption text--secondary mt-2 mb-0">Applies to Show on PixelIt and WebSocket exports.</p>
                            </section>
                        </div>
                    </v-card-text>
                </v-card>
            </v-col>
            <v-col cols="12" md="5" class="designer-preview-column">
                <v-card class="ui-panel" elevation="2" :inert="editingJson ? '' : null">
                    <v-card-title><h2>Matrix preview</h2></v-card-title>
                    <v-card-text>
                        <Liveview ref="matrix" class="screen-matrix text-center" :data="previewPixels" :options="previewOptions"
                            label="32 by 8 matrix preview" @pointerdown="startDrag" @pointermove="moveDrag"
                            @pointerup="stopDrag" @pointercancel="stopDrag" @lostpointercapture="stopDrag" />
                        <div v-if="layers.length" class="preview-tools">
                            <v-btn-toggle :value="activeLayer" class="matrix-layers" mandatory dense @change="selectedLayer = $event">
                                <v-btn v-for="layer in layers" :key="layer.key" :value="layer.key">{{ layer.label }}</v-btn>
                            </v-btn-toggle>
                            <div class="nudge-controls">
                                <v-btn v-for="arrow in arrows" :key="arrow.label" icon small :aria-label="'Move ' + arrow.label"
                                    @click="nudge(arrow.x, arrow.y)"><v-icon small>{{ arrow.icon }}</v-icon></v-btn>
                            </div>
                        </div>
                        <p v-if="layers.length" class="text-caption mt-2 mb-0">Drag the selected block on the matrix or use the arrows.</p>
                        <v-divider class="my-4" />
                        <div class="preview-tools">
                            <v-btn color="primary" :disabled="!connected || !!testError" @click="sendScreen">Show on PixelIt</v-btn>
                        </div>
                        <p v-if="testError || !connected" class="text-caption mt-2 mb-0">{{ testError || 'Connect PixelIt to show the screen.' }}</p>
                        <p v-if="text.bigFont > 1 || transition" class="text-caption mt-2 mb-0">
                            Check entrance effects and custom fonts on PixelIt.
                        </p>
                        <p v-if="blockAdded('clock')" class="text-caption mt-2 mb-0">Clock preview uses a sample time. PixelIt uses its own time and clock settings.</p>
                    </v-card-text>
                </v-card>
                <v-card class="ui-panel" elevation="2">
                    <v-card-title><h2>JSON</h2></v-card-title>
                    <v-card-text>
                        <v-select v-model="draft.format" :items="formats" label="Export format" :disabled="editingJson" />
                        <p v-if="draft.format === 'screen' && blockAdded('hold')" class="text-caption text--secondary">
                            To include the configured hold, select the WebSocket export format.
                        </p>
                        <v-text-field v-if="draft.format === 'websocket'" v-model.number="draft.duration"
                            type="number" min="0" max="2147483647" step="1" label="WebSocket hold (ms)"
                            :disabled="editingJson"
                            :error-messages="validDuration ? [] : ['Enter a whole number from 0 to 2147483647.']" />
                        <template v-if="editingJson">
                            <prism-editor ref="jsonEditor" v-model="jsonSource" class="editor screen-json mb-3"
                                :highlight="highlighter" line-numbers aria-label="Edit screen JSON" @input="jsonError = ''" />
                            <v-alert v-if="jsonError" dense text type="error" role="alert">{{ jsonError }}</v-alert>
                            <v-btn color="primary" @click="applyJsonEdit">Apply JSON</v-btn>
                            <v-btn text @click="endJsonEdit">Cancel</v-btn>
                        </template>
                        <template v-else>
                            <prism-editor class="editor screen-json mb-3" :value="output" :highlight="highlighter" readonly line-numbers aria-label="Generated JSON" />
                            <v-btn ref="editJsonButton" text @click="startJsonEdit()">Edit JSON</v-btn>
                            <v-btn text :disabled="!output" @click="copyJson">Copy JSON</v-btn>
                        </template>
                    </v-card-text>
                </v-card>
            </v-col>
        </v-row>
    </div>
</template>

<script>
import Liveview from './Liveview';
import GalleryIdInput from './GalleryIdInput';
import { PrismEditor } from 'vue-prism-editor';
import { highlight, languages } from 'prismjs/components/prism-core';
import { coordinate, previewHex, layoutText, linePixels, renderScreen, supportedCharacters, textColorCycleDuration } from '../utils/screenPreview';
import { galleryDeviceLimits } from '../utils/galleryCompatibility';
import actionFeedback from '../mixins/actionFeedback';
import { copyToClipboard } from '../utils/clipboard';
import { notify } from '../utils/feedback';
import { animationSize, buildIcon, icons, importScreenCall, isBitmap, isDuration, isObject, testMessage, transitions } from '../utils/screenDesigner';

function defaultText(textString, x = 0) {
    return { textString, hexColor: '#FFFFFF', scrollText: 'auto', position: { x, y: 1 } };
}

export default {
    name: 'ScreenDesigner',
    components: { GalleryIdInput, Liveview, PrismEditor },
    mixins: [actionFeedback],
    feedbackActions: { sendScreen: 'Screen test sent to PixelIt.' },
    data() {
        return {
            selectedLayer: 'text',
            characterIndex: 0,
            previewFrame: 0,
            previewPixels: [],
            animationTimer: null,
            colorCycleTimer: null,
            colorCycleStart: null,
            linePixelIndices: {},
            lineAxes: [
                { key: 'x', label: 'Start X', max: 31 }, { key: 'y', label: 'Start Y', max: 7 },
                { key: 'x2', label: 'End X', max: 31 }, { key: 'y2', label: 'End Y', max: 7 },
            ],
            clockOptions: [
                { key: 'withSeconds', label: 'Seconds' }, { key: 'blinkAnimated', label: 'Blink separator' },
                { key: 'drawWeekDays', label: 'Weekdays' }, { key: 'switchAktiv', label: 'Alternate with date' },
            ],
            clockFonts: [
                { text: 'Standard', value: 'standard' }, { text: 'Bold', value: 'fat' }, { text: 'Large', value: 'large' },
            ],
            textEffects: [
                { text: 'Solid', value: 'solid' }, { text: 'Gradient', value: 'gradient' }, { text: 'Rainbow', value: 'rainbow' },
            ],
            directions: [
                { text: 'Left → right', value: 'leftToRight' },
                { text: 'Right → left', value: 'rightToLeft' }, { text: 'Top → bottom', value: 'topToBottom' },
                { text: 'Bottom → top', value: 'bottomToTop' }, { text: '↘ Diagonal', value: 'topLeftToBottomRight' },
                { text: '↖ Diagonal', value: 'bottomRightToTopLeft' }, { text: '↙ Diagonal', value: 'topRightToBottomLeft' },
                { text: '↗ Diagonal', value: 'bottomLeftToTopRight' },
            ],
            draggedBlock: null,
            scrollTimer: null,
            scrollX: null,
            blockTypes: [
                { key: 'text', label: 'Text', icon: 'mdi-format-text' },
                { key: 'bitmap', label: 'Bitmap', icon: 'mdi-image-outline' },
                { key: 'bitmapAnimation', label: 'Animation', icon: 'mdi-filmstrip' },
                { key: 'bars', label: 'Lines', icon: 'mdi-vector-line' },
                { key: 'clock', label: 'Clock', icon: 'mdi-clock-outline' },
                { key: 'switchAnimation', label: 'Transition', icon: 'mdi-transition' },
                { key: 'hold', label: 'WebSocket hold', icon: 'mdi-timer-outline' },
            ],
            drag: null,
            icons,
            arrows: [
                { label: 'left', icon: 'mdi-arrow-left', x: -1, y: 0 },
                { label: 'up', icon: 'mdi-arrow-up', x: 0, y: -1 },
                { label: 'down', icon: 'mdi-arrow-down', x: 0, y: 1 },
                { label: 'right', icon: 'mdi-arrow-right', x: 1, y: 0 },
            ],
            colors: [
                { name: 'White', value: '#FFFFFF' }, { name: 'Red', value: '#FF5252' },
                { name: 'Amber', value: '#FFC107' }, { name: 'Green', value: '#69F094' },
                { name: 'Blue', value: '#50B8FF' }, { name: 'Purple', value: '#D19AFF' },
            ],
            editingJson: false,
            editingFlowCopy: false,
            jsonSource: '',
            jsonError: '',
            formats: [
                { text: 'Screen payload (HTTP / MQTT)', value: 'screen' },
                { text: 'WebSocket message with hold', value: 'websocket' },
            ],
            scrollModes: [
                { text: 'Automatic', value: 'auto' },
                { text: 'Always', value: true },
                { text: 'Off', value: false },
            ],
        };
    },
    computed: {
        availableBlocks() {
            return 'clock' in this.screen ? this.blockTypes.filter(block => block.key !== 'hold') : this.blockTypes;
        },
        previewOptions() {
            return { ...this.$store.state.matrixSize, cols: 32, rows: 8 };
        },
        textLayout() { return layoutText(this.text); },
        colorCycleDuration() { return textColorCycleDuration(this.text); },
        hasLineCycles() { return this.lines.some(line => textColorCycleDuration(line)); },
        lineDirections() { return [{ text: 'Start → end', value: '' }, ...this.directions]; },
        linePixelOptions() {
            return this.lines.map(line => linePixels(line).filter(([, , index]) => index < 64)
                .map(([x, y, index]) => ({ text: `LED ${index + 1} (${x}, ${y})`, value: index })));
        },
        scrollDelay() {
            const configured = this.$store.state.configData.scrollTextDefaultDelay;
            return Math.max(16, Math.min(10000, Number(this.text.scrollTextDelay || configured) || 100));
        },
        lines() {
            return [...('bar' in this.screen ? [this.screen.bar || {}] : []),
                ...(Array.isArray(this.screen.bars) ? this.screen.bars.map(line => line || {}) : [])];
        },
        bitmaps() { return Array.isArray(this.screen.bitmaps) ? this.screen.bitmaps.map(image => image || {}) : []; },
        clock() { return isObject(this.screen.clock) ? this.screen.clock : {}; },
        clockFont() {
            if (this.clockValue('fatFont')) return 'fat';
            return this.clockValue('largeFont') ? 'large' : 'standard';
        },
        animation() { return isObject(this.screen.bitmapAnimation) ? this.screen.bitmapAnimation : {}; },
        animationFrames() { return Array.isArray(this.animation.data) ? this.animation.data.length : 0; },
        limits() {
            const state = this.$store.state;
            return galleryDeviceLimits(state) || state.animationLimits || {};
        },
        textEffect() {
            return this.colorEffect(this.text);
        },
        colorDirection() {
            const direction = this.text.gradientDirection;
            if (this.directions.some(item => item.value === direction)) return direction;
            return this.colorCycleDuration ? 'leftToRight' : null;
        },
        characterOptions() {
            return supportedCharacters(this.text.textString).slice(0, 64)
                .map((character, index) => ({ text: `${index + 1} · ${character.trim() || 'Space'}`, value: index }));
        },
        hasCharacterColor() {
            return Array.isArray(this.text.characterColors) && this.validHex(this.text.characterColors[this.characterIndex]);
        },
        characterColor() {
            return this.hasCharacterColor ? this.text.characterColors[this.characterIndex] : this.pickerColor;
        },
        draft() { return this.$store.state.screenDesigner; },
        screen() { return this.draft.screen; },
        hasText() { return Object.prototype.hasOwnProperty.call(this.screen, 'text'); },
        hasBitmap() { return Object.prototype.hasOwnProperty.call(this.screen, 'bitmap'); },
        text() { return isObject(this.screen.text) ? this.screen.text : {}; },
        bitmap() { return isObject(this.screen.bitmap) ? this.screen.bitmap : {}; },
        bitmapValid() { return isBitmap(this.screen.bitmap); },
        validDuration() { return isDuration(this.draft.duration); },
        connected() { return !this.$demoMode && this.$store.state.socket.isConnected; },
        textColor() {
            if (typeof this.text.hexColor === 'string') return this.text.hexColor;
            const { r = 0, g = 0, b = 0 } = this.text.color || {};
            return '#' + [r, g, b].map(value => (Number(value) & 255).toString(16).padStart(2, '0')).join('');
        },
        pickerColor() { return /^#[a-f0-9]{6}$/i.test(this.textColor) ? this.textColor : '#ffffff'; },
        customTextColor() {
            return !this.colors.some(color => color.value.toLowerCase() === this.pickerColor.toLowerCase());
        },
        transition() {
            const effect = this.screen.switchAnimation;
            return effect && effect.aktiv ? effect.animation || 'unsupported' : '';
        },
        transitionItems() {
            const items = [...transitions];
            if (!items.some(item => item.value === this.transition)) {
                items.push({ text: 'Imported transition', value: this.transition });
            }
            return items;
        },
        durationOptions() {
            const options = [
                { text: '5 seconds', value: 5000 },
                { text: '10 seconds', value: 10000 },
                { text: '30 seconds', value: 30000 },
            ];
            if (!options.some(option => option.value === this.draft.duration)) {
                options.push({ text: this.validDuration ? `${this.draft.duration / 1000} seconds` : 'Custom', value: this.draft.duration });
            }
            return options;
        },
        layers() {
            const layers = [];
            if (this.animationFrames) layers.push({ key: 'bitmapAnimation', label: 'Animation' });
            if (this.bitmapValid) layers.push({ key: 'bitmap', label: this.bitmaps.length ? 'Bitmap 1' : 'Bitmap' });
            this.bitmaps.forEach((image, index) => {
                if (isBitmap(image)) layers.push({ key: index, label: this.bitmapLayerLabel(index) });
            });
            if (this.hasText) layers.push({ key: 'text', label: 'Text' });
            return layers;
        },
        activeLayer() {
            if (this.layers.some(layer => layer.key === this.selectedLayer)) return this.selectedLayer;
            if (this.hasText) return 'text';
            if (this.bitmapValid) return 'bitmap';
            return this.layers[0]?.key;
        },
        output() {
            if (this.draft.format === 'screen') return JSON.stringify(this.screen, null, 2);
            if (!this.validDuration) return '';
            return JSON.stringify({
                ...this.draft.envelope,
                forcedDuration: this.draft.duration,
                setScreen: this.screen,
            }, null, 2);
        },
        testError() {
            try {
                testMessage(this.screen, this.draft.duration, this.limits);
                return '';
            } catch (error) {
                return error.message;
            }
        },
    },
    watch: {
        previewFrame: 'drawPreview',
        text: 'restartScrollPreview',
        scrollDelay: 'syncScrollVisibility',
        colorCycleDuration: 'syncColorCycleVisibility',
        hasLineCycles: 'syncColorCycleVisibility',
        'animation.data': 'restartAnimation',
        'animation.animationDelay': 'restartAnimation',
        'animation.rubberbanding': 'restartAnimation',
        screen() {
            if (this.characterIndex >= this.characterOptions.length) this.characterIndex = 0;
            this.drawPreview();
        },
    },
    mounted() {
        if (typeof this.$route.params.flowImport === 'string') {
            this.startJsonEdit(this.$route.params.flowImport);
        }
        document.addEventListener('visibilitychange', this.syncPreviewVisibility);
        this.restartAnimation();
        this.restartScrollPreview();
        this.syncColorCycleVisibility();
    },
    beforeDestroy() {
        document.removeEventListener('visibilitychange', this.syncPreviewVisibility);
        this.stopAnimation();
        this.stopScrollPreview();
        this.stopColorCycle();
    },
    methods: {
        coordinate,
        highlighter(code) {
            return highlight(code, languages.json);
        },
        blockAdded(key) {
            if (key === 'hold') return this.draft.duration !== 0 && !('clock' in this.screen);
            if (key === 'bars') return 'bars' in this.screen || 'bar' in this.screen;
            if (key === 'switchAnimation') return !!this.transition;
            return Object.prototype.hasOwnProperty.call(this.screen, key);
        },
        addBlock(key) {
            if (this.blockAdded(key)) return;
            if (key === 'text') this.addText();
            if (key === 'bitmap') this.chooseIcon(icons[0]);
            if (key === 'bitmapAnimation') {
                this.draft.screen = { ...this.screen, bitmapAnimation: { data: [], animationDelay: 200, position: { x: 0, y: 0 } } };
            }
            if (key === 'bars') this.addLine();
            if (key === 'clock') this.draft.screen = { ...this.screen, clock: {} };
            if (key === 'switchAnimation') this.setTransition('fade');
            if (key === 'hold') this.draft.duration = 5000;
        },
        startBlockDrag(event, key) {
            this.draggedBlock = key;
            event.dataTransfer.setData('text/plain', key);
            event.dataTransfer.effectAllowed = 'copy';
        },
        dropBlock() {
            if (this.draggedBlock) this.addBlock(this.draggedBlock);
            this.draggedBlock = null;
        },
        setField(block, field, value) {
            const source = isObject(this.screen[block]) ? this.screen[block] : {};
            this.draft.screen = { ...this.screen, [block]: { ...source, [field]: value } };
        },
        validHex(color) { return typeof color === 'string' && /^#[a-f0-9]{6}$/i.test(color); },
        blockColor(block, fallback = '#FFFFFF') {
            if (this.validHex(block.hexColor)) return block.hexColor;
            if (!block.color) return fallback;
            return '#' + ['r', 'g', 'b'].map(channel =>
                (Number(block.color[channel]) & 255).toString(16).padStart(2, '0')).join('');
        },
        clockValue(key) {
            if (this.clock[key] !== undefined) return this.clock[key];
            const config = this.$store.state.configData;
            const setting = 'clock' + key[0].toUpperCase() + key.slice(1);
            return config[setting] ?? config[key];
        },
        setClockFont(font) {
            this.draft.screen = { ...this.screen, clock: { ...this.clock, fatFont: font === 'fat', largeFont: font === 'large' } };
        },
        setClockColor(color) {
            const clock = { ...this.clock, hexColor: color };
            delete clock.color;
            this.draft.screen = { ...this.screen, clock };
        },
        setOptional(block, key, value) {
            const settings = { ...this.screen[block] };
            if (value === '') delete settings[key];
            else settings[key] = value;
            this.draft.screen = { ...this.screen, [block]: settings };
        },
        setNumber(block, key, value, min, max, optional = false) {
            if (value === '' && optional) this.setOptional(block, key, '');
            else this.setField(block, key, Math.min(max, Math.max(min, Math.trunc(Number(value)) || min)));
        },
        replaceLines(lines) {
            const screen = { ...this.screen };
            delete screen.bar;
            delete screen.bars;
            if (lines.length === 1) screen.bar = lines[0];
            if (lines.length > 1) screen.bars = lines;
            this.draft.screen = screen;
        },
        addLine() {
            if (this.lines.length >= 32) return;
            const y = Math.max(0, 7 - this.lines.length % 8);
            this.replaceLines([...this.lines, { hexColor: '#50B8FF', position: { x: 0, y, x2: 31, y2: y } }]);
        },
        removeLine(index) {
            this.linePixelIndices = {};
            this.replaceLines(this.lines.filter((line, current) => current !== index));
        },
        editLine(index, key, value, max) {
            const lines = this.lines.slice();
            const line = lines[index];
            const pixel = Math.min(max, Math.max(0, Math.trunc(Number(value)) || 0));
            lines[index] = key === 'hexColor'
                ? { ...line, hexColor: value }
                : { ...line, position: { ...line.position, [key]: pixel } };
            this.replaceLines(lines);
        },
        bitmapLayerLabel(index) {
            return `Bitmap ${index + (this.bitmapValid ? 2 : 1)}`;
        },
        duplicateBitmap() {
            if (!this.bitmapValid) return;
            const position = { x: Math.min(31, this.coordinate(this.bitmap, 'x') + this.bitmap.size.width), y: this.coordinate(this.bitmap, 'y') };
            this.selectedLayer = this.bitmaps.length;
            this.draft.screen = { ...this.screen, bitmaps: [...this.bitmaps, { ...this.bitmap, position }] };
        },
        editBitmap(index, key, value) {
            const bitmaps = this.bitmaps.slice();
            const image = bitmaps[index];
            if (key === 'icon') {
                const icon = icons.find(item => item.name === value);
                if (!icon) return;
                bitmaps[index] = buildIcon(icon, coordinate(image, 'x'), coordinate(image, 'y'));
            } else {
                const maximum = key === 'x' ? 31 : 7;
                const pixel = Math.min(maximum, Math.max(-maximum, Math.trunc(Number(value)) || 0));
                bitmaps[index] = { ...image, position: { ...image.position, [key]: pixel } };
            }
            this.draft.screen = { ...this.screen, bitmaps };
        },
        removeBitmap(index) {
            this.drag = null;
            if (Number.isInteger(this.selectedLayer)) {
                if (this.selectedLayer === index) this.selectedLayer = 'bitmap';
                else if (this.selectedLayer > index) this.selectedLayer -= 1;
            }
            const bitmaps = this.bitmaps.filter((image, current) => current !== index);
            if (!bitmaps.length) this.removeBlock('bitmaps');
            else this.draft.screen = { ...this.screen, bitmaps };
        },
        colorEffect(block) {
            if (block.rainbow === true) return 'rainbow';
            return this.validHex(block.gradientEnd) ? 'gradient' : 'solid';
        },
        withColorEffect(block, effect) {
            const settings = { ...block };
            delete settings.rainbow;
            if (effect === 'rainbow') settings.rainbow = true;
            if (effect === 'gradient') settings.gradientEnd = this.validHex(settings.gradientEnd) ? settings.gradientEnd : '#FF0088';
            else delete settings.gradientEnd;
            if (effect === 'solid') {
                delete settings.gradientDirection;
                delete settings.gradientCycleMs;
            }
            return settings;
        },
        setTextEffect(effect) {
            const text = this.withColorEffect(this.text, effect);
            if (effect !== 'solid') text.gradientDirection = this.colorDirection || 'leftToRight';
            this.draft.screen = { ...this.screen, text };
        },
        setLineEffect(index, effect) {
            const lines = this.lines.slice();
            lines[index] = this.withColorEffect(lines[index], effect);
            this.replaceLines(lines);
        },
        setLineField(index, key, value) {
            const lines = this.lines.slice();
            const line = { ...lines[index] };
            if (value === '') delete line[key];
            else line[key] = value;
            lines[index] = line;
            this.replaceLines(lines);
        },
        setLineCycle(index, value) {
            const cycle = value === '' ? '' : Math.min(60000, Math.max(250, Math.trunc(Number(value)) || 250));
            this.setLineField(index, 'gradientCycleMs', cycle);
        },
        selectedLinePixel(index) {
            const selected = this.linePixelIndices[index];
            const options = this.linePixelOptions[index];
            return options.some(option => option.value === selected) ? selected : options[0].value;
        },
        linePixelColor(index) {
            const { pixelColors } = this.lines[index];
            const color = Array.isArray(pixelColors) ? pixelColors[this.selectedLinePixel(index)] : null;
            return this.validHex(color) ? color : null;
        },
        setLinePixelColor(index, color) {
            const line = this.lines[index];
            const colors = Array.isArray(line.pixelColors) ? line.pixelColors.slice(0, 64) : [];
            const pixel = this.selectedLinePixel(index);
            while (colors.length <= pixel) colors.push(null);
            colors[pixel] = color;
            while (colors.length && colors[colors.length - 1] === null) colors.pop();
            this.setLineField(index, 'pixelColors', colors.length ? colors : '');
        },
        setCustomTextColor(color) {
            if (this.validHex(color) && color.toLowerCase() !== this.pickerColor.toLowerCase()) {
                this.setField('text', 'hexColor', color);
            }
        },
        setCharacterColor(color) {
            const colors = Array.isArray(this.text.characterColors) ? this.text.characterColors.slice() : [];
            while (colors.length <= this.characterIndex) colors.push(null);
            colors[this.characterIndex] = color;
            while (colors.length && colors[colors.length - 1] === null) colors.pop();
            this.setOptional('text', 'characterColors', colors.length ? colors : '');
        },
        setWipe(bitmap) {
            const switchAnimation = { ...this.screen.switchAnimation, width: bitmap.size.width, data: bitmap.data };
            this.draft.screen = { ...this.screen, switchAnimation };
        },
        layerSource(block) {
            if (Number.isInteger(block)) return this.bitmaps[block];
            return block === 'bitmapAnimation' ? this.animation : this[block];
        },
        moveLayer(block, x, y) {
            const source = this.layerSource(block);
            const size = block === 'bitmapAnimation' ? animationSize(source) : source.size;
            const minX = size?.width > 0 ? 1 - size.width : 0;
            const minY = size?.height > 0 ? 1 - size.height : 0;
            const position = {
                ...source.position,
                x: Math.min(31, Math.max(minX, x)),
                y: Math.min(7, Math.max(minY, y)),
            };
            if (Number.isInteger(block)) {
                const bitmaps = this.bitmaps.slice();
                bitmaps[block] = { ...source, position };
                this.draft.screen = { ...this.screen, bitmaps };
                return;
            }
            const settings = block === 'text' ? { centerText: false } : {};
            this.draft.screen = { ...this.screen, [block]: { ...source, ...settings, position } };
        },
        nudge(x, y) {
            const block = this.activeLayer;
            const source = this.layerSource(block);
            const startX = block === 'text' && source.centerText ? this.textLayout.origin : this.coordinate(source, 'x');
            this.moveLayer(block, startX + x, this.coordinate(source, 'y') + y);
        },
        matrixPoint(event) {
            const canvas = event.currentTarget;
            const bounds = canvas.getBoundingClientRect();
            const style = getComputedStyle(canvas);
            const left = parseFloat(style.borderLeftWidth) + parseFloat(style.paddingLeft);
            const right = parseFloat(style.borderRightWidth) + parseFloat(style.paddingRight);
            const top = parseFloat(style.borderTopWidth) + parseFloat(style.paddingTop);
            const bottom = parseFloat(style.borderBottomWidth) + parseFloat(style.paddingBottom);
            const { rectWidth, rectHeight, padding } = this.$refs.matrix.canvasSettings;
            return {
                x: Math.floor((event.clientX - bounds.left - left) * canvas.width /
                    ((bounds.width - left - right) * (rectWidth + padding))),
                y: Math.floor((event.clientY - bounds.top - top) * canvas.height /
                    ((bounds.height - top - bottom) * (rectHeight + padding))),
            };
        },
        startDrag(event) {
            if (this.drag || event.button !== 0 || !this.layers.length) return;
            const block = this.activeLayer;
            const source = this.layerSource(block);
            const start = this.matrixPoint(event);
            this.drag = {
                block, start, pointerId: event.pointerId,
                x: block === 'text' && source.centerText ? this.textLayout.origin : this.coordinate(source, 'x'),
                y: this.coordinate(source, 'y'),
            };
            event.currentTarget.setPointerCapture(event.pointerId);
        },
        moveDrag(event) {
            if (!this.drag || this.drag.pointerId !== event.pointerId) return;
            const { block, x, y, start } = this.drag;
            const point = this.matrixPoint(event);
            if (point.x === start.x && point.y === start.y && !this.drag.moved) return;
            this.drag.moved = true;
            this.moveLayer(block, x + point.x - start.x, y + point.y - start.y);
        },
        stopDrag(event) {
            if (this.drag && this.drag.pointerId === event.pointerId) this.drag = null;
        },
        removeBlock(key) {
            this.drag = null;
            const screen = { ...this.screen };
            delete screen[key];
            this.draft.screen = screen;
        },
        addText() {
            this.draft.screen = {
                ...this.screen,
                text: defaultText('PixelIt', this.bitmapValid ? Math.min(31, this.bitmap.size.width + 1) : 0),
            };
            this.selectedLayer = 'text';
        },
        useGalleryBitmap(block, id) {
            const position = this.bitmap.position || { x: 0, y: 0 };
            this.draft.screen = { ...this.screen, bitmap: { ...this.bitmap, ...block, position } };
            this.selectedLayer = 'bitmap';
            notify(`Gallery item #${id} loaded.`, 'success');
        },
        useGalleryAnimation(block, id) {
            const position = this.animation.position || { x: 0, y: 0 };
            this.draft.screen = { ...this.screen, bitmapAnimation: { ...this.animation, ...block, position } };
            this.selectedLayer = 'bitmapAnimation';
            this.previewFrame = 0;
            notify(`Gallery item #${id} loaded.`, 'success');
        },
        chooseIcon(icon) {
            this.$refs.bitmapGallery?.cancel();
            const hadIcon = this.bitmapValid;
            const x = hadIcon ? this.coordinate(this.bitmap, 'x') : 0;
            const y = hadIcon ? this.coordinate(this.bitmap, 'y') : 0;
            const screen = { ...this.screen, bitmap: buildIcon(icon, x, y) };
            if (!hadIcon && this.hasText && this.coordinate(this.text, 'x') === 0) {
                screen.text = { ...this.text, centerText: false, position: { ...this.text.position, x: 9 } };
            }
            this.selectedLayer = 'bitmap';
            this.draft.screen = screen;
        },
        setTransition(animation) {
            if (!animation) {
                this.removeBlock('switchAnimation');
                return;
            }
            const switchAnimation = { ...this.screen.switchAnimation, aktiv: true, animation };
            if (animation !== 'bitmapWipe') {
                delete switchAnimation.width;
                delete switchAnimation.data;
            } else if (!Array.isArray(switchAnimation.data)) {
                const image = buildIcon(icons[2]);
                switchAnimation.width = image.size.width;
                switchAnimation.data = image.data;
            }
            this.draft.screen = { ...this.screen, switchAnimation };
        },
        startJsonEdit(flowSource) {
            this.jsonSource = flowSource ?? this.output;
            this.editingFlowCopy = flowSource !== undefined;
            this.editingJson = true;
            this.$nextTick(() => this.$refs.jsonEditor?.$el.querySelector('textarea')?.focus());
        },
        endJsonEdit() {
            this.editingJson = false;
            this.jsonSource = '';
            this.jsonError = '';
            this.$nextTick(() => this.$refs.editJsonButton?.$el.focus());
        },
        applyJsonEdit() {
            try {
                const { screen, envelope } = importScreenCall(this.jsonSource);
                const defaultDuration = this.editingFlowCopy ? 5000 : this.draft.duration;
                const duration = envelope && 'forcedDuration' in envelope ? envelope.forcedDuration : defaultDuration;
                if (envelope && !isDuration(duration)) {
                    throw new Error('Enter a whole duration from 0 to 2147483647 ms.');
                }
                this.$refs.bitmapGallery?.cancel();
                this.$refs.animationGallery?.cancel();
                this.draft.screen = screen;
                this.draft.envelope = envelope || (this.editingFlowCopy ? null : this.draft.envelope);
                this.draft.duration = duration;
                this.draft.format = envelope ? 'websocket' : 'screen';
                this.endJsonEdit();
            } catch (error) {
                this.jsonError = error instanceof SyntaxError ? 'Invalid JSON.' : error.message;
            }
        },
        async copyJson() {
            try {
                await copyToClipboard(this.output);
                notify('ScreenCall copied.', 'success');
            } catch (error) {
                notify(error.message, 'error');
            }
        },
        sendScreen() {
            this.$socket.sendObj(testMessage(this.screen, this.draft.duration, this.limits));
        },
        restartAnimation() {
            this.previewFrame = 0;
            this.syncAnimationVisibility();
        },
        syncAnimationVisibility() {
            this.stopAnimation();
            if (document.hidden || this.animationFrames < 2) return;

            const { rubberbanding, animationDelay } = this.animation;
            const last = this.animationFrames - 1;
            let step = 1;
            this.animationTimer = setInterval(() => {
                if (this.previewFrame === last && step === 1) {
                    if (!rubberbanding) {
                        this.previewFrame = 0;
                        return;
                    }
                    step = -1;
                } else if (this.previewFrame === 0) {
                    step = 1;
                }
                this.previewFrame += step;
            }, Math.max(16, Math.min(65535, Number(animationDelay) || 200)));
        },
        stopAnimation() {
            clearInterval(this.animationTimer);
            this.animationTimer = null;
        },
        syncPreviewVisibility() {
            this.syncAnimationVisibility();
            this.syncScrollVisibility();
            this.syncColorCycleVisibility();
        },
        restartScrollPreview() {
            const { scrolls, dots, origin } = this.textLayout;
            this.scrollX = scrolls && dots.length ? origin : null;
            this.syncScrollVisibility();
            this.drawPreview();
        },
        syncScrollVisibility() {
            this.stopScrollPreview();
            if (document.hidden || this.scrollX === null) return;

            this.scrollTimer = setInterval(() => {
                this.scrollX = this.scrollX > this.textLayout.left - this.textLayout.width ? this.scrollX - 1 : 32;
                this.drawPreview();
            }, this.scrollDelay);
        },
        stopScrollPreview() {
            clearInterval(this.scrollTimer);
            this.scrollTimer = null;
        },
        syncColorCycleVisibility() {
            this.stopColorCycle();
            if (document.hidden || (!this.colorCycleDuration && !this.hasLineCycles)) return;
            this.colorCycleStart = performance.now();
            this.colorCycleTimer = setInterval(this.drawPreview, 60);
        },
        stopColorCycle() {
            clearInterval(this.colorCycleTimer);
            this.colorCycleTimer = null;
            this.colorCycleStart = null;
        },
        drawPreview() {
            const clockOnly = isObject(this.screen.clock) && !this.hasText && !this.hasBitmap &&
                !this.animationFrames && !this.lines.length && !this.bitmaps.length;
            const clockColor = this.blockColor(this.clock, this.clockValue('clockColor') || '#FFFFFF');
            const sample = { textString: this.clockValue('withSeconds') ? '12:34:56' : '12:34',
                hexColor: clockColor, position: { x: this.clockValue('withSeconds') ? 2 : 7, y: 1 } };
            const elapsed = this.colorCycleStart === null ? 0 : performance.now() - this.colorCycleStart;
            const phase = this.colorCycleDuration ? Math.floor((elapsed % this.colorCycleDuration) * 256 / this.colorCycleDuration) : 0;
            const pixels = clockOnly ? renderScreen({ text: sample }, layoutText(sample))
                : renderScreen(this.screen, this.textLayout, this.scrollX, this.previewFrame, phase, elapsed);
            this.previewPixels = Array.from(pixels, previewHex);
        },
    },
};
</script>

<style scoped>
.screen-builder {
    --text-block: #3978c5;
    --bitmap-block: #22846b;
    --bitmapAnimation-block: #267c91;
    --bars-block: #bc4f58;
    --clock-block: #8a6cb4;
    --transition-block: #6958b8;
    --hold-block: #9b641f;
    --builder-border: rgba(128, 128, 128, .25);
    --builder-tint: rgba(128, 128, 128, .06);
    --block-surface: #fafafa;
    --block-border: #a4a4a4;
    --block-heading-bg: #eee;
}

.theme--dark .screen-builder {
    --text-block: #78b6ff;
    --bitmap-block: #59cfad;
    --bitmapAnimation-block: #5dcee7;
    --bars-block: #ff8c95;
    --clock-block: #cba8ef;
    --transition-block: #b3a4fb;
    --hold-block: #f2b363;
    --block-surface: #252525;
    --block-border: #686868;
    --block-heading-bg: #343434;
}
.block-text { --block-color: var(--text-block); }
.block-bitmap { --block-color: var(--bitmap-block); }
.block-bitmapAnimation { --block-color: var(--bitmapAnimation-block); }
.block-bars { --block-color: var(--bars-block); }
.block-clock { --block-color: var(--clock-block); }
.block-switchAnimation { --block-color: var(--transition-block); }
.block-hold { --block-color: var(--hold-block); }

.block-palette,
.preview-tools,
.icon-choices,
.text-options,
.color-swatches,
.animation-source,
.character-colors {
    display: flex;
    align-items: center;
    gap: 8px;
    flex-wrap: wrap;
}
.block-palette { margin-bottom: 16px; }
.palette-block:not(:disabled) { cursor: grab; }
.palette-block.v-btn--outlined:not(:disabled) { border-color: var(--builder-border); }
.palette-block:not(:disabled) .v-icon { color: var(--block-color); }
.block-stack {
    display: grid;
    gap: 18px;
}
.block-drop-active .block-stack {
    outline: 2px dashed var(--v-primary-base, #1976d2);
    outline-offset: 4px;
    border-radius: 8px;
}
.screen-block {
    min-width: 0;
    padding: 0 12px 12px;
    border: 1px solid var(--block-border);
    border-inline-start: 5px solid var(--block-color);
    border-radius: 8px;
    background: var(--block-surface);
}
.block-heading {
    display: flex;
    justify-content: space-between;
    align-items: center;
    min-height: 46px;
    margin: 0 -12px 12px;
    padding: 0 12px;
    border-bottom: 1px solid var(--block-border);
    border-start-end-radius: 7px;
    background: var(--block-heading-bg);
}
.block-heading h3 {
    color: rgba(0, 0, 0, .87);
    font-size: 16px;
    line-height: 1.4;
}
.theme--dark .block-heading h3 {
    color: #fff;
}
.block-heading h3 .v-icon {
    color: var(--block-color);
}
.block-placeholder {
    padding: 12px;
    border: 1px dashed var(--builder-border);
    border-radius: 8px;
}
.field-row,
.layer-row {
    display: grid;
    gap: 8px;
    align-items: center;
}
.field-row {
    margin-top: 10px;
    grid-template-columns: repeat(auto-fit, minmax(min(100%, 156px), 1fr));
}
.field-row > *,
.layer-row > *,
.character-colors > * {
    min-width: 0;
}
.field-row ::v-deep .v-input__slot,
.layer-row ::v-deep .v-input__slot,
.character-colors ::v-deep .v-input__slot {
    box-sizing: border-box;
    max-width: 100%;
}
.scroll-fields,
.effect-fields {
    grid-template-columns: repeat(auto-fit, minmax(min(100%, 176px), 1fr));
    gap: 12px;
}
.effect-fields .inline-color {
    justify-content: space-between;
    min-height: 40px;
    padding: 0 10px;
    border: 1px solid var(--builder-border);
    border-radius: 4px;
}
.layer-row {
    grid-template-columns: 28px repeat(4, minmax(0, 1fr)) 28px;
    margin-bottom: 8px;
}
.block-bitmap .layer-row {
    grid-template-columns: minmax(90px, 2fr) repeat(2, minmax(0, 1fr)) 28px;
}
.inline-color {
    display: flex;
    align-items: center;
    gap: 8px;
    font-size: 13px;
}
.inline-color input,
.layer-color {
    width: 28px;
    height: 28px;
    cursor: pointer;
}
.block-details {
    margin-top: 12px;
    padding: 8px 10px;
    border-radius: 8px;
    background: var(--builder-tint);
}
.block-details summary {
    cursor: pointer;
    font-size: 13px;
    font-weight: 600;
}
.character-colors {
    margin-top: 12px;
    gap: 8px 12px;
}
.character-colors .v-input { flex: 1 1 136px; max-width: 200px; }
.animation-source { justify-content: space-between; }
.preview-tools { justify-content: space-between; }
.matrix-layers { flex-wrap: wrap; }
.text-options {
    gap: 14px;
    margin-bottom: 12px;
}
.screen-matrix {
    margin-bottom: 12px;
}
.screen-matrix ::v-deep canvas {
    touch-action: none;
    cursor: grab;
    image-rendering: pixelated;
}
.screen-matrix ::v-deep canvas:active { cursor: grabbing; }
.color-swatch {
    width: 30px;
    height: 30px;
    border: 1px solid #777;
    border-radius: 50%;
    cursor: pointer;
}
.custom-color {
    display: inline-grid;
    place-items: center;
}
.custom-color-selected .v-icon {
    color: white;
    mix-blend-mode: difference;
}
.color-swatch[aria-pressed='true'],
.custom-color-selected {
    outline: 2px solid currentColor;
    outline-offset: 2px;
}
.screen-json {
    max-height: 330px;
    overflow: auto;
}
@media (max-width: 599px) {
    .designer-preview-column { order: -1; }
    .screen-block { padding: 0 9px 10px; }
    .layer-row { grid-template-columns: 24px repeat(2, minmax(0, 1fr)) 24px; }
    .layer-row .layer-color { grid-row: span 2; }
    .layer-row .v-btn { grid-column: 4; grid-row: 1; }
}
</style>
