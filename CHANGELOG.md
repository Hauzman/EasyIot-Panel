# Changelog

All notable, tested changes to EasyIot-Panel are documented here.

Versions represent coherent checkpoints or milestones, not individual edits.
Entries under `Unreleased` may build successfully but are not considered hardware
validated until the relevant acceptance gate is recorded.

## Unreleased

- Panel updates shows the installed and offered builds together. The target stays
  visible during download and after a failed attempt. If the offer changes or
  Wi-Fi drops before confirmation, the panel asks you to review the update again.

- In Wi-Fi settings, Back from password entry restores the selected scan result.
  Back from manual entry returns to the setup choices. A pending Forget request
  expires if the panel disconnects or switches to another saved network.

- Arrange controls highlights the numbered slot under your finger. Only the
  two tiles involved in a drop swap places. Releasing outside the grid cancels
  the drag. After a failed save you can retry or tap Cancel.

- Diagnostics refreshes its readings every three seconds while open. Stack,
  memory and connection checks run outside the touch interface.

- Choose controls lists up to 64 supported features per board in groups of nine.
  The footer shows how many Home slots are free. Switching groups preserves
  your choices. A background save keeps you on the page you opened.

- Board details follow the same device through a name or address change while
  the page is open. The IP, firmware and available update sit above the controls,
  even with all nine slots in use. Add board clears results when the panel leaves a network.
  Back from Settings → Boards returns to Settings, including after switching tabs.

- Settings fits all seven rows on the 480×480 screen. Time shows the panel's
  current clock and saved zone. The network, time zone and idle timer pickers
  use larger options in both themes. Diagnostics separates current Wi-Fi state
  from retry counts and identifies how many local sensor readings are fresh.

- A board timeout leaves its saved Home controls visible and disabled with
  **Timed out** on each tile. Other boards remain usable while the panel retries.

- Home keeps the side menu open during background board refreshes. Tapping a
  control shows three dots next to its last reported state while the panel
  waits for that board. Routine refreshes preserve the tile under your finger.

- Home keeps up with board changes while a menu is open. Returning from board
  details brings the selected board back into view. My boards shows how many
  saved boards are currently available when the offline filter hides others.

- Add by address opens a large IP keypad and keeps the address and port when
  you go back from board login. Wi-Fi setup and board login keep Connect
  within reach while typing. The Wi-Fi picker keeps its results and selection
  when background connection status changes.

- Startup uses the saved theme and shows Wi-Fi search and connection progress.
  The final frame names Home or Wi-Fi setup. Home draws with the connected
  state on its first frame, avoiding a second dashboard rebuild. A rejected
  Wi-Fi setup request leaves the actual connection and phone setup status intact.

- Add board fits five nearby boards on screen and keeps Rescan and Add by
  address together. In Choose controls, filling the available Home slots
  preserves checked controls. A full selection explains how to swap a choice.

- Tap a board’s climate tile or the panel’s local temperature reading to view
  its last 32 samples. The graph shows gaps when readings stop.
- **Display & menus** settings can return idle menus to Home after 5, 15, or 30
  seconds, including Wi-Fi, Time, board lists and firmware information.
  Arrange controls stays open. The timer defaults to Off and runs independently
  of backlight sleep.

- **My boards → Check all boards** lists firmware versions for saved boards.
  **Update all** confirms the listed updates in one tap and runs them in sequence.
  The panel skips changed offers and stops the queue if it cannot verify an installation.

- Update one saved EasyIot board from its details screen. Confirm the board and
  versions before it restarts. The panel checks the reported firmware after
  reconnecting and shows when an update could not be confirmed.

- Add board shows the same lime update icon before saving when discovery and
  the release service confirm an update for every matching firmware variant.
- My boards checks the release service for each connected board’s verified
  firmware variant. A lime arrow marks a newer release, and Board info shows
  both the installed and available versions.

- Tighten the menu rows and close icon, group the board tabs, and clarify
  the scan, manual address and board login screens. My boards uses compact
  two-line rows and shows connection issues beside the name. Tap a saved board
  to view its Home features, firmware, ID and address, or manage its selection.

- Align the menu rows with the Onofre phone app and use the panel’s theme accent
  for available firmware on Home and the update screen.

- The startup bar shows “Waiting for Wi-Fi” until the panel opens Home or Wi-Fi setup.

- The project’s USB Flash and Flash + Monitor buttons detect the installed
  layout. Factory panels receive an application update in place. Two-slot
  panels keep their confirmed firmware for rollback while the other slot
  receives and verifies the new build.

- Restyle Home, the navigation drawer, board management, and Settings using
  the Onofre phone app as a reference. Home has rounded controls with clear
  On/Off labels and space for nine controls plus the sensor strip. My boards
  and Add board share pill tabs. The Home header uses a rounded Wi-Fi icon
  with green and amber connection states. Physical visual checks are pending.

- Print the Onofre project summary once per terminal task, with separate
  headings for build, memory check, export, flash, and monitor stages. The
  boot log identifies the application as Onofre EasyIot Panel.

- Target D1S, D1L, and D1Pro with one GX-display build. Use Seeed's D1/D1S
  board profile to skip unused LoRa initialization. The D1S showed four fresh
  local sensor channels and restored two boards with two controls each after
  restart. D1S-originated commands and a shared-profile retest on D1L remain
  pending. The D1Pro retest is deferred until a working touchscreen is available.

- Open Dashboard after Wi-Fi setup even with an empty control list. The local
  environment card appears when readings arrive, and Add board opens discovery
  from the empty dashboard. Arrange controls is disabled until a control exists.
  D1S testing confirmed the empty Dashboard, all four local readings, and Back
  navigation from discovery.

- Give saved boards a separate action column, 44-pixel touch targets, and a
  count of selected dashboard controls. Removal confirmations stay bound to the
  selected hardware ID even if a scan reorders the list. Board list updates
  preserve scroll position and live control state. Add board distinguishes a
  scan in progress, a failed scan, and no new boards. D1S testing confirmed the
  selected-control counts and that Dashboard reflects changes made while My
  boards is open. The removal-confirmation reorder case is host-tested.

- Clarified board-management navigation without changing device or dashboard
  behavior. The drawer now distinguishes `Add board` from `My boards`; Settings
  uses `Boards`, the manual endpoint action is labelled `Manual`, and empty states
  say whether no new or no saved boards exist. Opening Boards from Settings now
  predictably enters saved-board management when a dashboard exists. Physical
  testing accepted the drawer labels, all three board-management routes, Back to
  Dashboard, and drawer close without a restart.

- Prevented an automatic saved-network scan from invalidating a corrected
  touchscreen credential while the station was still associating. Scan results
  are now generation-tagged, and a manual connection supersedes any older scan.
  A newly submitted credential must also persist successfully before the phone
  portal closes or the panel reports ONLINE. On D1L, a deliberate wrong-password
  attempt returned to correction, the corrected password connected without the
  former `ESP_ERR_INVALID_STATE` save failure, and a controlled reset reused it
  automatically without reopening setup.

- Simplified the VS Code workspace to one supported firmware workflow. The
  visible toolbar now contains only Build, selectable-port Flash, Flash +
  Monitor, and Monitor actions backed by the guarded Make targets. Conflicting
  desktop CMake Run/Debug controls and the ESP-IDF extension status controls are
  disabled for this workspace, preventing host execution of the ESP32 ELF and
  broken extension-side port detection. Fixed D1L/D1Pro port tasks and separate
  export buttons were removed from the task list; advanced Make targets remain
  available in a terminal. The source checker now rejects missing button targets,
  fixed USB paths, RP2040 ports, or re-enabled conflicting controls.

- Kept periodic board-metadata refreshes from presenting EasyIot's transient
  HTTP 409 feature-access lease as a persistent panel problem. Background BUSY
  responses now defer silently to the next bounded round-robin pass and do not
  overwrite the last diagnostic issue. Foreground login and control operations
  retain their bounded two-second BUSY retry and explicit failure reporting;
  transport failures still feed the two-sample offline/recovery policy.

- Prevented a home-network cold-boot restart loop caused by the saved-network
  scan/selection path overflowing the Wi-Fi manager's former 6 KiB internal
  stack. The task now has an 8 KiB measured safety margin and remains in internal
  RAM. The corrected D1Pro image reused the newly saved home credential after a
  controlled restart, obtained DHCP, restored normal operation, and remained
  stable without another stack overflow; NVS was preserved and RP2040 was
  untouched.

- Repaired saved-board restoration after a transient local `/config` failure.
  Automatic restores now retry busy, transport, and HTTP failures with capped
  5/10/20/30-second backoff. A malformed configuration receives only four delayed
  restore attempts instead of repeating every 30 seconds forever; authentication,
  identity, unsupported-feature, and oversized-response failures remain terminal.
  Discovery also requeues a saved board when no active session exists even if its
  IP is unchanged. Malformed `/config` is now shown truthfully as `CONFIG ERROR`,
  distinct from an actual SSE `STREAM ERROR`. Hardware captured the affected board
  returning a 1,949-byte corrupted response, the fourth retry stopping explicitly,
  and no new retry during the following 45 seconds. A healthy dashboard control
  still completed ON and OFF afterward.

- Prevented saved-network recovery from stopping after a scan found none of the
  known access points. The panel now continues bounded background scans, can
  reconnect when a saved access point returns without another reboot, and does
  not reopen the temporary phone portal after its ten-minute safety timeout.
  Repeated touchscreen Scan taps now share the in-flight scan instead of showing
  a false failure, and a stale queued portal-timeout event cannot replace an
  already-established ONLINE state. A transient ESP-IDF refusal while starting
  an automatic saved-network connection now enters the same bounded recovery
  path instead of leaving the panel on a terminal failure screen.

## [0.3.5] - 2026-12-07 (prerelease)

- Show a steady message during release checks. Update download progress at
  most four times per second, with immediate feedback at completion.
  Halve the LCD pixel clock during panel OTA to reduce display contention
  with flash writes. Restore the normal clock when installation finishes or
  fails. The D1S successfully installed 0.3.4 but showed horizontal shifts
  during the download. An OTA started on the revised firmware still needs a
  visual check.

## [0.3.4] - 2026-12-07 (prerelease)

- Add a panel firmware version link in the Home header and Settings → Updates.
  The panel automatically checks for a new build after Wi-Fi connects and
  daily thereafter. The screen shows the installed version and highlights a
  newer release in green. A newer prerelease is labeled “New test version”.
  A thin green line moves during the check. Two-slot panels show a download
  arrow and an Update button for a newer OTA package. Confirmation starts a
  signed download with a byte-based progress bar and a verified restart.
- Hold a remote temperature tile to view recent readings. The graph shows gaps
  after disconnects and keeps its history in memory until restart.
- Open the numeric keypad for manual IP entry and keep hostname entry
  accessible with the ABC button.

- Release the signed OTA package for the D1S on-device update test.

## [0.3.3] - 2026-08-28

- Increased the internal NVS persistence-task stack after physical Diagnostics
  measured only 24 bytes of lifetime headroom following dashboard/profile work.
  The task deliberately remains in internal RAM because flash-backed NVS writes
  may run while the PSRAM cache is unavailable. The next hardware reading exposed
  the UI event task as the new minimum at only 244 bytes, so its internal stack is
  also raised by a bounded 2 KiB. A subsequent full-workload reading exposed the
  session event bridge at 292 bytes; it receives the same bounded increase. When
  any measured task remains below the 1024-byte floor, Diagnostics now emits only
  safe task-name/headroom values to serial so all remaining deficits can be sized
  in one pass.

- Replaced the single saved Wi-Fi credential with a bounded four-network vault.
  Existing schema-1 credentials load without destructive migration; every newly
  submitted password is still persisted only after DHCP succeeds. At startup the
  panel scans and connects to the strongest available saved network, and after
  repeated link loss it can select another known network without opening setup.
  Adding home no longer overwrites office. `Forget this network` removes only the
  active entry, while duplicate SSIDs update in place and the oldest entry is
  evicted only when a fifth successfully connected network is saved. Diagnostics
  reports only the safe bounded count (`N/4 saved`), never network names.

- Recovered about 68 KiB of scarce ESP32-S3 internal RAM by placing bounded,
  zero-initialized controller/session scratch storage in the D1L/D1Pro's required
  PSRAM. A build-time memory gate now rejects firmware with less than 160 KiB of
  shared static D/IRAM remaining or less than 48 KiB of deliberately externalized
  BSS. The first D1Pro boot measured about 114 KiB internal free after session
  initialization, up from roughly 46 KiB, without changing the eight-session or
  nine-control product limits.

- Added truthful RP2040 sensor-link evidence to Diagnostics. The status remains
  absent until the ESP32-S3 has received a valid, range-checked sensor frame,
  reports `LIVE` with the number of fresh sensor channels, changes to `STALE`
  when every previously observed channel expires, and returns to `LIVE` on a
  later valid frame. A D1L with an attached sensor can report link health once
  it receives valid readings. This uses the existing RP2040 firmware.

- Made the environment strip adapt to the sensors it receives. The first valid
  reading reveals the strip. Columns reflow around observed channels, and stale
  readings show muted `--`. Status is `LOCAL` when all observed channels are
  fresh, `PARTIAL` when some have expired, and `STALE` when all have expired.
  The updated presentation is built and host-tested. On-screen validation is
  pending.

- Added runtime stack-headroom evidence for the internal-RAM investigation.
  Diagnostics now combines internal free/largest-block values on one row and
  reports the aggregate lifetime minimum free stack across nine persistent,
  project-owned internal-stack tasks plus the task with the lowest headroom.
  ESP-IDF system tasks and PSRAM-backed EasyIot session tasks are deliberately
  excluded, and the measured headroom is not presented as automatically safe to
  reclaim.

- Strengthened the on-panel stability evidence for the eight-session hardware
  gate. Diagnostics now reports internal-RAM free space and its largest
  contiguous block instead of a generic aggregate heap value, and shows active
  local sessions against the explicit eight-session bound alongside saved-board
  count. This makes socket/I2C allocation pressure visible without exposing any
  device or network identity.

- Added a boot-lifetime count of authenticated local requests that encountered
  one or more HTTP 409 responses and then recovered inside the bounded retry
  window. Diagnostics presents it beside live-stream recoveries; persistent
  `BUSY`, authentication, transport, and protocol failures do not increment the
  recovery count. This provides credential-safe hardware evidence that the retry
  policy actually healed a board request.

- Made saved-board restoration tolerate the EasyIot API's documented transient
  `/config` HTTP 409 response. Foreground and automatic restore requests now use
  the same bounded 120 ms retry cadence as the EasyIot WebUI for at most two
  seconds. Actuator POST requests use the same recovery because the board rejects
  409 before applying a command; confirmed-state reconciliation remains mandatory
  after a successful POST. Background refresh remains single-shot, and the
  panel's separate eight-session capacity failure is never retried or hidden.
  That local capacity failure now appears as `LIMIT` (and `PANEL LIMIT` in
  Diagnostics), while an exhausted board API remains `BUSY`, removing the
  previous ambiguity and preventing capacity failures from looking retryable.

- Added capacity-aware `Select all` and `Clear all` actions to the dashboard
  control chooser. When a board exposes more controls than the remaining
  dashboard capacity, the action states the exact selectable count instead of
  claiming every control will fit. Selection controls now lock while their
  asynchronous save is pending and unlock on a reported failure.

- Made primary Save, Connect, and Continue actions unmistakable in both themes
  with a solid Onofre-green fill and high-contrast text. Display power, Time,
  dashboard-control selection, Wi-Fi connection, and local-device setup now
  share the same primary-action treatment instead of resembling outlined
  secondary actions.
- Raised Diagnostics values within their cards so `Free heap`, Wi-Fi/local
  `Last issue`, and `Dashboard` no longer sit against the lower card edges.

- Added panel display-power management through Seeed's official D1L/D1Pro BSP.
  The top user button toggles only the LCD backlight; Wi-Fi, local sessions, SSE,
  and truthful state updates continue running. Settings now offers persisted
  Always-on, 30-second, 1-minute, 5-minute, and 15-minute idle-off policies.
  A touch wakes an off display but remains suppressed until release, preventing
  that wake gesture from activating the control underneath. The settings list is
  vertically scrollable to retain full-size touch rows. True PWM dimming remains
  unimplemented because the official BSP exposes binary backlight control only.

- Hardened the local VS Code/Git workflow around external hardware sources and
  selectable serial ports. VS Code no longer presents the pinned Seeed SDK
  submodule as a separate Source Control target. Fixed the multi-port monitor
  selector so its interactive prompt goes to stderr and stdout contains only the
  validated device path; the former mixed value was correctly rejected by the
  safety guard. The selector now states that USB enumeration cannot prove which
  candidate is a SenseCAP panel and warns against selecting an EasyIot board.

## [0.3.2] - 2026-08-27

- Added a separate, confirmed `Remove saved board` action to Dashboard Boards.
  It removes the board endpoint, locally stored login, every network-profile
  dashboard selection, and the live cached session; the existing hide action
  still removes only that board's dashboard controls. A persistent removal
  journal completes an interrupted cross-partition deletion after restart and
  prevents a second removal from replacing unfinished work. Pure host tests cover
  credential scrubbing, unknown-board no-op behavior, removal from every profile,
  empty-profile cleanup, and preservation of remaining fixed dashboard slots.

- Added one bounded retry when a reachable board returns an invalid `/config`
  payload. Persistent failures now log only credential-safe response structure:
  HTTP status, received and declared sizes, JSON content-type classification,
  chunking, closing-object presence, and embedded-NUL presence. Response bodies,
  endpoints, hardware identity, authorization data, and credentials remain
  excluded. Authentication and transport failures are never retried by this
  protocol-recovery rule.

- Stopped automatic metadata refresh from immediately repeating a malformed
  `/config` request. Foreground setup and command confirmation retain one bounded
  retry, while live SSE state remains authoritative and uninterrupted.

- Reduced quiet live-stream churn by extending the SSE application read bound to
  five minutes while explicitly probing TCP after 20 seconds idle and declaring
  a dead peer after three 10-second probe intervals. Real SSE events remain
  immediate; a silent healthy stream no longer performs full Digest reconnects
  every minute.

- Traced the repeatable v9.198 `/config` failure without logging response data.
  The declared and received lengths match, but later HTTP data events already
  contain 138 raw NUL bytes; the panel's destination buffer is not introducing
  them. An A/B flash of the exact pre-change panel commit reproduced the same
  failure, ruling out the current reachability patch. Repository history shows
  that EasyIot changed this endpoint from a streaming `AsyncJsonResponse` to a
  pretty-printed temporary `String`; restoring the bounded streaming response
  is the leading board-side fix. The approved local EasyIot candidate builds,
  but still requires an ESP8266 test-board A/B flash before it is proven.

- Prevented a delayed background `/config` transport failure from hiding a board
  whose SSE stream has already supplied newer reachability evidence. Every valid
  SSE response/data chunk and successful authenticated refresh now resets the
  consecutive-failure evidence; an older in-flight failure is discarded by an
  evidence epoch. OFFLINE still requires two genuinely consecutive unreachable
  health checks, is published once, and remains recoverable without deleting the
  saved dashboard selection. Host policy tests cover stale concurrent failures,
  live recovery, duplicate suppression, thresholding, and counter saturation.

- Added guarded selectable-port flash and monitor commands for changing macOS
  USB and hub paths. A sole ESP32-S3 `usbserial` port is selected automatically;
  multiple ports use a numbered terminal selector. RP2040 `usbmodem` interfaces
  are never offered, and the generic flash path uses conservative 115200 baud.
  Existing named D1L/D1Pro tasks remain available for fixed bench setups. The
  same guarded operations are exposed as one-click VS Code status-bar controls.
  Flash actions now release a previous monitor only when its process command
  proves it belongs to this project, while unrelated serial owners fail safely.

- Added default-off, redacted developer serial tracing for confirmed dashboard
  actuator changes. Traces show the safe display name, confirmed state, verified
  feature family, and whether evidence came from SSE or a fresh `/config` read.
  The EasyIot board's internal origin enum was verified, but the SSE API does not
  transmit it, so the panel truthfully reports actor origin as unavailable rather
  than guessing Alexa, app, WebUI, or panel. Boot output now identifies firmware,
  hardware target, and safe/verbose diagnostics mode.

- Fixed the verbose diagnostics Kconfig definition location. The earlier
  repository-root file was not loaded by ESP-IDF 5.1.1; it now belongs to the
  `panel_controller` component and has been compile-tested both disabled and
  enabled while remaining disabled by default.

- Added a fast source/security checker, integrated into metadata and normal
  validation. It checks Python syntax, merge markers, whitespace, local agent
  memory isolation, default-off diagnostics, and firmware log arguments that
  could expose credentials or private network/device identity. VS Code now also
  exposes Menuconfig and combined Flash + Monitor tasks for D1Pro and D1L, while
  normal build/export output records the active diagnostics mode.

## [0.3.1] - 2026-08-26

- Normal Makefile and VS Code CMake builds now automatically refresh the
  Git-ignored, versioned/date-stamped `release/firmware/` package after a
  successful canonical full build. The normal package contains one complete image
  named `ONOFRE_EASYIOT_PANEL_<version>_<date>.bin`, without test or `_full`
  labels.
  Configure probes, partial or failed builds, and alternate build directories
  cannot replace the export.

- Prevented background session restoration from changing or dismissing an
  unrelated board-login flow. Login status now accepts only events for the
  selected authenticated hardware ID; a manual endpoint accepts only foreground
  results until `/config` establishes its identity. Automatic restores and
  metadata refreshes update the cached dashboard in place without navigating,
  while a foreground login still opens that board's feature selector. Pure
  policy tests cover matching, mismatched, unidentified, manual, restored, and
  metadata-refresh cases.

- Fixed a D1Pro `LoadProhibited` panic when touching Host or Port on the manual
  Add board screen. Serial backtrace proved the shared input callback attempted
  to update a null header badge because that view did not register its created
  badge with the UI controller. The view now registers the handle, and the shared
  callback also tolerates input screens that intentionally omit a badge.

- Extended the redacted Diagnostics screen with an aggregate local-SSE reconnect
  count and the last categorized EasyIot session issue. The bounded diagnostic
  model distinguishes authentication, busy, offline, timeout, name resolution,
  refusal, HTTP, oversized response, protocol, unsupported feature, identity,
  unconfirmed command, and live-update failures without retaining device names,
  endpoints, credentials, authorization data, or raw socket reason codes. Normal
  success retains historical last-issue evidence, counters saturate, and normal
  quiet-stream renewal is not counted as a reconnect. Diagnostic rows were moved
  upward to prevent the final values from touching their card boundaries.

- Distinguished local EasyIot transport failures using evidence exposed by the
  pinned ESP-IDF 5.1.1 stack. Resolver failure, request timeout, and refused TCP
  connection now report `NAME ERROR`, `TIMEOUT`, and `REFUSED`; unknown transport
  failures still fail closed as `OFFLINE`. HTTP 401/409, oversized responses,
  malformed configuration, unsupported dashboard data, and identity mismatch
  remain independent categories; a valid board with no supported dashboard
  features now has an explicit `UNSUPPORTED` status rather than reusing generic
  protocol error. Command transport failures remain explicitly
  unconfirmed and never change the displayed actuator state. All unreachable
  transport categories participate in endpoint rediscovery, consecutive health
  checks, disabled controls, and offline filtering. Host policy tests cover
  classification precedence and UI roles without relying on target-only numeric
  ESP-IDF error values.

## [0.3.0] - 2026-08-26

- Prevented a transient boot-time Wi-Fi authentication-class disconnect from
  immediately discarding the active connection attempt and opening phone setup.
  Saved credentials now tolerate two consecutive hard authentication failures,
  and the ESP32 `AUTH_EXPIRE` class tolerates three, before setup is exposed;
  newly submitted credentials still fail promptly for hard password errors.
  Successful association and non-authentication disconnects reset the bounded
  counter. Successful association, terminal authentication failure, and Forget
  also cancel any pending retry timer so an obsolete callback cannot disturb the
  new state. Pure policy tests exhaustively cover all 16-bit reason values and the
  saved/new credential thresholds. On D1Pro, the first controlled restart returned
  online and two controlled restarts did not start the setup portal; the second
  reproduced the ESP32's temporary association refusal without triggering the
  former false setup-code path. Its final online recovery still needs visual
  confirmation.

- Replaced the global nine-control dashboard registry with a bounded schema-6
  store containing four independent Wi-Fi profiles of nine controls each.
  Existing schema 1-3 entries remain unassigned until their board authenticates
  on the current LAN, preventing the firmware from guessing home versus office.
  Dashboard capacity, management summaries, session restore, header health, and
  Arrange now use only the active profile. Same-name SSIDs share a profile; a
  fifth location and stale concurrent Arrange saves fail explicitly without
  overwriting saved selections. The first hardware candidate exposed internal
  RAM exhaustion while creating `discovery_ui`; the bounded profile stores now
  reside in PSRAM. The corrected D1Pro boot retains about 54 KiB internal heap
  after session initialization, starts all panel tasks, and no longer reboot-loops.
  A subsequent hardware save proved the original 24 KiB credential NVS cannot
  safely hold the complete profile store: the save returned
  `ESP_ERR_NVS_NOT_ENOUGH_SPACE`, and a split-record trial could still leave no
  free NVS page at reboot. Dashboard records now use a dedicated 64 KiB NVS
  partition at `0x410000`; default-NVS recovery no longer silently erases Wi-Fi
  or board credentials. Schema 1-5 dashboards load through a one-time compatibility
  path and are removed from default NVS only after the dedicated commit succeeds.
  Home/office profile migration and capacity acceptance testing remains pending.

- `Dashboard boards` now shows locally discovered or authenticated boards by
  default. A `Show offline saved` management control exposes preserved unavailable
  boards for inspection or removal; unavailable records are never deleted by the
  filter. Pure policy tests cover mDNS, authenticated-without-mDNS, reconnecting,
  offline override, and unsaved-board cases.

- Added an explicit `Arrange controls` mode reachable from the side menu or by
  long-pressing any dashboard tile. Arrange mode includes offline saved controls,
  disables actuator operation, supports touch dragging, and keeps changes
  temporary until Save. Cancel restores only the original composite-key order
  while preserving newer live states. Saving validates the complete hardware-ID
  plus stable-ID sequence and persists it asynchronously; invalid, duplicate,
  partial, busy, and storage-failure paths never claim success. Authenticated
  metadata refreshes now preserve the established global multi-board order.
  Each control now owns an explicit one-based cell in the fixed 3x3 grid. All
  nine numbered cells remain drop targets even with fewer controls; dropping on
  an empty cell preserves the gap, while dropping on an occupied cell swaps the
  two controls. Schema-5 compact records migrate deterministically into the first
  free cells, and duplicate/out-of-range slots fail closed.

- The main dashboard now omits only controls belonging to sessions explicitly
  reported offline while panel Wi-Fi remains online. Saved selections remain
  intact in Dashboard boards, transient reconnect/authentication/protocol states
  remain visible, and a compact OFFLINE header badge prevents hidden outages
  from being mistaken for deleted configuration.
- `Add board` now lists only newly discovered boards that are not already saved.
  Existing saved boards remain exclusively under `Dashboard boards`, including
  when they are temporarily absent from mDNS discovery. The Devices pages no
  longer duplicate the side menu's Add board/Dashboard navigation. Add board now
  gives Rescan priority and keeps manual hostname/IP as a smaller recovery action.
  Each route now uses its specific `ADD BOARD` or `DASHBOARD BOARDS` page title
  instead of the ambiguous shared `DEVICES` heading.
- Fixed quiet EasyIot SSE streams being shown as repeatedly reconnecting. The
  verified board implementation sends no heartbeat, while ESP-IDF ends a quiet
  stream at the configured read timeout. A previously online quiet stream now
  reconnects immediately and silently, resets accumulated backoff, and exposes
  `RECONNECTING` only when the replacement connection actually fails.
- Added bounded authenticated reachability confirmation for active boards. One
  failed background `/config` check is tolerated; two consecutive unreachable
  results publish `OFFLINE`, allowing the main dashboard to hide that board
  without deleting it. A later successful authenticated refresh clears the
  failure evidence and restores the board even when its configuration is unchanged.
- Increased the temporary ESP-IDF main-task stack after D1Pro serial evidence
  proved the 3584-byte default could overflow during the expanded startup path.
  The stack is released after `app_main` completes.
- Raised the complete dashboard-header composition further after D1Pro photo
  review so the menu, brand, status, theme shortcut, and clock share clear
  space above the bottom divider. A second physical review increased the visual
  offset by four pixels while preserving the full button touch areas. Long Wi-Fi
  states use the same alignment. A final two-pixel trial follows the second
  D1Pro review without moving the divider or reducing touch targets. Physical
  review requested a further four-pixel trial, now the upper-limit candidate
  pending explicit top-edge clipping acceptance. The D1Pro physical review
  accepted this final position without a reported clipped logo or theme mark.
- Replaced the generic eye on verified climate-sensor dashboard tiles with a
  code-native thermometer while keeping unknown sensor families generic.
- Reworked the navigation drawer into larger card rows with icon plates,
  chevrons, an explicit close action, and clearer active-state treatment.
- Enlarged the visible header menu/theme symbols, replaced the unreliable
  dashboard Wi-Fi text badge with a dedicated large status glyph, and simplified
  the Choose controls capacity wording and primary action. Saved-board rows no
  longer repeat a developer-style control count next to the endpoint.
- Replaced the physically misaligned font-based dashboard Wi-Fi glyph with a
  code-native mark whose geometry stays clear of the header divider.
- Tightened the photographed Settings layout with centered larger icon plates,
  shorter non-crowded descriptions, consistently inset chevrons, and additional
  bottom clearance while retaining 58-pixel touch rows.

### Added

- Added credential-safe Wi-Fi recovery diagnostics: current state, reconnect
  count, and the last categorized issue. Categories cover authentication, link
  loss, connection start, scan, credential storage, retry scheduling, and phone
  portal startup without exposing SSIDs, driver reason numbers, or passwords.
  The Diagnostics screen now fits dedicated System, Wi-Fi Recovery, and Local
  Control cards on 480x480; DEBUG/SAFE remains visible in the shared header.
  Physical review moved the lower cards and privacy note upward, and uptime now
  follows the Wire Cutter-style compact `3h 07m` format instead of raw seconds.
- Added guarded `export-test` and `export-candidate` workflows with matching
  verification commands and VS Code tasks. Exports use dated/versioned names,
  include app-only and complete ESP32-S3 images plus SHA-256/build metadata,
  reject stale embedded versions, and refuse to replace directories they do not
  own. Candidate export additionally requires a clean Git tree. Generated output
  is Git-ignored and never includes NVS contents, credentials, or RP2040 firmware.
- Added the software-complete foundation for first-boot and authentication-recovery
  phone provisioning. The ESP32-S3 creates a temporary WPA2 SoftAP with a random
  per-activation suffix and ten-character setup code shown only on the panel,
  serves an AP-only local form and wildcard A-record DNS response, and shuts the
  portal down after confirmed station `GOT_IP` or a ten-minute timeout. Form and
  DNS inputs are bounded and fail closed; submitted credentials reuse the existing
  asynchronous Wi-Fi manager and are persisted only after connection succeeds.
  A refreshing local status page distinguishes connecting, authentication failure,
  and connection-start failure without optimistically claiming success. The
  touchscreen setup path remains available throughout. D1Pro evidence exposed and
  fixed IPv4-mapped IPv6 rejection and Chrome HTTP 431 failures. The browser now
  mirrors EasyIot's proven scan/tap interaction with sorted, deduplicated, escaped
  SSIDs and manual hidden-network entry; firmware version appears on the browser
  and physical setup views. The browser now keeps that scan behind a compact
  magnifying-glass action and renders the results as small rows in a bounded
  scroll area instead of permanently stacking every nearby network above the
  password field. Selecting a network collapses the result list immediately,
  fills the SSID, and focuses the password field; the search action can reopen
  the picker when a different network is needed. Windows/Chrome automatic captive detection, successful
  submission, `GOT_IP`, Dashboard return, and reboot persistence are verified.
  Wrong-password, timeout, explicit AP disappearance, and D1L parity remain open.
  All 21 host suites, metadata validation, diff hygiene, and the ESP-IDF 5.1.1
  build pass. The flashed image is 1,461,744 bytes (`0x164DF0`) with 2,732,560
  bytes free and SHA-256
  `7524f3f8c34a1b25f5d97e72b557c87522811bb5acf6b464bc8eeaac1b24ae9d`.
  The compact-list follow-up passes all 21 host suites and the ESP-IDF build at
  1,463,792 bytes (`0x1655F0`), with 2,730,512 bytes free and SHA-256
  `ced898ca6ea298fefdee040ef8edc5713196661d332a58dd6cc4b1dccba52ce6`;
  it was hash-verified on the D1Pro ESP32-S3, while physical portal-layout
  acceptance remains pending. The RP2040 was untouched.
- Added a dedicated, Wire-Cutter-inspired touchscreen Wi-Fi wizard with separate
  setup-method, scan/select, manual credential, and interruptible connection
  progress screens. Authentication/connection failure returns to masked
  credential correction, hidden networks retain manual entry, and forgetting a
  saved network remains explicitly confirmed. Background recovery of the old
  network no longer dismisses replacement credential entry, an empty rescan
  clears stale selectable results, and a rejected connect queue preserves the
  password form instead of falsely advancing to Connecting.
- Added a focused navigation-drawer view module using the approved Onofre logo,
  touch rows taller than 50 pixels, and active Dashboard styling.
- Added an explicit dashboard-removal confirmation. It states that only the
  board's controls are removed from the dashboard while the saved board and local
  login remain stored.
- Added confirmation before forgetting the panel Wi-Fi network, with explicit
  warning that the saved Wi-Fi password is removed and setup will be required.
- Added dashboard schema 3 with a credential-free, last-verified presentation
  cache for selected actuators and supported climate sensors. Cached tiles can
  render immediately after boot as explicitly offline while authenticated local
  sessions reconnect; stable IDs remain identity only and are never displayed as
  fallback names.
- Added host coverage for cached actuator/climate reconstruction, renamed-feature
  refresh, unchanged-cache write suppression, legacy identity-only records, and
  fail-closed unsupported sensor metadata.
- Added a host-tested saved-board metadata formatter that labels numeric endpoints
  as `IP`, other endpoints as `Hostname`, preserves nonstandard ports, and
  distinguishes current firmware from `last verified` firmware.
- Added fail-closed schema-2 saved-device migration tests covering bounded counts
  and strings, duplicate hardware IDs, credential invariants, dashboard flags,
  reconnect endpoints, and the intentionally empty new firmware field.
- Added persisted Dark and Light appearance modes. Theme changes are written to a
  separate versioned NVS preference through the existing bounded internal-stack
  persistence task, and the UI changes only after that write succeeds. A failed
  or full save queue stays visible in Settings instead of silently claiming
  success.
- Added host coverage for both semantic palettes, invalid-mode fallback, and
  readable light-mode variants of the verified D1Pro sensor hues.
- Added a non-blocking optional clock sync through `pool.ntp.org`. Failure to
  initialize or reach NTP cannot block startup, Wi-Fi, discovery, SSE, or local
  controls; an unknown clock remains explicitly `--:--`.
- Added a separate versioned time preference with six bounded timezone presets:
  UTC, Bucharest, London, Berlin, New York, and Los Angeles. Current DST rules are
  host-tested, and timezone saves use the internal-stack persistence worker.

### Changed

- New-board dashboard selection is now explicit opt-in: no returned feature is
  preselected, and a successful save returns to Dashboard boards instead of
  navigating directly to the dashboard. This keeps authentication, saved-board
  management, and dashboard membership as separate user actions.
- Simplified the dashboard drawer to four primary routes: Dashboard, Add board,
  Dashboard boards, and Settings. Wi-Fi and Diagnostics remain available inside
  Settings instead of appearing twice in the top-level navigation.
- Removed the redundant `LOCAL TOUCH PANEL` drawer subtitle to keep the brand area
  compact on the 480-pixel display.
- Assigned fixed non-overlapping dashboard-header zones to the health badge,
  Wi-Fi indicator, and clock, with compile-time bounds checks for the 480-pixel
  display.
- Authenticated `/config` snapshots now backfill and refresh cached display names,
  family, driver, and feature kind by hardware ID plus stable feature ID. Schema 1
  and 2 dashboard selections migrate without losing their identities; presentation
  appears only after verified metadata is available.
- Advanced the saved-device registry to schema 3. Schema-2 credentials, endpoints,
  display names, and dashboard flags migrate intact; their firmware remains
  unknown until the next authenticated identity match. A bounded mDNS firmware
  string is persisted only after that successful match and never enters logs.
- Routed all shared screen, surface, text, field, badge, navigation, dashboard,
  and touch-state colours through the centralized appearance palette. The verified
  EasyIot dark palette remains the default; light mode keeps the same semantic
  healthy, warning, error, information, and brand roles with higher-contrast
  light-surface values.
- Replaced the temporary dark Light-mode logo plate with a deterministic derived
  official-logo asset: the green mark is unchanged and only the white wordmark is
  mapped to the Light-theme text colour. Light-mode ON cards now use a stronger
  green surface, a two-pixel lemon border, and a separate bright icon accent while
  retaining darker readable action text.
- Reduced the shared header from 58 to 52 pixels, moved the visible logo upward,
  and shifted the dashboard grid and D1Pro environment strip by six pixels while
  preserving the existing tile and touch sizes.
- Added a compact dashboard sun/moon shortcut immediately before the clock. It
  matches the verified EasyIot WebUI destination semantics and uses the same
  persisted, non-optimistic appearance transaction as Settings.
- Compacted Settings into five touch-safe rows and added a dedicated Time screen
  for timezone selection and clear disclosure that network time is optional.

### Fixed

- Refresh the already-open touchscreen Wi-Fi Methods page when the phone portal
  starts or stops. After confirming `Forget saved network`, the newly generated
  panel Wi-Fi name and setup code now appear automatically instead of requiring
  the user to leave and reopen Wi-Fi setup.
- Entering Add board now starts a fresh bounded mDNS query instead of rendering
  only the previous discovery snapshot. If a saved board is rediscovered at a
  different IP/port, its cached session is bypassed; the new endpoint is used
  and persisted only after authenticated `/config` confirms the same hardware
  ID. The prior result is no longer tappable while scanning. Offline or interrupted
  SSE evidence starts a globally rate-limited recovery scan, allowing an active
  dashboard session to heal a DHCP change without deleting the saved board.
  Host policy tests cover address/port changes and recovery-trigger states.
- Kept Wi-Fi credential replacement available while the panel is automatically
  reconnecting. Only an explicit connection submission disables the Connect
  action; a stale network or changed router password can no longer trap the user
  behind the retry state. Background retry events also no longer dismiss the
  keyboard while the user is correcting credentials. The UI transition policy
  is host-tested.
- Changed the reconnect screen's Change network action to open Available
  networks and start a fresh scan instead of incorrectly opening manual
  credential entry.
- Raised the Wi-Fi wizard's long header-state badge slightly after physical
  review showed `OFFLINE` sitting low; shared accepted header geometry is
  unchanged.
- Prevented an ESP-IDF flash-cache assertion when saving the theme. NVS flash
  writes now run on the existing internal-RAM persistence-task stack; ESP-IDF
  cannot safely disable the flash cache while the calling task stack is in PSRAM.
- Add board and Dashboard boards no longer show a hard-coded `ONLINE` header.
  Their badge follows the current panel Wi-Fi state without replacing the page's
  discovery or saved-board status text.
- Restored dashboard selections no longer disappear merely because a saved device
  has not reconnected yet. They retain a truthful disabled `Offline` presentation
  until current device data replaces the cached model.
- Added a metadata check that rejects a stale generated Light-mode logo asset.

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
  D1L/D1Pro target information, and an appearance row.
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
