# EasyIot-Panel

Control EasyIot lights, switches, and other supported devices from a local
touchscreen. EasyIot-Panel runs on the Seeed Studio SenseCAP Indicator D1S, D1L,
and D1Pro with the GX display. Each panel keeps its own settings and controls
devices on the same Wi-Fi network.

| Home | My boards |
|:---:|:---:|
| <img src="docs/screenshots/home.png" width="300" alt="Home with nine controls and four local sensor readings"> | <img src="docs/screenshots/my-boards.png" width="300" alt="My boards with two saved controllers and their firmware versions"> |

*Previews rendered from the panel UI with sample devices and sensor readings.*

[Firmware releases](https://github.com/Hauzman/EasyIot-Panel/releases) ·
[Build and flash](#build) · [Hardware validation](#hardware-validation)

## Quick start

1. Connect the panel to Wi-Fi on the same local network as your EasyIot boards.
2. On **Home**, open the menu and tap **Add board**. Select a board, enter the
   login you use for its web interface, and tap **Connect**.
3. Pick the controls you want and tap **Save controls**. Use **Back** from
   **My boards** to return to **Home**.

<details>

<summary><h3>Panel setup and everyday use</h3></summary>

Use this guide once EasyIot-Panel firmware is installed on your SenseCAP
Indicator. Connect the panel and your EasyIot boards to the same local network.
For installation, see the [build and flash instructions](#build).

Have your Wi-Fi password and each board’s web interface login handy. The
screens below use sample networks and devices.

#### Connect the panel to Wi-Fi

1. On **Network setup**, tap **Scan networks**.
2. Select your network and tap **Use selected network**. For a hidden network,
   go back and choose **Enter manually**.
3. Enter the Wi-Fi password. Close the keyboard with its checkmark and tap
   **Connect**. **Home** opens when the panel joins the network.

<img src="docs/screenshots/available-networks.png" width="320" alt="Available Networks screen with a network selected above Use Selected Network">

If the screen shows **Phone Wi-Fi** and **Setup code**, you can set up Wi-Fi
from a phone. Join the displayed temporary network using the setup code.
If your phone reports that this network has no internet, stay connected to it
while you finish setup.
Open the setup page, or enter `http://192.168.4.1` in your browser if the page
doesn’t open automatically. Tap the search icon to pick your normal Wi-Fi
network, or type the network name. Enter its password and tap **Connect panel**.
Your phone may disconnect from the temporary network when the panel joins Wi-Fi.

On restart the boot bar shows the saved Wi-Fi connection progressing. It opens
**Home** once connected, or **Wi-Fi setup** if the connection needs attention.

To switch networks later, open **Menu → Settings → Wi-Fi → Scan networks**.
From the password screen, tap **Back** to pick another result from the same scan.
**Forget this network** removes the saved password for the connection you confirm.

#### Add a board and choose controls

1. From **Home**, open **Menu → Add board** and tap the board when it appears.
   A lime arrow on its icon means a board firmware update is available.

   <img src="docs/screenshots/add-board.png" width="320" alt="Discovered board with a lime firmware update arrow beside its name">

2. Enter the username and password you use to open that board’s web interface
   in a browser. Tap **Connect**.

   <img src="docs/screenshots/board-login.png" width="320" alt="Board login screen with empty local device username and password fields">

3. Tick the controls and supported sensors you want on **Home**, then tap
   **Save controls**. Each Wi-Fi profile has space for up to nine controls.
   On boards with more than nine choices, use the range above the list to reach
   later controls. Your selections carry over when you switch ranges.
   When there are more choices than slots, **Fill available slots** keeps
   everything you already checked and fills the remaining slots in list order.

   <img src="docs/screenshots/choose-controls.png" width="320" alt="Choose Controls screen with two controls checked above Save Controls">

4. The panel returns to **My boards**. Press **Back** to return to **Home** or
   use **Add board** again to set up another board.

If a board is missing, tap **Rescan**. Saved boards are listed under **My boards**.
For a board you can reach in a browser but can’t discover, use **Add board →
Add by address**. Type the IP on the number pad, or tap **Use letters** for a
hostname. Leave the HTTP port at `80` unless the board uses another port.
Tap **Continue** to enter the board’s web interface login. **Back** lets you
correct the address or port without retyping both.

<img src="docs/screenshots/add-by-address.png" width="300" alt="Board address and HTTP port above the touch number pad">

#### Use and manage Home

- **Operate a device.** Tap its control once. The tile shows the last confirmed
  state until the board reports the result. Supported sensor tiles show readings.
- **View temperature history.** Tap a board’s temperature tile or the temperature
  reading in **Environment** to open its graph. It holds the latest 32 samples
  since startup. A gap marks an interrupted sensor connection. Tap Back to
  return to your Home layout.

  <img src="docs/screenshots/temperature-history.png" width="280" alt="Panel temperature graph showing sample readings and a gap after a sensor disconnect">

- **Rearrange controls.** Open **Menu → Arrange controls**, drag a tile to a
  numbered slot, and tap **Save**. The lime outline follows the slot under your
  finger. Dropping on an occupied slot swaps those two tiles. Release outside
  the grid to cancel a drag.

  <img src="docs/screenshots/arrange-controls.png" width="280" alt="Moving Outlet from position 6 over the highlighted position 5">

- **Manage a saved board.** Open **My boards** and tap its name to see its Home
  controls, device ID, firmware and local address. A new scan refreshes the open
  board’s name and address. **Last address** is the most recently seen endpoint. Tap **Choose controls** to edit
  the selection. **Clear Home selection** keeps the saved login. **Remove from
  panel** also deletes the board’s saved login. Both removal actions ask for confirmation.

- **Update a board.** In **My boards**, open the board with a lime arrow. Tap
  **Update board**, check the board name and both versions, then confirm. The
  board downloads its firmware and may go offline while it restarts. Keep it
  powered. You can leave this screen and return to check its status. The panel
  shows **Firmware updated** once that board reports the expected version. In
  **My boards**, the installed version changes and the lime arrow disappears.
  If you see **Update not confirmed**, check the installed version before retrying.

  <img src="docs/screenshots/board-details.png" width="280" alt="Board details with the Update board button"> <img src="docs/screenshots/board-update-confirmation.png" width="280" alt="Panel confirmation dialog showing Workshop controller, installed firmware 9.248, available firmware 9.249, and Cancel and Update buttons">

- **Update several boards.** Open **My boards → Check all boards** to review
  the installed and available versions. Tap **Update all (N)** once to
  confirm the listed updates. You can leave the screen while the boards update.
  If a board’s offer changes, the panel skips it. If an installation cannot
  be confirmed, the panel stops the queue. Return to **Check all boards** to
  see the results, then tap **Check again** to review what remains.

  <img src="docs/screenshots/board-updates.png" width="320" alt="Board updates review showing two available updates, one up-to-date board, one offline board, and the Update all (2) button">

- **Adjust the display.** Tap the sun or moon on **Home** to switch themes. Use
  **Settings → Display & menus** to choose when the screen turns off. On the same
  page, **Return to Home after** can close idle menus after 5, 15, or 30 seconds.
  It defaults to **Off**. Wi-Fi, Time, Display & menus, and the board lists
  use the same timer. Touching the screen starts the countdown again.
  **Arrange controls** and sensor graphs stay open until you leave. Setup,
  open pickers, unsaved edits, confirmations, and updates in progress stay open too.
  Tap **Save settings** to keep both timers after a restart.
  Open **Settings → Time** to see the panel clock and its saved time zone.
  Choose a new zone and tap **Save time zone** to apply it.

  <img src="docs/screenshots/settings.png" width="270" alt="All seven Settings rows on the panel, including Display and menus, Time, and Diagnostics"> <img src="docs/screenshots/time.png" width="270" alt="Time settings showing the current clock, saved time zone, time zone picker, and Save time zone">

#### If something goes wrong

| What you see | What to check |
| --- | --- |
| No boards found | Check that the panel is online and the board’s web interface opens from the same local network. Try **Rescan** or **Add by address**. |
| Authentication failed | Check the local board username and password by signing in to its web interface. |
| A control shows **Timed out** | The panel is waiting for its board. The tile stays in its saved slot with touch disabled. A recovered session makes it available again. |
| A saved board is missing | Tap **Show offline boards** in **My boards**. When the panel reconnects to a saved Wi-Fi network, it loads that network’s Home layout. |
| A control is reconnecting or unavailable | Check that the board is powered and reachable. Open **Settings → Diagnostics** to see the last reported issue. Readings refresh every three seconds while the page is open. |

</details>

## Current scope

The firmware has a native 480×480 LVGL shell for Dashboard, Devices, manual
hostname/IP entry, local-board login, Wi-Fi, and Settings. It discovers
`_bhonofre._tcp` devices, negotiates local HTTP Digest authentication, parses
`GET /config`, displays up to nine selected actuators or verified climate sensors
per Wi-Fi profile across eight bounded device sessions, and follows actual state
over SSE. Up to four locations retain independent selection and ordering; legacy
global selections move only after their board authenticates on the current LAN.
Networks using the same SSID intentionally share one profile. Commands retain the last confirmed
state until the device confirms the result. Wi-Fi and device-session failures are
shown separately. Because current EasyIot SSE packets carry state but no renamed
metadata, one active device is refreshed from authenticated `/config` every 15
seconds in round-robin order; unchanged snapshots do not redraw the UI.
Selected tiles also retain bounded credential-free presentation metadata. After a
restart they can appear immediately as disabled `Offline` cards while saved local
sessions reconnect; authenticated `/config` remains authoritative and replaces the
cached name/type/state. Older identity-only dashboard records migrate without
inventing a visible name.
Saved-board rows distinguish numeric `IP` endpoints from `Hostname` endpoints.
They show current mDNS firmware when discovered and otherwise show the last mDNS
firmware observed during a successful authenticated identity check; older records
truthfully remain `FW unknown` until they reconnect.
Rows in **My boards** show connection issues beside the board name. Tap a row
to open its details. **Add board** shows scan progress,
failure, or the new boards found on the current Wi-Fi network. Live state
continues to update while either list is open.
In **Add board**, the lime up-arrow can appear before you save a board. Some boards
advertise only their chip family. For those, the arrow appears once every supported
firmware variant for that family has a newer release. Tap the row to continue setup.
In **My boards**, a lime up-arrow on a board icon means a newer
release is available for that board’s verified firmware variant. Tap the row
to see both versions. The panel checks release availability over the internet
using its synchronized clock. After you confirm, it asks that board to run its
own updater. The panel checks the version through the board’s local API when it
reconnects.
On a panel with the two-slot updater, a green **FW.** label with a download
arrow means a newer panel update is available. Tap it to compare **Installed firmware**
with **Available firmware** (or **Test firmware**). Tap **Update** and confirm the
version. Keep the panel powered while the bar fills. After the
restart, tap **FW.** again to check the installed build. A panel with the
original factory partition layout needs a USB migration before it can install
over Wi-Fi. The signed `.ota` file is for the panel updater only.

**If a panel update fails:** An interrupted download leaves the installed
firmware selected. Once Wi-Fi is back, open **FW.** and tap **Update** to retry.
If the new firmware restarts before it passes its first-boot checks, the
bootloader selects the previous working slot when available. Open **FW.** to
check the version that actually started, then check your saved boards on Home.
Once a build passes those checks, later restarts keep that build.

Settings provides persisted Dark and Light appearance modes. The verified dark
palette remains the default, and a theme is applied only after its local NVS save
succeeds.

Earlier builds exercised display, touch, Wi-Fi, discovery, dashboard controls,
and SSE on physical D1L and D1Pro panels. The current shared build boots and
connects to Wi-Fi on the D1S. It showed all four local readings, reflected an
external control change made while My boards was open, and restored two boards
with four controls after a restart. D1S-originated commands still need a
hardware check. The D1L
needs a retest on the shared build. The D1Pro retest is deferred until a
working touchscreen is available.

## Architecture

- `main/` is a minimal ESP-IDF entry point.
- `components/panel_controller/` owns application orchestration and task wiring.
- `components/panel_ui/` contains LVGL views, shared widgets, theme tokens, and
  host-tested layout/state policy. Dashboard navigation is a focused four-route
  drawer; Wi-Fi and Diagnostics live under Settings. UI code never performs
  network requests.
- `components/easyiot_discovery/`, `easyiot_protocol/`, and `easyiot_session/`
  own bounded mDNS, JSON/SSE parsing, HTTP Digest, command confirmation, and live
  session recovery.
- `components/panel_storage/` owns versioned local registries; credential-bearing
  structures are never exposed to UI modules. Dashboard schema-6 records use a
  dedicated 64 KiB NVS partition, isolating dashboard capacity and recovery from
  Wi-Fi and board credentials in default NVS.
- `components/panel_environment/` owns the bounded streaming COBS parser and the
  SenseCAP ESP32-to-RP2040 UART sensor link. The dashboard hides the strip
  until it receives a valid reading and shows only observed sensor channels.
- `components/panel_wifi/` and `panel_platform/` isolate Wi-Fi policy and the
  official Seeed display/touch BSP integration.
- `components/panel_portal/` owns the bounded temporary WPA2 phone-setup HTTP,
  form-decoding, and wildcard-DNS path. Earlier D1Pro testing verified successful
  setup and reconnect after reboot. See [TODO](TODO.md) for the remaining portal
  checks.

The ESP32 reads local sensors through Seeed's UART2/COBS interface. D1Pro and
D1S testing showed temperature, humidity, CO₂, and TVOC. A D1L with an attached
sensor reported temperature and humidity. The normal flash workflow targets
the ESP32-S3 only.

## Visual language

The 480×480 LVGL interface takes its visual cues from the Onofre phone app.
Dark mode uses a pure black background, rounded charcoal cards, and a lime accent. **Home**
fits nine fixed control positions above the local environment strip. Control
cards show the confirmed **On** or **Off** state, and the board screen has
**My boards** and **Add board** tabs. The persisted light theme uses the same
layout and status meanings.

The panel uses LVGL’s built-in Montserrat fonts and draws its controls and
icons locally.

## Requirements

- SenseCAP Indicator D1S, D1L, or D1Pro with the GX display configuration
- ESP-IDF 5.1.1 (the validated baseline)
- Git submodules initialized

## Build

The shared build uses Seeed's `D1/D1S` board profile for the common display and
touch hardware. That profile skips LoRa initialization. If an existing local
`sdkconfig` still selects the old profile, run `make menuconfig` and select
**Board Configuration → Select LCD Board → SenseCAP Indicator D1/D1S**.

The easiest local commands are:

```sh
make help
make setup-python
make build
make test
make metadata
make check
make flash-panel
make flash-d1pro
make monitor-d1pro
```

VS Code exposes the same actions through **Terminal → Run Task**, with
`EasyIot Panel: Build` as the default build task. Local ESP-IDF and serial-port
paths live in the Git-ignored `panel.local.mk`; use `panel.local.mk.example` when
setting up another Mac. Flash and monitor targets reject `/dev/cu.usbmodem*`
because those are the SenseCAP RP2040 interfaces, not the panel ESP32-S3.
The recommended Task Buttons extension also adds **Flash Panel**,
**Flash + Monitor**, and **Monitor** controls to the VS Code status bar. These
buttons call the guarded project tasks and do not store a USB path. If they do
not appear immediately after installation, run `Developer: Reload Window` once.
`Flash Panel` and `Flash + Monitor` safely stop a previous EasyIot-Panel
monitor that owns the selected port before flashing. They never terminate an
unrelated serial program; an unrelated owner produces an explicit busy-port
error instead. The standalone `Monitor` action reports an already-running
project monitor rather than replacing it.
`make flash-panel`, `make monitor-panel`, and `make flash-monitor-panel` avoid
stale macOS port names: they use the only connected `/dev/cu.usbserial-*` port
automatically or show a numbered selector when a hub exposes several. The
selector never lists an RP2040 `/dev/cu.usbmodem*` interface and generic flashing
uses a conservative 115200 baud across the panel models. Named D1Pro/D1L tasks
remain available for stable bench wiring.

For an installed EasyIot panel, the Flash buttons and named Make targets inspect
the partition table on the selected ESP32-S3. On the recognized factory layout
they update the application in place. On the recognized two-slot layout they
check the confirmed recovery image, write and verify the other slot, then select
it for first-boot validation. An identical active image keeps both slots intact.
Wi-Fi, saved boards, dashboard storage and the bootloader stay in place.
The tool keeps the last verified application in the local build directory.
When the panel’s checksum of the complete application matches a local image, the
check finishes without a full USB readback. Otherwise the task displays
readback progress. If a block arrives incomplete, the tool discards it,
reopens the selected USB port, verifies the same panel and boot metadata,
and retries that block. It allows up to three attempts per block and 16
restarts per session. A disconnect or exhausted retry budget stops the flash.
The complete recovery image must pass SHA-256 verification before writing.
An unknown or blank layout requires a separate first-install or recovery procedure.

The workspace routes VS Code CMake Tools through `tools/run_cmake.sh`, which
loads the pinned ESP-IDF environment from the Git-ignored `panel.local.mk`.
Therefore both the CMake Tools Build control and `Cmd+Shift+B` are supported.
For USB updates use **Flash Panel** or **Flash + Monitor**. Raw ESP-IDF Flash
and merged USB images bypass the layout check. Build, Test, and Check run
without a connected panel.

The equivalent raw ESP-IDF commands remain:

```sh
git submodule update --init --recursive
idf.py set-target esp32s3
idf.py build
```

Do not add credentials to source files or `sdkconfig.defaults`.

`make metadata` checks that the milestone version in `version.txt`, `TODO.md`,
and the latest released changelog heading agree. Local firmware follows the
Wire Cutter-style `v<version>+<Git commit count>` build identity without adding
a Debug/Release channel; source-tree
cleanliness is reported separately. `make check` runs this guard,
all host tests, and the full ESP-IDF firmware build without flashing hardware.
Build, test, and flash tasks print the Onofre project summary once per invocation,
followed by short stage headings. They retain the full ESP-IDF/Ninja output.
Successful builds finish with the exact binary size,
partition headroom, SHA-256, and an explicit reminder that RP2040 firmware is
unchanged. The Makefile deliberately starts ESP-IDF with the native Apple Silicon
Homebrew tool path, avoiding accidental Intel/Rosetta tools in `/usr/local/bin`.
On a new Apple Silicon setup, configure `IDF_PATH` and `IDF_PYTHON_ENV_PATH` in
`panel.local.mk`, then run `make setup-python` once. This creates a separate native
environment without replacing an Intel environment used by another project.

`make source-check` runs the fast repository guard used by `make metadata`: it
checks Python syntax, unresolved merge markers, whitespace, local-only agent
memory isolation, the default-off verbose setting, and firmware log arguments
that could expose credentials or private network/device identity. VS Code also
provides Menuconfig and combined Flash + Monitor tasks for both panel models.

Optional serial actuator tracing is part of the normal firmware, not a separate
debug environment. Open `make menuconfig` (or the VS Code Menuconfig task), then
select **EasyIot-Panel → Enable verbose redacted diagnostics**. It remains off by
default. When enabled, the serial monitor reports only confirmed dashboard
actuator name/state/family and whether confirmation came from SSE or a fresh
`/config`. The current local API does not include the actor that caused an SSE
change, so the firmware explicitly reports origin as unavailable instead of
guessing Alexa, app, WebUI, or panel. Build and export summaries record whether
verbose tracing was enabled.

Every successful normal `make build` or VS Code CMake **Build** refreshes the
versioned, dated artifacts in the separate Git-ignored `release/firmware/`
directory. Configure probes, partial targets, failed builds, and alternate build
directories do not replace those artifacts. Normal output names intentionally
follow the EasyIot convention—`ONOFRE_EASYIOT_PANEL_<version>_<date>.bin` for the
single complete image—and have no `TEST` or `_full` label. To run the complete
metadata and host test gate and create an explicitly labelled technical test
export, use:

```sh
make export-test
make verify-test-export
```

`export-test` accepts a modified development tree and creates a dated application
image (flash at `0x10000`) plus a complete image (flash at `0x0`) under the
Git-ignored `release/test/` directory. Each export includes `BUILD_INFO.txt` and
`SHA256SUMS.txt`. `make export-candidate` uses the same verified build path but
fails unless the Git working tree is clean; candidate output goes to
`release/candidate/`. Both commands reject a binary whose embedded
`<milestone>+<commit count>` identity differs from the source. The complete image
contains the ESP32-S3 bootloader, partition table, and application only; it does
not contain or modify RP2040 firmware.

On the original factory partition layout, use **Flash Panel** or **Flash + Monitor** to update a configured panel. These
tasks write the firmware regions separately. The merged image is for a fresh
ESP32-S3 installation. Writing it at `0x0` also overwrites default NVS, which
holds saved Wi-Fi and local board credentials.

### Publishing a panel update

Build the release commit and run the project's checks. Package the application
with the matching publisher key on the signing machine:

```sh
python3 tools/sign_panel_update.py build/easyiot_panel.bin release/ota --key "/path/to/panel-signing.pem"
```

Attach the resulting `.ota` file to the GitHub release tagged `vX.Y.Z` for that
build. The package contains the app, its version, size, SHA-256, and a P-256
signature. The installer writes the inactive slot and checks the package and
embedded application identity before switching slots. Keep a secure backup of
the private key outside the repository. The public verification key ships in
the panel. To change the release feed for a future build, set
`EASYIOT_PANEL_RELEASE_FEED` in menuconfig. It accepts a trusted HTTPS endpoint
serving the GitHub release list format.

The Seeed SDK is pinned as a Git submodule at v1.1.0 commit
`77edb8d2b9a92fc67965c1b2d4a838f0d09a1800`. Optional LoRaWAN radio-stack
components are excluded because gate A does not use them. Several included
Seeed components contain fixed-width integer format warnings, so the root
CMake file makes `-Wno-error=format` apply only to Seeed-owned targets. Project
components retain ESP-IDF's standard warning policy.

## Hardware validation

After a clean build, use the guarded task to select the panel's ESP32-S3 port:

```sh
make flash-monitor-panel
```

After [connecting Wi-Fi and adding a board](#quick-start), check local
readings on **Home**, test a control from the panel and from the board WebUI,
then restart once to confirm Wi-Fi and control recovery. See which checks have
passed on each model. [Hardware checklist](TODO.md#current-hardware-checks)

Host-test the platform-independent Wi-Fi policy and EasyIot parser after
exporting the ESP-IDF 5.1.x environment so `IDF_PATH` is available:

```sh
/opt/homebrew/bin/cmake -S tests/host -B /tmp/easyiot-panel-host-tests -G Ninja \
  -DCMAKE_MAKE_PROGRAM=/opt/homebrew/bin/ninja
/opt/homebrew/bin/cmake --build /tmp/easyiot-panel-host-tests
/opt/homebrew/bin/ctest --test-dir /tmp/easyiot-panel-host-tests --output-on-failure
```
