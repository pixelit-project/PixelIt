<template>
    <v-app>
        <!-- Sidebar -->
        <v-navigation-drawer v-model="drawer" class="app-navigation" app>
            <v-img class="mt-3" max-height="100" src="./assets/logo.png" contain></v-img>
            <nav-links :items="getNavLinks" />
        </v-navigation-drawer>
        <!-- Bar -->
        <v-app-bar app>
            <v-app-bar-nav-icon aria-label="Toggle navigation" @click="drawer = !drawer"></v-app-bar-nav-icon>
            <v-toolbar-title><b>PixelIt</b><span class="brand-subtitle"> - The Matrix Display</span></v-toolbar-title>
            <v-spacer />
            <div v-if="displayHostname" class="hostname padded" :title="`Hostname: ${displayHostname}`">{{ displayHostname }}</div>
            <v-chip small outlined class="connection-status mr-2" :color="isDemoMode ? 'info' : sockedIsConnected ? 'success' : connectionFailed ? 'error' : 'warning'" role="status" aria-live="polite">
                <v-icon left small>{{ sockedIsConnected || isDemoMode ? 'mdi-lan-connect' : 'mdi-lan-disconnect' }}</v-icon>
                {{ isDemoMode ? 'Demo' : sockedIsConnected ? 'Connected' : connectionFailed ? 'Offline' : 'Connecting…' }}
            </v-chip>
            <v-btn icon @click="changeTheme" title="Change theme" aria-label="Change theme">
                <v-icon v-if="darkModeActive">mdi-brightness-4</v-icon>
                <v-icon v-else>mdi-brightness-4</v-icon>
            </v-btn>
        </v-app-bar>
        <!-- Content -->
        <v-main app>
            <v-alert v-if="webUiUpdated" type="info" class="ma-4" role="status">
                <div class="d-flex align-center flex-wrap">
                    <div class="mr-4">
                        <strong>Web interface updated</strong>
                        <div>Reload this page to use the new version.</div>
                    </div>
                    <v-btn outlined class="my-1" @click="reloadWebUi">Reload</v-btn>
                </div>
            </v-alert>
            <router-view />
        </v-main>
        <v-snackbar v-model="feedback.visible" :color="feedback.color" :timeout="feedback.color === 'error' ? 10000 : 5000" bottom>
            <span role="status" aria-live="polite">{{ feedback.message }}</span>
            <template v-slot:action="{ attrs }"><v-btn icon v-bind="attrs" aria-label="Dismiss message" @click="feedback.visible = false"><v-icon>mdi-close</v-icon></v-btn></template>
        </v-snackbar>
    </v-app>
</template>

<script>
import NavLinks from './components/NavLinks';
import { isNewVersionAvailable } from './utils/update';
import { feedback } from './utils/feedback';
import './styles/ui.css';
export default {
    provide() {
        return {
            retryReleaseInfo: () => getCurrentGitReleaseData(this),
            retryStatistics: () => getStatistics(this),
            retryUserMap: () => getUserMap(this),
        };
    },
    created: function () {
        // Get style cookie
        this.$vuetify.theme.dark = this.$cookies.get('theme_dark') ? this.$cookies.get('theme_dark') === 'true' : true;

        this.webUiWasConnected = this.sockedIsConnected;
        this.trackConnection(this.sockedIsConnected);
        getCurrentGitReleaseData(this);    
        sendTelemetry(this);
        getCommunityData(this);

        // Check again every 15 minutes
        setInterval(() => {
            getCurrentGitReleaseData(this);
        }, 1000 * 60 * 15);

        // Check again every 15 minutes
        setInterval(() => {
            getCommunityData(this);
        }, 1000 * 60 * 15);

        // Send again every 12 houres
        setInterval(() => {
            sendTelemetry(this);
        }, 1000 * 60 * 60 * 12);
    },
    components: {
        NavLinks,
    },
    data: () => ({
        drawer: null,
        feedback,
        connectionFailed: false,
        connectionTimer: null,
        webUiUpdated: process.env.NODE_ENV === 'development' && process.env.VUE_APP_PREVIEW_WEBUI_RELOAD === 'true',
    }),
    computed: {
        darkModeActive() {
            return this.$vuetify.theme.dark;
        },
        sockedIsConnected() {
            return this.$store.state.socket.isConnected;
        },
        isDemoMode() {
            return this.$demoMode;
        },
        getNavLinks() {
            return this.$store.state.navLinks;
        },
        displayHostname() {
            return this.$store.state.displayHostname;
        },
    },
    beforeDestroy() {
        clearTimeout(this.connectionTimer);
        clearTimeout(this.communityTimer);
        if (this.webUiCheck) this.webUiCheck.abort();
    },
    methods: {
        trackConnection(connected) {
            clearTimeout(this.connectionTimer);
            this.connectionFailed = false;
            if (!connected && !this.isDemoMode) this.connectionTimer = setTimeout(() => { this.connectionFailed = true; }, 15000);
        },
        async checkWebUiBuild() {
            const currentBuild = document.querySelector('meta[name="pixelit-webui-build"]');
            if (this.isDemoMode || this.$pixelitHost !== window.location.host || !currentBuild || this.webUiUpdated || this.webUiCheck) return;
            const request = new AbortController();
            this.webUiCheck = request;
            const timeout = setTimeout(() => request.abort(), 5000);
            try {
                const response = await fetch('/', { cache: 'no-store', redirect: 'error', signal: request.signal });
                if (!response.ok) return;
                const html = await response.text();
                const nextBuild = html.match(/<meta name="pixelit-webui-build" content="([a-f0-9]{64})">/);
                if (nextBuild && nextBuild[1] !== currentBuild.content) this.webUiUpdated = true;
            } catch {
                // A failed check can be retried on the next reconnect.
            } finally {
                clearTimeout(timeout);
                this.webUiCheck = null;
            }
        },
        reloadWebUi() {
            window.location.reload();
        },
        changeTheme() {
            this.$vuetify.theme.dark = !this.$vuetify.theme.dark;
            this.$cookies.set('theme_dark', this.$vuetify.theme.dark);
        },
    },
    watch: {
        sockedIsConnected(connected) {
            this.trackConnection(connected);
            if (!connected) return;
            if (this.webUiWasConnected) this.checkWebUiBuild();
            this.webUiWasConnected = true;
        },
        '$store.state.configData.includePrereleases': function () { selectCurrentRelease(this); },
        '$store.state.gitVersion': function (newVal) {
            if (this.$store.state.version) {
                //this.$store.state.newVersionAvailable = newVal != this.$store.state.version;
                this.$store.state.newVersionAvailable = isNewVersionAvailable(this.$store.state.version, newVal);
            }
        },
        '$store.state.version': function (newVal) {
            if (this.$store.state.gitVersion) {
                //this.$store.state.newVersionAvailable = newVal != this.$store.state.gitVersion;
                this.$store.state.newVersionAvailable = isNewVersionAvailable(newVal, this.$store.state.gitVersion);
            }
        },
    },
};

function selectCurrentRelease(vue) {
    const includePrereleases = (vue.$store.state.configData || {}).includePrereleases === true;
    const release = vue.$store.state.gitReleases.find(release => release && (includePrereleases || release.prerelease !== true));
    vue.$store.state.gitVersion = release ? release.version : null;
    vue.$store.state.gitDownloadUrl = release ? release.downloadURL : null;
}

async function getCurrentGitReleaseData(vue) {
    if (vue.releasesPending) return;
    vue.releasesPending = true;
    vue.$store.state.gitReleasesLoaded = false;
    try {
        const response = await fetch(`${vue.$apiServerBaseURL}/releases?includePrereleases=true`);
        if (!response.ok) throw new Error(`HTTP ${response.status}`);
        const releases = await response.json();
        if (!Array.isArray(releases)) throw new Error('Invalid release data');
        vue.$store.state.gitReleases = releases;
        selectCurrentRelease(vue);
    } catch (error) {
        console.log(`getCurrentGitReleaseData: error (${error})`);
    } finally {
        vue.releasesPending = false;
        vue.$store.state.gitReleasesLoaded = true;
    }
}

async function sendTelemetry(vue) {
    setTimeout(() => {
        if (vue.$store.state.configData != {} && vue.$store.state.telemetryData != '') {
            // if sendTelemetry disabled force return!
            if (vue.$store.state.configData.sendTelemetry == false) {
                return;
            }
            // send telemetry
            fetch(`${vue.$apiServerBaseURL}/telemetry`, {
                method: 'POST',      
                headers: { Accept: 'application/json', 'Content-Type': 'application/json', 'Client': vue.$client},      
                body: vue.$store.state.telemetryData,
            });
        } else {
            sendTelemetry(vue);
        }
    }, 1000);
}

function getCommunityData(vue) {
    clearTimeout(vue.communityTimer);
    const uuid = getUUID(vue);
    if (!uuid) {
        vue.communityTimer = setTimeout(() => getCommunityData(vue), 600);
        return;
    }
    getUserMap(vue);
    getStatistics(vue);
}

async function getUserMap(vue) {
    const uuid = getUUID(vue);
    if (!uuid || vue.userMapPending) return;
    vue.userMapPending = true;
    const state = vue.$store.state;
    if (state.userMapData.error) state.userMapData = { coords: [] };
    try {
        const response = await fetch(`${vue.$apiServerBaseURL}/usermap?uuid=${encodeURIComponent(uuid)}`);
        if (!response.ok) throw new Error(`HTTP ${response.status}`);
        state.userMapData = await response.json();
    } catch (error) {
        state.userMapData = { coords: [], error: true };
        console.log(`getUserMapData: error (${error})`);
    } finally {
        vue.userMapPending = false;
    }
}

async function getStatistics(vue) {
    const uuid = getUUID(vue);
    if (!uuid || vue.statisticsPending) return;
    vue.statisticsPending = true;
    const state = vue.$store.state;
    if (state.statistics.error) state.statistics = {};
    try {
        const response = await fetch(`${vue.$apiServerBaseURL}/statistics?uuid=${encodeURIComponent(uuid)}`);
        if (!response.ok) throw new Error(`HTTP ${response.status}`);
        state.statistics = await response.json();
    } catch (error) {
        state.statistics = { error: true };
        console.log(`getStatistics: error (${error})`);
    } finally {
        vue.statisticsPending = false;
    }
}

function getUUID(vue){
    if (vue.$route.query.uuid){
        return vue.$route.query.uuid;
    }

    if (vue.$store.state.telemetryData == '') {
        return '';
    }
    return JSON.parse(vue.$store.state.telemetryData).uuid
}

</script>

<style>
::-webkit-scrollbar {
    width: 20px;
}

/* Track */
::-webkit-scrollbar-track {
    background-color: transparent;
}

/* Handle */
::-webkit-scrollbar-thumb {
    background-color: #8c8c8c;
    border-radius: 20px;
    border: 6px solid transparent;
    background-clip: content-box;
}

/* Handle on hover */
::-webkit-scrollbar-thumb:hover {
    background-color: #a8a8a8;
}
</style>
<style scoped>
.message {
    color: orange;
    font-size: 20px;
}

.hostname {
    font-size: 14px;
    text-transform: uppercase;
    padding-right: 15px;
}

@media screen and (max-width: 600px) {
    .hostname {
        display: none;
    }
}
</style>
