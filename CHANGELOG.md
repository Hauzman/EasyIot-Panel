# Changelog

All notable, tested changes to EasyIot-Panel are documented here.

Versions represent coherent checkpoints or milestones, not individual edits.
Entries under `Unreleased` may build successfully but are not considered hardware
validated until the relevant acceptance gate is recorded.

## Unreleased

No changes yet.

## [0.2.0] - 2026-08-25

### Added

- Added selectable read-only dashboard tiles for the verified EasyIot climate
  drivers DHT11/21/22, SHT4X, and DS18B20. The panel identifies them only from
  authenticated `SENSOR`/`CLIMATE` metadata, parses bounded temperature/humidity
  JSON from stable-ID SSE events, starts at `Waiting for data`, and never routes
  sensor taps through actuator control. Unknown sensor drivers fail closed.

- Preserved scarce ESP32-S3 internal RAM under multi-device reconnect load by
  placing the long-lived EasyIot HTTP, metadata, and eight SSE task stacks in the
  D1's PSRAM through ESP-IDF's capability-aware task API. Task control blocks stay
  internal, and a 64 KiB internal reserve protects Wi-Fi/LwIP, mDNS, DMA, and
  touch-controller I2C allocations. Credential-free startup diagnostics now
  report internal free/largest blocks separately from PSRAM.

- Corrected D1Pro environment freshness to track temperature, humidity, CO2, and
  tVOC independently. Seeed's RP2040 firmware stops external AHT20 temperature and
  humidity packets after a read failure while internal sensor packets continue;
  those continuing packets can no longer keep disconnected AHT20 values falsely
  live. Expired measurements render as unavailable while unaffected measurements
  remain live, with host coverage for independent expiry and recovery. Physical
  D1Pro testing confirms hot-unplug changes temperature/humidity to `--` and
  `STALE` while CO2/tVOC remain live, and hot-replug restores `LOCAL` without a
  panel restart.

- Added bounded background synchronization for feature-name and configuration
  changes that current EasyIot SSE packets cannot carry. The existing authenticated
  HTTP worker refreshes one active device every 15 seconds in round-robin order,
  compares the bounded parsed model, and publishes only changed snapshots. With
  eight devices, each is checked at most about every two minutes; SSE remains the
  normal live-state channel.
- Added a non-navigating dashboard refresh path so background metadata updates can
  replace names by hardware ID plus stable feature ID without pulling the user out
  of Settings, Devices, or feature selection. Unchanged snapshots cause no redraw.
- Added a compact D1Pro environment strip for local temperature, humidity, CO2,
  and tVOC. A bounded streaming COBS parser handles split and concatenated UART
  frames, validates packet types, finite values, and plausible ranges, and marks
  the strip stale after a 15-second data interruption. The strip stays hidden
  until all four D1Pro measurement types arrive, preserving fail-closed behavior
  on D1L despite Seeed exposing no verified runtime model identifier.
- Added the official Seeed ESP32-to-RP2040 UART2 sensor transport without changing
  RP2040 firmware. The ESP32 sends the documented power command and the standalone
  Seeed example's sensor-frame acknowledgement; a conflicting Seeed basis example
  omits that acknowledgement, so physical D1Pro compatibility remains a hardware
  gate. Host tests cover all four measurements, byte-split and concatenated input,
  malformed/unknown/out-of-range frames, and oversized-frame recovery.
- Made startup Wi-Fi-aware: saved credentials now reconnect while the Onofre
  splash remains visible, successful `GOT_IP` goes directly to Devices/Dashboard,
  and missing/rejected credentials open setup after the readable minimum hold.
  A 15-second bound exposes Wi-Fi settings during prolonged reconnects instead of
  leaving the panel trapped behind a completed splash.
- Changed both panel monitor commands to use ESP-IDF's `--no-reset` mode. Opening
  a serial monitor no longer creates an extra splash/reboot cycle that can be
  mistaken for a firmware crash; flashing still performs its required hard reset.
- Made CMake track Git `HEAD` and its active branch reference so an incremental
  build automatically regenerates the embedded `+XX` identity after a commit.
  The binary-version verification remains the final fail-closed guard.
- Split the remaining Devices, manual endpoint, local-board login, and dashboard
  feature-selection rendering into focused LVGL view modules. The central adapter
  retains bounded navigation, stable-ID selection, and session/state routing.
- Added redacted device-management summaries that distinguish `DISCOVERED`,
  locally `SAVED`, and `N ON DASHBOARD`. The UI deliberately does not claim that
  a locally saved board is adopted to an Onofre account.
- Added host coverage for saved/dashboard device-summary policy, including unknown
  devices and a fail-closed corrupt-registry case. All ten host suites pass.
- Fixed a hardware-caught `ui_events` stack overflow during saved-session restore:
  the task now owns its multi-kilobyte registry snapshots in bounded static scratch
  storage instead of placing them on its 4 KiB stack.
- Fixed a hardware-caught null dereference when selecting a discovered board after
  the UI split. The local-login view now returns its header-badge handle to the
  adapter, and session rendering treats the badge as optional. Selecting `fwtest`
  and saving it to the dashboard completed on D1Pro without a panic or reboot.
- Added one bounded automatic mDNS retry when a scan yields no accepted devices.
  Discovery still runs outside LVGL, stops immediately after a successful result,
  and does not turn saved devices into false discovery results.
- Kept locally saved boards visible when a completed mDNS scan misses them. These
  rows are explicitly marked `NOT DISCOVERED`, show only the last saved local
  endpoint, and may retry that endpoint with stored local credentials. A redacted
  storage view prevents usernames and passwords from crossing into the UI model.
- Classified successful-HTTP `/config` bodies as empty, JSON-object, or non-JSON
  before parsing. Errors remain explicit without logging response bodies or
  credentials; malformed JSON is still reported separately by the strict parser.

- Added Wire Cutter-style Git build identity without inventing a Debug/Release
  environment: milestone `v0.1.2` builds as `v0.1.2+3` at the current local
  checkpoint. The splash and Diagnostics receive the embedded ESP-IDF version.
  Terminal reporting verifies that version directly from the binary before it
  reports size, build date, full path, and SHA-256.
- Expanded the safe build summary with active local features, bounded device/tile
  capacity, persistence, and explicitly unavailable Cloud, OTA, D1Pro-sensor, and
  RP2040-change paths. The supplied `usbmodem*` loop remains rejected because it
  targets the SenseCAP RP2040 rather than the application ESP32-S3.
- Extracted dashboard LVGL construction, tile styling, health presentation, and
  enabled-state rendering into `panel_dashboard_view`; the central UI adapter
  retains composite identities, confirmed state, and session-event routing.
- Added a dedicated application-controller component so `main/app_main.cpp` is now
  a six-line ESP-IDF composition entry point. Shared widgets, startup, Settings,
  and credential-safe Diagnostics are separate UI modules rather than duplicated
  screen code.
- Added a pure dashboard-registry update model with a tenth host regression suite.
  It proves composite identity, same-stable-ID isolation across boards, explicit
  empty selections, duplicate rejection, replacement semantics, and global capacity.
- Added `make metadata` and a matching VS Code task to reject milestone-version
  drift between CMake, TODO, and the latest released changelog heading.
- Added credential-safe terminal summaries for build, test, metadata, size, flash,
  and monitor workflows. Successful builds report the exact image size, partition
  headroom, SHA-256, hardware target, and unchanged RP2040 boundary.
- Added a native Apple Silicon ESP-IDF runner plus `make setup-python`, preventing
  Intel Homebrew/Python tools from producing misleading Rosetta `libxcrun` and
  unsupported-OpenOCD warnings in VS Code tasks.

- Added a bounded eight-device local session manager. HTTP authentication/config and
  commands remain serialized through one worker, while each active device owns an
  independent SSE reconnect task and cached configuration. All events and commands
  now use the composite hardware-ID plus stable-feature-ID identity, preventing two
  boards with the same stable ID from updating or controlling each other.
- Added an authenticated per-device dashboard-control selector with individual
  checkboxes and a nine-tile global capacity. Selections are stored in a separate
  versioned NVS namespace, saved endpoints and local credentials are retained by
  authenticated hardware ID, and selected sessions restore automatically after
  panel Wi-Fi reconnects. Empty selections remain a deliberate saved choice.
- Added a credential-safe Diagnostics screen with firmware, uptime, free heap,
  active/saved device counts, dashboard count, and developer-mode state. Optional
  verbose diagnostics are controlled by the ESP-IDF menuconfig option
  `EASYIOT_PANEL_VERBOSE_DIAGNOSTICS`, disabled by default.
- Added host regression coverage proving dashboard routing requires both hardware
  ID and stable ID; identical stable IDs on different boards do not match.

- Added a shared 480x480 UI shell for Dashboard, Devices, manual device entry,
  local-device login, Wi-Fi, and Settings. Every screen now uses centralized
  WebUI-derived palette tokens, typography roles, surfaces, fields, buttons,
  status badges, header geometry, and touch feedback.
- Added a manual hostname/IPv4 and HTTP-port flow for cases where mDNS discovery
  fails. Host and port input are bounded and validated before the existing local
  authentication flow begins; authenticated `/config` remains the identity check.
- Added a separate truthful dashboard session badge (`LIVE`, `CONNECTING`,
  `RECONNECTING`, `CHANGING`, `UNCONFIRMED`, `AUTH FAILED`, `OFFLINE`, or stream
  error) alongside the independent Wi-Fi badge.
- Added safe one-command Make and VS Code tasks for host tests, ESP-IDF builds,
  size reporting, D1Pro/D1L flashing, and monitoring. Local paths and explicit
  ESP32 ports live in a Git-ignored file; flash/monitor targets reject RP2040
  `/dev/cu.usbmodem*` interfaces.
- Added a protocol regression fixture proving that four returned `GARDEN_VALVE`
  actuators are independently recognized as supported binary controls.
- Added a concise credential-safe CMake configuration summary covering project
  version, ESP32 target, supported panel family, local-only transports, credential
  storage protection status, and the unchanged RP2040 boundary.
- Added a bounded versioned NVS registry for credentials from up to eight local
  EasyIot boards. Credentials are saved only after authenticated `/config` succeeds,
  keyed by authenticated hardware ID, and reused automatically when that board is
  selected again. Passwords remain masked and are never included in project logs.
- Added an application-level Onofre startup screen modeled on the Wire Cutter
  reference: enlarged official logo, compiled firmware version, stage text, and a
  progress bar driven only by completed display, network-service, discovery, and
  device-session initialization. The standard ESP-IDF bootloader remains unchanged.
- Added a host-tested startup-stage policy with monotonic, truthful percentages and
  a fail-closed unknown-stage result.
- Hold the truthful completed startup state for 900 ms so the logo, version, and
  `Ready` state remain legible without simulating extra progress.
- Added the approved official OnOfre logo as a project-local 121x33 LVGL image
  generated from the existing EasyIot screenshot asset. The EasyIot firmware
  repository remains read-only.
- Added a bounded dashboard model and host tests. One active EasyIot device can
  now contribute up to nine supported 0/100 controls in stable source order; each
  tile retains its own stable ID, confirmed state, status label, and LVGL handles.
- Added a 480x480 Settings screen with working routes to local-device management
  and Wi-Fi setup, a reliable return path to the dashboard, truthful shared
  D1L/D1Pro target information, and an explicit non-interactive appearance row
  until light theme support is implemented.
- Added consistent OnOfre branding and dashboard-return navigation to Wi-Fi,
  discovery, and local-device login screens.
- Added the first 480×480 local-device discovery screen. It starts discovery only
  after Wi-Fi is online, shows bounded mDNS results in a scrollable list, and
  provides a rescan action.
- Added a separate discovery-event consumer so mDNS queries and result processing
  never block the LVGL UI thread.
- Added selectable device rows and a local board-login screen with masked password
  input, explicit Back navigation, and wording that distinguishes board API
  credentials from the mobile account.
- Added a bounded one-request HTTP Digest worker for authenticated `GET /config`,
  including a 5-second timeout, 32 KiB response cap, strict parsing, advertised-vs-
  authenticated identity checking, and prompt credential-buffer clearing.
- Added explicit authenticating, connected, authentication-failed, busy, offline,
  HTTP/protocol-error, oversized-response, and identity-mismatch states.
- Added host tests for HTTP status mapping and safe hostname/IP validation.
- Added a WebUI-style one-actuator card keyed by stable ID, with confirmed ON/OFF,
  pending, and unconfirmed states.
- Added bounded actuator command handling on the session worker. It allows one
  command in flight, sends state as 0 or 100, and performs a fresh authenticated
  `/config` read after HTTP success before accepting the requested state as actual.
- Added host tests for command input validation and truthful matching,
  contradictory, and missing-state reconciliation.
- Added a bounded incremental SSE parser and dedicated live-update task with
  exponential reconnect backoff and jitter. Parser tests cover arbitrary chunks,
  CRLF/LF, heartbeats, multiline data, persistent event IDs, and oversized input.
- Added the discovered IPv4 address to the device list, login screen, and actuator
  screen for convenient access to the board WebUI. IP remains display metadata;
  hardware ID and feature stable ID remain the internal identities.

### Changed

- Replaced the dashboard Settings shortcut with a compact mobile-style navigation
  drawer for Dashboard, Add board, dashboard-board management, Wi-Fi, Settings,
  and Diagnostics. Workflows still open full-screen so the 480x480 control grid
  is never compressed behind a permanent sidebar.
- Split Devices into `ADD BOARD` and `DASHBOARD` views. Discovery now reports only
  current mDNS evidence, while saved-board management gives authenticated session
  state precedence over mDNS: a board with a working local session is `LIVE` even
  when the last scan missed its advertisement. Status badges and remove actions
  use separate fixed columns and no longer overlap.
- Removed the redundant healthy `LIVE` badge and the oversized `CHECK DEVICE`
  warning from the dashboard header. Normal operation and transient SSE recovery
  stay visually quiet: connecting/reconnecting tiles retain their last confirmed
  `Turn on/off` action and carry only a small amber refresh icon. Authentication,
  offline, protocol, and unconfirmed-command failures remain explicit, while exact
  per-board reconnect state remains available in Dashboard boards and Diagnostics.
- Compacted the dashboard into one 58-pixel header and moved the fixed 3x3 grid
  directly below it, leaving the lower display area available for a future D1Pro
  environment strip. The header now includes a truthful 24-hour clock: it shows
  `--:--` until local time has actually been supplied and never depends on public
  NTP or internet access.
- Expanded the fixed dashboard from six to nine controls in a 3x3 grid without
  auto-scaling the accepted 148x88 touch cards. The versioned dashboard registry
  migrates the previous six-slot schema, capacity decisions use the authoritative
  persisted selection, and a failed/busy save no longer creates a control that
  merely looks saved in RAM.
- Kept Dashboard navigation available when selections exist but their device
  sessions have not produced renderable feature models. Devices now provides a
  dedicated remove-from-dashboard action that frees every selection for one board
  without deleting its saved endpoint or local credentials, and status/row actions
  no longer overlap.
- Reused an already-active authenticated device session when its saved Devices row
  is selected, opening feature selection without another credential exchange.
  Removing all dashboard controls or leaving a newly inspected zero-selection board
  now releases its HTTP/SSE session slot, preventing invisible historical sessions
  from permanently exhausting the bounded runtime capacity.
- Refined the physical-panel header from the supplied D1Pro photograph: the
  menu is now the leading action, the official logo has a consistent safe inset,
  and the WebUI-style divider, Wi-Fi state, and top-right clock share one aligned
  row without the former wrapped warning badge.
- Refined the complete 480x480 UI shell around a stronger shared visual rhythm:
  the official Onofre header now aligns consistently, page and section headings
  use WebUI-style rules, Devices has a balanced manual/rescan toolbar and clearer
  scrolling rows, local setup forms use explicit field labels, the dashboard
  keeps its minimal icon/name/action tiles, and Diagnostics uses bounded status
  cards instead of a dense text block. Network behavior and stable-ID routing are
  unchanged; physical layout acceptance remains pending on D1Pro and D1L.
- Added deterministic API-metadata icons throughout the control flow. Dashboard
  tiles and feature-selection rows now distinguish verified switch, light,
  garden-valve, cover, and sensor metadata without inspecting display names.
  Shared icon plates also align Devices and Settings rows, while the branded
  header gains a restrained Onofre accent and clearer action icons. A new host
  suite proves unknown families fail closed to the generic switch visual.

- Dashboard-selection NVS writes now run on a bounded persistence task outside the
  LVGL callback. A two-record save failure attempts to restore the previous
  dashboard registry, and the UI reports failure instead of silently accepting it.
- Dashboard status now aggregates every visible control into `LIVE`, `PARTIAL`,
  `ERROR`, or `OFFLINE`; one reconnecting or failed board can no longer leave a
  misleading global `LIVE` badge.
- The feature selector now accounts for controls already selected from other boards,
  prevents selection beyond the nine-tile global capacity, and reports the remaining
  slots instead of silently truncating the saved selection.

- Removed the visually loud pending-command text after hardware feedback. A normal tap
  now preserves the last confirmed tile and `LIVE` header while duplicate input is
  briefly blocked; only the board's actual response changes ON/OFF. Failures and
  unconfirmed commands remain explicit.
- Restyled dashboard tiles to follow the board WebUI more closely: panel-colored
  cards, subtle green confirmed-ON surface, brand border only while ON, neutral
  divider border while OFF, and explicit colored borders for exceptional states.
- Reorganized Settings into working Connectivity routes and honest non-interactive
  Panel options. Planned theme/panel capabilities are labelled as planned instead
  of pretending to save a setting.
- Standardized subpage back navigation, left-side Onofre branding, scroll bounds,
  device rows, form geometry, and minimum touch targets across the current UI.
- Reduced fixed dashboard tile names from 20 px to 16 px and constrained them to
  one ellipsized line, preventing long names from overlapping their action text.
- Replaced the one-feature dashboard handoff with a bounded multi-control handoff.
  The session still permits only one command in flight, so all tiles are disabled
  during a command while the matching tile alone receives its pending/confirmed/
  unconfirmed state.
- The dashboard's global navigation icon now opens Settings instead of jumping
  directly into discovery.
- Aligned the dashboard logo to the left in the board-WebUI header style and moved
  Wi-Fi status beside the Settings action. Subpages retain centered branding where
  their back action occupies the left edge.
- Wi-Fi online, reconnecting, authentication-failed, and unconfigured transitions
  now determine whether the panel shows local-device discovery or Wi-Fi setup.
- Reduced ESP-IDF Wi-Fi driver logging to warnings because its INFO output includes
  network identity details that are unnecessary in normal panel diagnostics.
- Replaced the full-card actuator touch target with a compact EasyIot WebUI-style
  switch. The stable ID is no longer visible but remains the command key.

### Fixed

- Fixed the D1Pro environment strip showing headings but blank measurements.
  Seeed's LVGL configuration deliberately disables floating-point `lv_snprintf`,
  so the first implementation's `%f` formats emitted no values. A bounded,
  host-tested integer/fixed-point formatter now renders the same units without
  enabling float printf globally.
- Applied the pinned original D1Pro sensor color roles to the compact values:
  temperature `#EEBF41`, humidity `#4EACE4`, CO2 `#529D53`, and tVOC `#E06D3D`.
  Stale values still become muted so color never hides connection truth.
- Fixed a registry data race by taking a locked dashboard snapshot before session
  events choose controls while the persistence task may replace the saved registry.
- Serialized saved-device and dashboard NVS read-modify-write transactions so a
  simultaneous login and dashboard save cannot overwrite each other's registry
  update with an older snapshot.
- Removed a restore-origin race by carrying the automatic-restore flag with each
  session request/event instead of matching it through shared pending-ID state.
- Rejected command confirmation from a superseded device-session generation so a
  stale HTTP refresh cannot confirm a command against a newly replaced session.

- Fixed a serial-confirmed `session_ui` stack overflow introduced by saved-device
  credentials. Registry and dashboard scratch models no longer consume the task's
  automatic stack, credential-registry NVS updates use bounded heap storage that is
  securely cleared before release, and the worker has additional stack margin.
- Fixed current EasyIot light-only devices being reported as having no supported
  binary controls. Current firmware serializes the actuator family as `LIGHT`;
  the panel had accepted only the historical misspelling `LIGTH`. Both spellings
  are now accepted for compatibility, while the actuator and 0/100-state checks
  remain mandatory.
- Fixed a hardware-observed restart loop caused by placing the multi-kilobyte
  discovery result object on the discovery UI task stack. Both producer and consumer
  now use single-owner static buffers, and the UI consumer has additional stack
  margin.
- Fixed a hardware-observed watchdog restart after successful device authentication.
  The bounded 64-feature parser had retained an approximately 10 KiB automatic
  scratch model on a 7 KiB worker stack; parser scratch storage is now heap-backed
  with explicit out-of-memory reporting.
- Corrected the initial HTTP Basic assumption after the real board advertised a
  Digest challenge. ESP-IDF now negotiates Digest and discards the unauthenticated
  challenge body before parsing the retried `/config` response.
- Fixed SSE connecting/reconnecting state incorrectly disabling otherwise healthy
  HTTP control. A valid event-stream response now reaches `LIVE` without waiting
  for the first actuator event, while stale state remains visibly yellow.

### Hardware validation

- Flashed the environment-strip image to the D1Pro ESP32-S3 at
  `/dev/cu.usbserial-1210` with bootloader, partition-table, and application hash
  verification. The application is 1,362,096 bytes with SHA-256
  `8208362500ae48a87562310cdc6abb8c496db1608248d420dd7eb63c219b7536`.
  A 15-second no-reset serial observation remained quiet with no acknowledgement
  error, panic, watchdog, or reboot output. The RP2040 port was not opened or
  flashed. Visible values and stale-state behavior still require user acceptance.
- Hardware-confirmed the corrected D1Pro strip renders all four colored values:
  temperature, humidity, CO2, and a valid tVOC index of zero. This validates the
  UART-to-dashboard display path and color mapping, not sensor calibration.
  Sensor-loss/stale behavior remains unconfirmed.
- Confirmed the D1Pro tVOC value updates live after startup, changing from `0` to
  `69` without a reflash. This validates repeated tVOC packet propagation; it is
  not a calibration or air-quality assessment.
- Flashed the quiet-reconnect/header-alignment image to the D1Pro ESP32-S3 at
  `/dev/cu.usbserial-1210` with full bootloader, partition-table, and application
  hash verification. A subsequent ten-second no-reset serial observation remained
  quiet, with no panic, watchdog, or reboot output. The RP2040 interface was not
  opened. Visual header and reconnect-state acceptance remains pending.
- Flashed the bundled multi-device/selection/diagnostics image to both D1Pro and
  D1L ESP32-S3 ports with hash verification. Short serial checks on each panel
  reached `Wi-Fi setup UI ready` without restart or crash. The exact application
  image is 1,333,888 bytes with SHA-256
  `750f58457b8e8aeb713211b37807dc3eeb06ab79759903018adf1168852ad4b3`.
  Neither RP2040 interface was opened or modified. Multi-board interaction still
  requires visual/touch acceptance on real hardware.

- Timed saved-Wi-Fi startup after a reset on D1L. The access point initially
  refused association temporarily, the existing bounded retry policy recovered,
  and the panel obtained an address automatically about 13 seconds after boot.
  No unplug or credential re-entry was required; this is delayed recovery, not a
  stuck startup state.
- Confirmed saved Wi-Fi credential persistence across a physical panel
  unplug/replug cycle: the panel reconnected automatically without re-entering
  the network password.
- Flashed the complete shared-UI image to both D1Pro and D1L ESP32-S3 ports with
  hash verification. The D1L USB link dropped once at 90 percent, automatically
  reconnected, rewrote the application, and then verified fully. Short serial
  monitoring confirmed both panels completed application startup without a restart;
  visual layout and all touch routes still require user acceptance.
- On a second two-switch EasyIot board, confirmed ON/OFF synchronization between
  the D1Pro and iOS for both returned stable-ID controls.
- Confirmed that an actuator turned on through Alexa produced the matching ON state
  on the D1Pro dashboard, providing another real external-source SSE synchronization
  check without optimistic panel state.
- Confirmed on the D1Pro that a current EasyIot light device which previously
  produced `No supported binary control returned` connects successfully after
  accepting the current `LIGHT` family spelling.
- Investigated two EasyIot boards missing from discovery. A simultaneous macOS
  `_bhonofre._tcp` Bonjour browse also saw only `fwtest`, proving the panel was not
  filtering by firmware version. Resetting the two missing boards restored their
  mDNS advertisements and resolved discovery.
- D1Pro displayed the new application splash with logo and progress bar; the initial
  300 ms completed-state hold was considered too fast, while the 900 ms revision
  was accepted as the current baseline. That exact image was then flashed with hash
  verification to D1L at 115200. Both panels subsequently booted, returned online,
  and restored the dashboard; exact D1L splash appearance parity remains to be
  explicitly confirmed.
- The same verified image booted on both the D1Pro and D1L, both panels connected,
  and both supported controls from the active EasyIot board were visible on each
  480x480 dashboard. For the first control, a D1Pro ON command propagated to the
  D1L and iOS, then a D1L OFF command propagated to the D1Pro and iOS. The second
  control was also commanded ON and OFF across the two panels, and both panels plus
  iOS followed the matching control without changing the other tile. Settings
  navigation remains to be touch-tested before accepting the complete UI slice.
- The left-aligned-logo build flashed normally to D1Pro. The first D1L update lost
  USB mid-write; after reseating the connection, a complete 115200-baud recovery
  flash passed hash verification. No RP2040 firmware was touched.
- D1Pro display/touch, Wi-Fi, discovery, row selection, masked local-device login,
  Digest authentication, identity validation, and `/config` parsing are hardware-
  verified. The tested board returned two features and two milestone-supported
  controls, and serial monitoring remained stable after the result was rendered.
- The D1Pro displayed one stable-ID actuator, sent both ON and OFF commands, and
  showed each new state only after a fresh `/config` snapshot confirmed it. The
  physical EasyIot actuator followed both commands, and the panel did not restart.
- Phone-app and board-WebUI actuator changes propagated automatically to the D1Pro
  over SSE. Unplugging the EasyIot board preserved the last state and showed
  `STALE`; after the board rebooted and rejoined Wi-Fi, the panel returned to
  `LIVE` automatically without re-login or reboot.

### Not yet validated

- Wrong-device-password handling remains hardware-unverified. Manual hostname/IP
  entry, device credential persistence, Wi-Fi access-point loss/recovery, and the
  new shared UI shell still need real-panel acceptance testing.
- D1L visual parity for the accepted 900 ms startup splash remains to be confirmed.
- Remote EasyIot DHT/SHT4X/DS18B20 climate tiles are software-tested but still
  require a real sensor-board check for selection, live values, disconnect, and
  reconnect behavior.

## [0.1.2] - 2026-08-24

### Added

- Added bounded asynchronous discovery for `_bhonofre._tcp` using Espressif mDNS
  1.11.3, pinned through the ESP-IDF Component Manager.
- Added normalization and duplicate handling for up to 12 discovery results. Device
  identity prefers the advertised hardware ID and falls back to hostname plus port.
- Added host tests for invalid results, hostname normalization, deduplication, and
  capacity limits.

### Verified

- All three host-test executables passed.
- The ESP-IDF 5.1.1 ESP32-S3 build compiled the discovery component successfully.
- No firmware from this checkpoint was flashed.

## [0.1.1] - 2026-08-24

### Added

- Added a bounded parser for authenticated EasyIot `GET /config` responses.
- Added stable-ID validation, duplicate rejection, payload/nesting/feature limits,
  and conservative milestone-one binary-actuator classification.
- Added host parser tests for valid, malformed, oversized, duplicate, and
  unsupported input.

### Verified

- Host tests and the ESP-IDF 5.1.1 ESP32-S3 build passed.
- The parser was not flashed because it had no runtime consumer.

## [0.1.0] - 2026-08-24

### Added

- Created the independent native ESP-IDF/CMake EasyIot-Panel project.
- Pinned Seeed's SenseCAP Indicator ESP32 SDK v1.1.0 as a submodule.
- Added the ESP32-S3 display, touch, LVGL, storage, and asynchronous Wi-Fi
  foundations for D1L/D1Pro.
- Added masked on-screen Wi-Fi credential entry, scanning, reconnect policy, and
  versioned NVS persistence.
- Added host tests for Wi-Fi retry and authentication-failure policy.

### Verified

- D1Pro display orientation, backlight, and touch passed the hardware smoke test.
- D1Pro Wi-Fi scan, password entry, association, DHCP, persistence, reboot reconnect,
  and password-safe project logging were verified.
- The RP2040 firmware was not modified.
