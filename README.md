# PixelIt.WebUI

Creator and Test Area use the connected firmware's advertised animation frame and
pixel budgets. Older firmware falls back to 28 frames / 1,792 pixels; ESP32 builds
can advertise larger limits. Reconnects clear the previous device limits.
Demo mode advertises the ESP32 budgets from the companion firmware's
`include/AnimationLimits.h` and `include/ScreenLimits.h` for Creator, Test Area
and Gallery compatibility checks.
Saving icons to the Gallery database is disabled in demo mode.

This is the device WebUI for the awesome [PixelIt Project](https://github.com/pixelit-project/PixelIt).

## How to Develop?

1. **Clone the Repository**
   - Clone the project repository to your local machine:
     ```bash
     git clone https://github.com/pixelit-project/PixelIt.WebUI.git
     ```

2. **Navigate to the Project Directory**
   - Change into the project directory:
     ```bash
     cd PixelIt.WebUI
     ```

3. **Install Dependencies**
   - Install the necessary dependencies using `npm`:
     ```bash
     npm install
     ```

4. **Set Up Environment Variables**
   - Copy the example environment file to a new `.env.local` file:
     ```bash
     cp .env.local.example .env.local
     ```
   - On Windows, use:
     ```bash
     copy .env.local.example .env.local
     ```
   - Edit the `.env.local` file to suit your specific needs.

5. **Start the Development Server**
   - Run the following command to start the development server:
     ```bash
     npm run serve
     ```
   - On Windows, if applicable, use:
     ```bash
     npm run serve-win
     ```
   - The server will start on port `8080`. You can access it at `http://localhost:8080`.

## Firmware release downloads

The update page reuses `/api/Releases` data from PixelIt.API. Direct firmware
links require `fwdownloads` entries containing `fileName` (original asset name)
and `downloadURL` (browser download URL). Deploy the corresponding PixelIt.API
extension before this WebUI. With older API deployments or unknown hardware,
the page shows release notes instead of guessing a firmware URL or querying the
GitHub API directly. Full-upgrade images are excluded from OTA download selection.

On reconnect, the device WebUI compares the build ID of the open tab with the
ID in the index served by the device. When they differ, a Reload button appears
below the app bar. Deploy the production assets and embed their generated index
in the firmware together. Tabs opened with an older WebUI need one manual reload
to pick up this feature.

## Reporting gallery icons

The flag button in the gallery opens a report dialog. Users select a reason and may add details; details are
required for "Other reason". The combined reason and details (up to 1000 characters)
are sent to PixelIt.API's `POST /api/reports`; no login is required.
A moderator decides whether to hide the icon. Reports do not delete it immediately.
Deploy the API's moderation endpoints before this WebUI. Gallery reads and reports
use the configured `VUE_APP_API_SERVER` base URL. Reporting is disabled in demo mode.
No report requests are sent to the display and no background polling is added.

## Beta update searches

Options → Defaults → **Include beta releases in update searches** opts into
published prereleases for update hints and firmware downloads. Save the configuration
to apply it; the default is off. Requires firmware with `includePrereleases` support
and PixelIt.API with the `includePrereleases=true` release query. Older APIs keep
returning stable releases. No additional release polling is introduced.

## Gallery browsing and device compatibility

The stars on each icon show the community average. Select the star row to
edit the connected PixelIt device’s vote directly on the card. The API uses the 40-character device UUID from the WebSocket telemetry
preview and returns the community average and vote count. Telemetry uploads can
stay disabled. Offline and demo visitors can browse community ratings.
Under **Sort by**, choose **Rating (ascending)** or **Rating (descending)**.
Unrated icons sort as zero.
Deploy PixelIt.API with its icon ratings migration before publishing this WebUI.
Include the feature in the PixelIt.Docs Gallery guide with the stable release.

Use **Sort by** to order gallery results by name or numeric ID in either
direction. The default keeps the order supplied by the gallery service. Sorting
applies to all matching entries, including those below the current batch.
Include this control in the stable PixelIt.Docs Gallery guide when released.

The Gallery defaults to images and animations that fit the connected device's
advertised dimensions, frame and pixel budgets. **Also show images incompatible with this device** reveals the remaining entries with a centered status label and disabled Send button.
Labels distinguish incompatible content from invalid image data; hover for the
reason or expand the label with a click, tap or keyboard.
Cards show dimensions and actual frame counts. Offline browsing and previews remain
available; sending waits for a connected device and fresh system information.
Older firmware uses the conservative 28-frame / 1,792-pixel fallback.

Compatibility is checked again when sending, including pixel data and message size.
Frames are never trimmed automatically. Only small metadata is cached while browsing;
pixel arrays are parsed on send. No additional API requests or device polling are
introduced. This uses existing API records and firmware system information, so no
API schema change is required. Include the Gallery behavior in PixelIt.Docs when
this WebUI is released; its published user documentation currently targets stable releases.


Gallery details offer **Copy RGB565 data**, including the HTTP clipboard fallback.
Successful Creator uploads invalidate the browser Gallery cache; the next Gallery
visit fetches the current list once. Failed uploads preserve the cache and drawing.
Deploy the companion API cache-invalidation change to make new uploads visible
immediately rather than waiting for the API cache to expire. Include these controls
in the stable Gallery/Creator user guide when releasing the WebUI.

## MQTT sensor publishing (development firmware)

The MQTT options have separate controls for Matrix info and sensor readings.
Matrix info is sent via MQTT every 15 seconds by default (configurable from
10 to 86400 whole seconds); WebSocket status retains its own cadence.

By default, sensor readings are sent when they change. The thresholds are
0.5 in the configured temperature unit (°C/°F), 1 percentage point for humidity,
1 hPa for pressure, 5 kΩ for gas, 1 percentage point for battery and 5 lx for
illuminance. Firmware uses these defaults for missing settings and preserves
explicitly saved thresholds, including zero. **Use default thresholds** fills these
values into the Options draft for an existing device. Save the configuration
to apply them. A zero
threshold matches any actual change; a zero minimum interval adds no rate limit.

Enable sending **when readings change** or **periodically**. Turning on one
mode turns off the other. Periodic sending starts with a 60-second interval. Lux and the other sensor readings
track successful publications independently. The firmware evaluates the selected
mode at the existing sample cadence. Initial delivery for enabled modes and
forced MQTT messages (such as discovery) still work. WebSocket sensor updates
and automatic brightness use their existing sample cadence.

Intervals must be whole seconds. The WebUI shows previously saved combinations
of change and periodic sending until a new mode is selected. The firmware
continues to accept such combinations from existing clients, with the periodic
interval at least as long as the active minimum or legacy check interval.
Older firmware keeps the original settings or displays an upgrade hint when
it lacks sensor settings.

Run `node tests/sensor-publish.test.cjs` and `npm run build`. The matching WebUI
bundle must be published and embedded by the firmware pipeline before delivery.
ESP8266 timing and peak-memory validation on hardware remains required.


## Boot animation

Under Options → Defaults → **Boot animation**, select **Gradient letters**
(the default) or **Multicolor letters** (the original per-letter colors).
Enable **Boot-Screen active** to use the selected animation. Save the
configuration to apply the selection on restart. The selector appears on
firmware that reports a supported `bootScreenStyle` value.

## Startup WiFi screen

Options → Defaults → **Show WiFi screen during startup** controls the entire
connection screen (label and moving trail), including the hotspot notice. It is
independent of Bootscreen active and defaults to enabled. Save configuration to
apply it at the next startup. Requires firmware advertising the boolean
`wifiScreenAktiv`; older firmware shows an update hint instead of an editable
control. Deploy the matching production bundle before regenerating the firmware's
embedded index, so its hashed asset URLs exist on the WebUI host.


## Preview visibility

On firmware advertising `sysinfo.previewControl: true`, hidden pages pause their
own preview using `{ "preview": { "enabled": false } }`; visible pages resume with
`true` and receive the latest image. Controls, status and the physical display
remain active. Duplicate same-device sockets within one page share the newest
capable socket for previews; another device is independent. Older firmware keeps its existing behavior without receiving new
commands. An event-driven inline controller installs before the socket plugin;
there is no extra timer, pixel buffer or dependency. Reload existing tabs after
installing the matching firmware/index to activate visibility handling.

The standard production index inlines `public/preview-visibility.js`. For an
isolated device build retaining already-published app hashes, use
`node scripts/preview-compatible-index.cjs OLD_INDEX NEW_INDEX`, then generate the
firmware header through its `.github/webui.py`. This compatibility index changes
only the inline controller and preserves existing published script/style URLs;
it does not publish or substitute unreleased application assets.

## Sleep animation (development firmware)

Options → Defaults → **Sleep animation active** controls the zZz animation
when entering sleep mode. It defaults to enabled. Disable it and save the
configuration to turn off the display immediately when sleep is requested.
Wake behavior is unchanged. Requires the matching firmware with the persisted
Boolean `sleepScreenAktiv` setting; deploy the WebUI bundle with that firmware.
The switch uses the existing configuration save and adds no polling or requests.
Document the setting in external PixelIt.Docs with the stable firmware release.

## JSON Designer

Select **Edit JSON** to change the generated JSON or paste a screen payload or
WebSocket message.
Select **Apply JSON** to update the screen blocks and matrix preview, or
**Cancel** to return to the saved draft.

## Flow Gallery

Open **Flow Gallery** from the navigation to browse and export reusable screens
and manual PixelIt text alerts. A matching PixelIt.API provides the catalogue,
votes and moderation. Connect a PixelIt to check compatibility, vote or send a
screen. Use **Add screen or flow** to submit the current JSON Designer draft,
a supported JSON or YAML file, or paste the configuration from the clipboard
using the default source. For a supported native alert or action, the optional preview image field appears
after you paste the configuration or choose a file. It accepts PNG, JPEG or
WebP images up to 4 MB. The image is fitted to the 32 × 8 matrix. Universal and
native flows are published after validation.

To share an entire Node-RED flow or Home Assistant automation, select **Complete
flow** and paste its configuration or choose the export file. Optionally add a
PNG, JPEG or WebP image up to 4 MB or enter example PixelIt screen JSON. The
browser fits images to the 32 × 8 matrix and shows the preview immediately.
Select **Review flow**, check the public configuration, and confirm before publishing.
Import the downloaded file on
the matching platform and configure local device references, integrations, and
credentials there. Review downloaded code before importing it.

The **JSON** export is the screen payload for HTTP `POST /api/screen` or the
MQTT topic `<MasterTopic>/setScreen`. The separate **Open a copy in JSON Designer**
action keeps the configured hold for editing. Node-RED and Home Assistant flow
exports also keep the alert duration. Import the flow in Node-RED, or paste the
Home Assistant export into an action's YAML editor and select a PixelIt light. For a native Node-RED text alert, the exported Core node starts without
an IP address or UUID. The configured default Inject text is used in exports
to JSON Designer and Home Assistant.

Native Home Assistant flows are exported as YAML. Paste the full time automation into Home Assistant's automation editor and
replace `light.pixelit` with your own display. Contributions must include
top-level triggers and actions when submitting an automation. A standalone
`pixelit.set_screen` action can also be submitted and imported as an action.
