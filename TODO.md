# EasyIot-Panel To Do

- Owner: Alexandru Hauzman
- Updated: 2026-12-08
- Current checkpoint: v0.3.5

## Working rules

- Finish and hardware-test one communication gate before expanding the product.
- Move completed work to `Done`; do not erase the evidence.
- Create a new version only for a coherent tested milestone or meaningful bundle of
  changes, not for every edit.
- Batch related UI/protocol work into one tested image and one flash per panel;
  do not reflash both panels for every small wording or spacing adjustment.
- Never put passwords, authorization headers, device secrets, full SSIDs, or private
  account information in this file, logs, fixtures, commits, or screenshots.
- Never modify the existing EasyIot firmware API without explicit approval.
- After the current dashboard-restoration gate, focus the next product phase on
  the menu/UI cleanup first and the secure captive portal second. Keep them as
  separate tested slices so UI regressions cannot hide provisioning/security
  failures.

# Active milestone: one device, one truthful actuator

## Current hardware checks

- [ ] Review the phone-app-inspired UI on D1S. Check Home in both themes with
  live controls and local readings, the Wi-Fi and reconnect indicators, long
  board names, My boards / Add board tabs, and dragging between fixed positions.
  Dark and Light switching passed on D1S. The new Wi-Fi icon still needs a
  physical check.
- [x] Boot the shared `v0.3.3+42` image and connect the D1S to Wi-Fi.
- [x] Check the D1S local sensor link in **Settings → Diagnostics**. It reported
  `RP2040 LIVE 4/4`, confirming all four channels are fresh.
- [x] Confirm the D1S opens Dashboard after reconnect with zero saved controls.
  All four local sensor readings and **Add board** are visible.
- [x] Confirm Back from discovery returns to the empty Dashboard with sensor
  readings still visible.
- [x] Confirm a change from iOS or the board UI while **My boards** is open
  reaches Dashboard. After a restart the D1S rejoined saved Wi-Fi in about
  6.5 seconds and restored both live boards with two controls each.
- [ ] Verify a D1S-originated command on the physical board and its WebUI or iOS.
- [ ] Check a saved board with zero controls, long labels, and scroll position
  across refreshes. The D1S showed two live boards with two controls each.
  The host touchscreen test now covers nine controls, late scans from another
  network, changed device addresses, and Cancel during a discovery refresh.
  Open a removal confirmation, let discovery refresh, then verify
  the dialog still refers to the same board. Cancel if removal is unnecessary.
- [ ] On D1S, drag control 6 across two occupied tiles to slot 1. Check that
  only 1 and 6 swap. Drag outside the grid to cancel, then save and reopen.
  The host test exercises both gestures through the LVGL pointer driver.
- [ ] Retest display, touch, Wi-Fi reconnect, and one saved control on the D1L
  with this shared image.
- [ ] Retest the shared image on D1Pro when a working touchscreen is available.
  The old D1Pro still has no touch after restoring Seeed's factory firmware.

## Discovery and endpoint setup (P1)

1. [x] Flash and visually validate the new discovery screen on the connected D1Pro.
2. [x] Confirm the D1Pro discovers the same local EasyIot devices observed from
   macOS, without logging mDNS TXT data that may contain private network details.
   One bounded retry now heals a missed zero-result multicast query; repeat scans
   on hardware before calling intermittent discovery fully reliable. One scan
   found all currently responding boards after they had been restarted, but this
   does not prove long-term responder health.
3. [x] Keep saved boards visible after a zero/partial discovery result, explicitly
   marked `NOT DISCOVERED`, and allow a truthful reconnect attempt through their
   last authenticated local endpoint. The redacted UI snapshot cannot contain
   usernames or passwords; hardware validation remains pending.
   Add board now refreshes mDNS on entry, and a discovered IP/port change bypasses
   cached session reuse. Persist the replacement endpoint only after authenticated
   identity confirmation. D1Pro hardware now shows the board's changed IP and it
   matches the Onofre iOS app. Stale rows are suppressed during new scans, and
   offline/SSE interruption starts a 30-second-rate-limited recovery scan so the
   dashboard can heal DHCP changes. A controlled D1Pro restart restored Wi-Fi in
   about three seconds and all saved controls returned with their actual ON state
   without a credential prompt. Automatic recovery after another live address
   change remains the final endpoint-refresh hardware gate.
4. [ ] Diagnose the EasyIot-board mDNS responder before proposing a source change.
   On the next failure, compare the panel scan with a simultaneous macOS
   `_bhonofre._tcp` browse before rebooting the board. Current EasyIot source does
   refresh mDNS after Wi-Fi reconnect, but an `MDNS.begin()` failure is not retried
   until another reconnect and there is no responder-health refresh while Wi-Fi
   remains up. This is a plausible cause, not yet a proven root cause.
5. [x] Make one discovered-device row selectable using hardware ID plus hostname/port;
   never use the displayed device name as identity.
6. [x] Add bounded manual hostname/IP and port entry for networks where mDNS fails.
   A D1Pro serial backtrace exposed and localized a null header-badge dereference
   when Host/Port first received focus; the view now registers its badge and the
   shared input callback fails safely when no badge exists. Repeat Host/Port entry,
   Continue, and a real-device connection on hardware before closing the complete
   manual-route acceptance gate. Background restored sessions are now prevented
   from impersonating or dismissing this foreground login; exercise that overlap
   with at least one saved dashboard board active during the manual test.
7. [ ] Add a deliberate way to return to Wi-Fi setup without accidental credential
   deletion. Settings already provides the deliberate Wi-Fi route, and forgetting
   the network now requires an explicit warning/confirmation; keep open until the
   confirmation and resulting setup flow are hardware-tested.
8. [ ] Do not add mobile-style `ADOPT ALL` until Bruno's account/backend contract
   is available and authorized. Board WebUI credentials are local API credentials,
   not Onofre account credentials. Until then, save boards individually after a
   verified local `/config` response and never label that operation `Adopt`.

## Local authentication and configuration (P1)

- [ ] Hardware-test bounded restore recovery when a board returns transient
  HTTP 409. The panel now mirrors the EasyIot WebUI's 120 ms cadence for at most
  two seconds without retrying its own eight-session capacity failure. Reproduce
  the former home-profile `BUSY` case and confirm recovery without restarting
  the panel; retain the final BUSY state if contention lasts past the bound.
  Diagnostics now counts only requests that encountered 409 and subsequently
  reached a successful HTTP response within the bound, allowing this rare gate
  to be observed without exposing the endpoint or credentials.

1. [x] Add masked per-device local HTTP username/password entry. These credentials
   are separate from the OnOfre mobile account unless Bruno's API proves otherwise.
   Permit both fields to be blank when debug firmware returns `/config` without an
   authentication challenge; a production board's 401 must remain `AUTH FAILED`.
2. [x] Store up to eight successfully authenticated device credential sets in a
   separate versioned NVS namespace, keyed by authenticated hardware ID; never log
   or place credentials in UI status messages. Hardware-test automatic reconnect
   and persistence across a panel reboot before release.
3. [x] Fetch authenticated `GET /config` outside the LVGL thread with strict response
   size and timeout limits.
4. [ ] Distinguish 401 authentication failure, 409 busy, timeout, DNS failure,
   connection refusal, malformed JSON, and unsupported feature data. The software
   path now categorizes all of these independently using ESP-IDF TLS resolver,
   HTTP/socket timeout, and `ECONNREFUSED` evidence; an unclassified transport
   error remains truthfully `OFFLINE`. Commands remain `UNCONFIRMED` on every
   transport failure. A valid board with no supported dashboard feature now uses
   an explicit `UNSUPPORTED` state rather than generic protocol error. Host tests
   and the ESP-IDF build pass. Keep open until
   D1Pro hardware confirms `NAME ERROR`, `TIMEOUT`, and `REFUSED` through manual
   endpoints without saving a bogus board, then repeat representative failure
   behavior on D1L. Office D1Pro serial evidence on `v0.3.3+35` captured one
   board repeatedly returning HTTP 200 with the declared 1960/1961-byte
   `/config` length but 132-150 embedded NUL bytes already present in two
   ESP-IDF `HTTP_EVENT_ON_DATA` callbacks, beginning at an event boundary inside
   `wifiMask`. The panel rejected the body and preserved verified state. Current
   EasyIot source owns a serialized payload before sending, so determine the
   affected board firmware and reproduce its raw response before assigning the
   defect to the panel, ESP-IDF Digest transport, or board server.
5. [x] Validate mDNS identity against authenticated `chipId`/`hardwareId` before
   trusting or persisting the endpoint.

## One actuator and truthful state (P1)

1. [x] Show exactly one supported actuator keyed internally by stable ID. Keep the
   stable ID out of the normal user-facing control card.
2. [x] Send `POST /actuators/control` from the network/session task with one command
   in flight at a time.
3. [x] Keep the last confirmed state visible while a command is pending; never show
   the requested state as successful merely because HTTP returned 200.
4. [x] Confirm actual state through an SSE event for the stable ID or a fresh
   `/config` snapshot; show `UNCONFIRMED` on timeout or contradiction.
5. [x] Add bounded incremental SSE parsing tests for chunk boundaries, CRLF/LF,
   heartbeats, multiline data, stable event IDs, and oversized input.

## Recovery and hardware gates (P1)

- [ ] Repeat dashboard/profile save, board removal, timezone/theme/display save,
  and Diagnostics inspection after raising the internal persistence and UI-event
  task stacks.
  Physical evidence on the prior D1Pro image showed only 24 bytes of lifetime
  `storage` headroom, then only 244 bytes for `ui` after the storage correction.
  The next image exposed `session` at 292 bytes. The corrected candidate uses
  7168, 6144, and 8192 bytes respectively and logs all safe task-name/headroom
  measurements when the floor is violated. Display, timezone, and dashboard-order
  saves now leave the lowest measured task at `wifi 1104 B`, passing the 1024-byte
  floor for that workload. Keep open for saved-board removal and the separate
  access-point off/on recovery path; 1104 bytes is not generous Wi-Fi margin.
  On exact `v0.3.3+35`, full board removal/re-add plus dashboard, theme, timezone,
  and display saves completed without a low-stack warning. Diagnostics retained
  about 68/58 KiB internal free/largest heap and reported roughly 22 KiB aggregate
  measured stack headroom with `env_ui 1180 B` lowest. Saved-board removal is
  accepted; keep the item open only for the separate AP off/on workload and its
  narrow 156-byte margin above the current floor.
  A later home-network cold boot exposed that the saved-network scan/selection
  path was deeper than the office direct-reconnect path and overflowed the
  Wi-Fi manager's 6144-byte stack. Serial captured the exact `panel_wifi` stack
  overflow. The task now has 8192 bytes; exact `v0.3.3+36` completed a controlled
  home restart, reused the saved credential, obtained DHCP, and remained stable.
  After normal home-dashboard use, Diagnostics reported `env_ui 1168 B` as the
  new minimum, so Wi-Fi is no longer the limiting task and the measured floor
  still passes. The D1Pro then completed the explicit AP off/on gate without a
  panic or panel restart and controlled a saved board ON/OFF after automatic
  DHCP recovery. D1L parity remains open.

1. [ ] Validate corrected wrong-Wi-Fi-password behavior on D1Pro. The software
   now provides separate method, Scan/select, Manual credential, and interruptible
   Connecting/Change-network screens. Authentication or connection failure returns
   to masked credential correction; automatic `RECONNECTING` never blocks a new
   submission. Change network returns to a fresh scan; Manual entry remains a
   separate deliberate route. Do not use Wire Cutter's separate-ESP transport or its opaque
   one-minute wait. The future captive portal must share the same backend state
   machine and must not remove this touchscreen recovery path. Keep open until
   wrong-password, rescan, manual/open-network, forget confirmation, reboot
   persistence, and AP off/on recovery pass on D1Pro and then D1L. D1Pro now
   confirms scan/select/correct-password connection and saved-network recovery
   after a controlled restart (IP acquired in about 4.1 seconds). A deliberate
   wrong-password attempt followed by corrected credentials also recovered and
   connected successfully on D1Pro. A later first-restart test exposed a distinct
   false recovery path: an ESP32 boot-time authentication-class disconnect opened
   phone setup even though the saved credential remained valid and the next boot
   connected. The corrected policy now requires bounded consecutive failures.
   Two controlled D1Pro restarts did not start the portal, including one that
   reproduced `Association refused temporarily`; confirm final online recovery,
   then repeat the same gate on D1L before closing this item. Moving the panel
   between home and office exposed that schema 1 retained only the last successful
   network, so adding home necessarily overwrote office. The current schema-2
   candidate keeps four bounded credentials, reads schema 1 without destructive
   migration, chooses the strongest visible saved network at boot, and removes
   only the active network when Forget is confirmed. Host tests and the firmware
   build pass. D1L now also passes the deliberate wrong-password correction gate:
   the failed attempt opened correction, the corrected password connected without
   the former credential-save failure, and a controlled reset reused it without
   reopening setup. Hardware must still add office once, retain home, cold-boot
   successfully on each LAN, and complete the D1L AP off/on recovery gate.
2. [ ] Turn the access point off and on; verify visible backoff and recovery without
   rebooting the panel. A software audit found that a boot-time saved-network
   scan with no visible match opened setup but scheduled no later scan, so an
   access point returning afterward could leave the panel stranded. The current
   candidate keeps bounded saved-network scans running, including after the
   temporary phone portal expires, and host-tests its one/multiple-network retry
   decisions. Hardware-test both ordinary live link recovery and the stricter
   cold boot while the access point is off, followed by access-point return with
   no second panel restart. D1Pro ordinary AP off/on is accepted: serial evidence
   showed no panic/reboot, DHCP returned automatically, and a saved dashboard
   control worked ON/OFF afterward. The cold-boot-with-AP-off case and D1L parity
   remain open.
3. [x] Unplug/reboot the EasyIot device; verify offline/reconnecting/stale states and
   automatic recovery. On modified D1Pro `v0.3.3+35`, one board displayed
   `STREAM ERROR` and rebooting that EasyIot board did not restore its session;
   recovery required restarting the D1Pro as well. The shared USB disturbance
   also disconnected/rebooted the D1Pro during the attempted observation, so the
   original stream failure category was not captured. Reproduce with independent
   board power and serial monitoring before closing this gate. A source audit
   found a separate concrete restoration defect: malformed boot-time `/config`
   was labeled `STREAM ERROR`, installed no active session, and same-IP mDNS
   reconciliation then refused to requeue it. The current candidate distinguishes
   `CONFIG ERROR`, retries only transient automatic-restore failures with capped
   5/10/20/30-second backoff, and requeues any discovered saved board that has no
   active session. D1Pro hardware then restored the complete dashboard and the
   affected EasyIot board without another panel restart. Authentication/identity
   failures remain terminal by tested policy rather than retrying continuously.
   A persistently malformed saved-board response now stops after four delayed
   restore attempts instead of continuing at 30-second intervals forever; a new
   manual/discovery request can still start a fresh bounded attempt. Host policy
   tests pass. Hardware then captured the affected board's fourth malformed
   response, the explicit automatic-restore stop, and no fifth retry during the
   following 45 seconds. A healthy dashboard control still completed ON and OFF,
   accepting the malformed-response retry-bound sub-gate.
4. [x] Physically change the actuator outside the panel and verify the panel follows
   the actual SSE/config state.
5. [ ] Complete the shared-image model checks listed under Current hardware checks.
6. [x] Measure the intermittent short SSE reconnects seen on D1Pro after the
   schema-3 recovery test. The small amber refresh icon clears automatically and
   two boards continue synchronizing, but recurring reconnects are real transport
   churn. Record frequency and disconnect category before changing retry timing or
   suppressing the truthful indicator. Read-only EasyIot source inspection proved
   `/events` has no heartbeat and transmits only actual feature changes, while the
   panel used a 60-second ESP-IDF read timeout and failed to reset retry backoff
   after a successful stream. The compatibility fix silently and immediately
   reconnects only a stream that had already reached LIVE, resets its backoff, and
   keeps real replacement-connection failures visible. A multi-board soak still
   showed one full quiet-stream reconnect roughly every minute per staggered
   session. The next candidate extends the application read bound to five minutes
   and uses explicit TCP keepalive probes (20-second idle, three 10-second probes)
   so dead peers remain bounded without repeated Digest reconnect pressure.
   D1Pro serial hardware testing passed two consecutive five-minute quiet
   intervals without HTTP timeout, peer reset, false offline, panic, watchdog, or
   reboot. On this exact image, a D1Pro ON command reached the controlled device,
   and a subsequent external OFF change updated the D1Pro correctly with no serial
   error. The D1Pro quiet-stream and bidirectional synchronization gate is passed.
7. [ ] Hardware-test board reachability confirmation across office/home LANs.
   Background authenticated metadata refresh now tolerates one unreachable result,
   publishes OFFLINE after two consecutive failures, and publishes recovery after
   the next successful authenticated refresh even when config is unchanged. Valid
   SSE stream traffic is newer reachability evidence: it clears pending failures
   and invalidates a slower in-flight failure so a live board cannot be hidden by
   stale `/config` evidence. Verify that a genuinely unplugged board disappears
   without deleting selections and returns automatically; also leave an active
   board online through several refresh intervals and confirm it never false-hides.
   During the first D1Pro attempt, a reachable board's WebUI remained usable but
   repeated authenticated `/config` responses failed JSON parsing, including
   after panel restart; this blocked a clean offline/recovery result. Safe serial
   diagnostics proved that the received and declared lengths match, while later
   HTTP data events already contain 138 raw NUL bytes. An exact pre-morning panel
   A/B image fails identically, so the current reachability work is not the cause.
   EasyIot v9.198 sends this endpoint through a pretty-printed temporary `String`;
   its older streaming `AsyncJsonResponse` path is the leading fix. Do not weaken
   the panel parser or delete NUL bytes. A recoverable ESP8266 A/B test of the
   direct streaming response retained the board configuration and passed D1Pro,
   WebUI, and iOS bidirectional control plus a short background-refresh soak with
   no malformed-config/NUL recurrence. The exact original board flash was restored
   and all temporary source/images were removed. This supports the response-path
   hypothesis but does not prove it because the original failure is intermittent;
   require a longer candidate soak before proposing a permanent EasyIot change. A subsequent
   controlled reflash of unchanged panel v0.3.1+19 preserved NVS and restored all
   saved office boards as online without restarting those boards; no config,
   authentication, or stream error appeared in the first 45 seconds. Keep open
   because this short clean boot does not disprove the earlier intermittent
   corruption or satisfy the multi-interval soak. Immediate bidirectional state
   testing also passed: D1Pro ON propagated to the physical board and iOS, then
   iOS OFF propagated back to the D1Pro with the correct actual state. The longer
   soak then reproduced board-side response corruption (63-89 NUL bytes already
   present in incoming HTTP events), so the gate remains failed despite the clean
   restart. Background metadata refresh now makes only one request on malformed
   data; foreground setup/command confirmation retains its one bounded retry.
   This reduces avoidable load without accepting corrupt JSON or disturbing a
   healthy SSE session.

# After the proof of concept

## Current product focus: UI shell and layout (P1)

The next visual pass covers Home, the menu and the firmware update indicator.
Use the phone app as the reference for spacing, active controls and update
colors in both themes. Compare with the D1S screen at its actual 480x480 size.

Use **My boards** on D1S build `0.3.5+66` as the layout reference when
revisiting lists that open a detail screen. Keep the name and identifying
information in the row, show connection issues when relevant, and put actions
inside the detail screen. Back returns to the list. Hardware-check the compact **Add board** results list and the larger **Choose
controls** rows together on the D1S. The 480×480 simulator verified five
visible discovery rows, scrolling, both themes, and preserving checked
controls when filling the last Home slots.

1. [ ] Finish a coherent 480x480 navigation shell for Dashboard, Devices, Wi-Fi,
   and Settings, using the verified OnOfre/EasyIot visual language. The 2026-08-25
   software pass aligns the branded header, section rules, action rows, forms,
   scrollbars, selector controls, and card-based Diagnostics; keep this open until
   the complete flow is accepted on both physical panels. The newest unflashed
   pass adds 58-pixel navigation cards, 38-pixel icon plates, a 50-pixel close
   target, larger visible header symbols, a dedicated Wi-Fi glyph, and a cleaner
   `x of y selected` control chooser. Hardware review must confirm the Wi-Fi icon
   is visible in both themes and that the drawer and selector remain comfortable
   to touch without clipping. The first photo proved the font-based Wi-Fi glyph
   sat too low against the divider; a code-native replacement now needs physical
   alignment and online/offline-colour acceptance. The photographed Settings
   screen also received a compact spacing/copy pass without reducing its
   58-pixel touch rows; verify the final Diagnostics row has comfortable bottom
   clearance and every description remains readable. D1Pro review confirmed that
   `Free heap`, `Last issue`, and `Dashboard` should move upward inside their
   cards; the grouped UI refinement now does this in software and awaits the
   next combined D1Pro/D1L visual review. The clearer Dashboard, Arrange controls,
   Add board, My boards, and Settings drawer copy plus its board routes, Back
   behavior, and close action are now physically accepted on the connected panel.
2. [x] Establish reusable header, card, spacing, typography, scrolling, and status
   patterns before adding more protocol feature families.
3. [ ] Hardware-test the complete navigation and touch flow on D1Pro and D1L,
   including long labels, empty/loading/error states, back navigation, drawer
   overlay/close behavior, all four drawer routes, and control-selector scrolling.
4. [x] Refactor the current UI into focused modules for shared widgets, startup,
   Dashboard, Devices, manual/local login, feature selection, Settings, and
   Diagnostics; keep networking outside the LVGL thread. Continue this boundary
   as new screens are added.
5. [ ] After this UI baseline is accepted, resume multi-device aggregation,
   additional sensors/valves/covers, diagnostics, and visual refinements.
6. [ ] Run a measured responsiveness pass after the navigation/layout baseline is
   accepted. Capture touch-to-feedback latency, screen-transition time, LVGL task
   and heap pressure, command-confirmation latency, and background network work;
   fix measured bottlenecks without optimistic UI state or decorative animations
   that conceal delays. Re-test with the maximum supported dashboard/session load.
7. [ ] Hardware-gate internal-memory stability with eight saved sessions after a
   cold boot: no I2C command-link allocation failures, mDNS allocation failures,
   socket-creation failures, panic, or watchdog; record internal free and largest
   blocks after restore and after a long idle before accepting the current limit.
   Diagnostics now exposes both internal-memory measurements and `active/8`
   session usage without logging device identities; its final 480x480 layout and
   the soak measurements remain hardware gates. The current candidate moves only
   bounded, zero-initialized, normal-task scratch state into the panels' required
   PSRAM and adds a build-time memory budget check. Static shared D/IRAM margin
   increased from 124,641 to 192,729 bytes; the first D1Pro boot improved internal
   free RAM after session initialization from roughly 46 KiB to 114 KiB. Do not
   close this item until the restored dashboard, controls, D1Pro sensors, eight
   concurrent sessions, and a long idle are physically accepted.

8. [ ] Hardware-check **Settings → Display & menus → Return to Home after**.
   Off (default), 5, 15, and 30 seconds are implemented independently of
   backlight sleep. The LVGL simulator verified the touch reset, idle return
   and protected screens. On D1S 0.3.5+73, five idle seconds returned to Home
   from Settings with all dashboard controls visible. On the next D1S build, check
   Wi-Fi, Time and Add board return while Arrange controls stays open.
   Check both timers after a power cycle and
   confirm the first touch on a sleeping display only wakes it.

## Selectable dashboard (P2)

0. [ ] Separate device discovery from dashboard management with a compact
   `DISCOVER` / `DASHBOARD` segmented view. `DISCOVER` owns mDNS scan, manual
   endpoint entry, and an explicit Connect action. `DASHBOARD` lists authenticated
   saved boards. Tapping one opens its details and selection/removal actions.
   Tapping a saved/active dashboard board must never silently route through the
   credential form; request credentials only when authentication is genuinely
   missing or rejected. Keep removal recoverable and require confirmation.
   The split `ADD BOARD` / `MY BOARDS` views and main navigation drawer are now
   implemented. A recoverable removal confirmation now makes the scope explicit:
   dashboard controls are removed, while the board and saved login remain. Keep
   this item open until the complete touch/layout flow is accepted on hardware.
   A separate red, confirmed `Remove saved board` action now removes the board
   endpoint, locally stored credentials, dashboard selections in every saved
   network profile, and cached session state together. The deletion is journaled
   across the device and dashboard NVS partitions so a restart completes an
   interrupted operation rather than leaving orphaned secrets or selections.
   Host tests, source/security checks, and the ESP-IDF build pass. D1 hardware
   testing accepted both removal scopes: the amber action removed only dashboard
   controls; the red action removed the saved board, exposed it again under Add
   Board, required credentials on re-add, and restored the re-added board and
   controls after restart. Keep the broader item open for the remaining complete
   device-management touch/layout acceptance. Earlier hardware review found
   the `LIVE` badge overlapping the eye action in My boards. The compact row
   now shows connection issues beside the name.
   Both removal actions live in the selected board’s details, where confirmations
   use its hardware ID even if a background scan reorders the list. Unchanged live updates leave the list alone and
   actual state still reaches Dashboard. Add board retains the latest scan
   across screens and distinguishes searching, failure, and zero new boards.
   Verify these flows using the current D1S hardware checklist.
   The drawer is now focused on
   Dashboard, Add board, My boards, and Settings; duplicate Wi-Fi and
   Diagnostics routes were removed because both already live under Settings. The
   header Wi-Fi icon remains status-only until physical evidence justifies a direct
   recovery shortcut; Diagnostics is not a primary quick action.
1. [x] Add a management list of discovered/saved devices; do not place every saved
   device on the dashboard automatically. New-board features now start unchecked,
   save returns to board management, and dashboard membership remains an explicit
   per-feature choice. A future `Add all` convenience action may be added without
   changing this opt-in default. A user with four boards must be able to show only
   three boards—or only selected controls from those boards—without deleting the
   fourth board. Hardware acceptance of the revised flow is pending.
   The main grid now filters only explicitly offline sessions while panel Wi-Fi
   is online; selections remain saved and an OFFLINE header indication remains.
   Hardware-test disappearance, automatic reappearance, and no deletion after a
   panel reboot or change to another LAN.
   `Add board` now filters already-saved hardware IDs; verify that only genuinely
   new mDNS discoveries appear while every saved board remains manageable in the
   Dashboard tab.
2. [x] Let the user select individual features using device hardware ID plus feature
   stable ID and persist the selection locally.
   A supported control can be selected from anywhere in the 64-feature catalog.
   The chooser also provides capacity-aware `Select all` and `Clear all`
   conveniences. These change only the local dashboard selection and must never
   be labelled or treated as mobile-account adoption.
   Allow an optional short dashboard label for long names. Names currently use a
   fixed readable 16 px single line with ellipsis; never shrink below that size, and
   never use the display label as control identity.
3. [ ] Build a compact two-column EasyIot WebUI-style grid with roughly four primary
   touch controls visible without scrolling.
   Use the current provisional fixed 148x88 tiles in a three-by-three grid. Revisit
   width only after several real controls are rendered together. After fixed-size
   hardware acceptance, consider a Settings choice for Compact, Large, or Auto.
   Physical D1Pro inspection shows a fourth 3-card row can fit (12 controls total).
   The preferred D1L layout may use that fourth row for 12 controls because D1L
   is not currently proven to provide the D1Pro CO2/tVOC sensor set. Do not infer
   the model from missing sensor frames: a D1Pro with a disconnected or failed
   sensor path looks the same. Keep an explicit persisted 9/12-control layout
   option available to either model unless a reliable hardware identifier is
   proven. An alternative compact mode may place any validated local readings as
   small header icons/text instead of reserving the full bottom environment strip.
   Physically test whether D1L can accept the external temperature/humidity sensor
   before advertising that capability.
   Raise the registry/UI capacity only after the eight-session reconnect/long-idle
   gate passes; include schema migration, selection-limit, stack/heap, and touch
   acceptance rather than changing layout alone.
   Diagnostics now measures lifetime stack headroom for nine persistent
   project-owned internal-stack tasks. Exercise discovery, device restore,
   control/reconciliation, persistence, theme/settings, Wi-Fi recovery, and
   sensor hot-plug before using those values to resize or relocate any stack.
   The aggregate excludes ESP-IDF system tasks and PSRAM-backed session tasks and
   is evidence, not immediately reclaimable capacity.
   Add a persisted dashboard visibility option to hide controls whose owning
   board is currently offline without deleting their saved selections. Hidden
   controls must return automatically in their original order after confirmed
   reconnection; Settings/My boards must still expose them so the user can
   distinguish a temporary outage from an intentionally removed control.
   Home testing exposed a capacity defect in the current implementation: offline
   office selections remain in the global nine-entry registry, so seven preserved
   office controls leave room for only two home controls even though the office
   tiles are hidden. Separate the durable saved-control pool from the active
   nine-position dashboard. Prefer explicit network/location dashboard profiles
   with independent order and automatic selection only from a stable, non-logged
   local network identity; do not delete offline selections or use a nondeterministic
   "first nine online" rule. Define same-SSID behavior and migrate schema 3 before
   changing the limit. The schema-6 candidate now provides four SSID-identity
   profiles with nine independent positions each and authenticated legacy
   assignment in a dedicated 64 KiB dashboard NVS partition. Keep this item open
   until home migration/capacity, reboot persistence, and false-OFFLINE hardware
   gates pass. Office return is now physically accepted: starting the D1Pro on
   the office Wi-Fi restored the saved office boards automatically without
   replacing the home profile. Home return now also restored the previously saved
   home board and dashboard automatically. One board initially remained `BUSY`
   until the D1Pro was restarted; capture safe serial evidence on recurrence and
   prove bounded recovery without a panel restart before closing the profile and
   reachability gates.
4. [ ] Add category filters, rooms/groups, ordering, and favourite editing.
   Ordering must use an explicit `Arrange controls` mode available from the side
   menu, with long-pressing a dashboard tile as a shortcut into the same mode.
   Treat all nine cells of the fixed 3x3 dashboard as persistent drop targets,
   including empty cells. With five saved controls the user must be able to place
   a control directly in positions 6-9, and Save/reboot must preserve those gaps;
   do not compact controls back toward position 1. This requires an explicit
   stored slot identity and schema migration, not a UI-only placeholder.
   Disable normal control commands while arranging, provide explicit Cancel and
   Save actions, and persist the final order by device hardware ID plus feature
   stable ID only when Save succeeds. Cancel must restore the original order.
   The fixed-slot ordering slice is now implemented and host-tested: empty cells
   remain available, occupied-cell drops swap, and schema-5 compact records
   migrate into schema 6 without inventing gaps. D1Pro has now retained the saved
   arranged dashboard across two restarts. Keep this combined item open for
   occupied-cell swap, Cancel, D1L persistence, offline-tile, and
   accidental-command hardware gates, then add categories, rooms/groups, and
   favourite editing separately.
5. [ ] Keep explicit offline, reconnecting, authentication-failed, pending, stale,
   and command-unconfirmed text/icons; colour alone is insufficient.
6. [ ] Add a Settings theme selector for WebUI-style dark and light modes and
   persist the choice locally. Keep all semantic status colours centralized so
   both themes retain readable contrast. The complete semantic palette, Settings
   toggle, asynchronous versioned-NVS save, truthful save failure, and host tests
   are implemented. Keep open until both themes and reboot persistence are
   accepted on the physical D1Pro and D1L.
   D1Pro hardware confirms that the corrected internal-stack NVS save switches
   live to Light mode without restarting. Software now replaces the temporary
   dark logo plate with a generated transparent light-background variant of the
   official asset and separates readable dark-green action text from a brighter
   lemon ON border/icon and stronger ON surface. Reboot persistence and physical
   acceptance on D1L are still unverified; the revised Light-mode logo and ON
   treatment are visually accepted on D1Pro.
   Add the same direct theme-toggle behavior as the verified EasyIot WebUI using
   one compact dashboard-header button immediately before the clock. Show a sun
   while Dark is active and a moon while Light is active so the icon communicates
   the destination theme. Retain the full selector in Settings, preserve the
   existing asynchronous truthful save behavior, and do not displace health,
   Wi-Fi, clock, or menu information.
   D1Pro hardware now confirms that both dashboard shortcut directions work.
   In the later visual-polish pass, enlarge the visible menu and sun/moon glyphs
   without shrinking spacing or sacrificing their already adequate 44-46-pixel
   touch targets. Review the vertical brand divider after the logo at the same
   time; do not mix that cosmetic decision into reliability work.
   Later, add an optional `Automatic` mode that changes theme from a persisted
   local schedule only when the panel has valid local time. Keep manual Dark and
   Light choices available as overrides, define behavior across reboot and invalid
   time explicitly, and never require internet time. Do not promise ambient-light
   switching unless suitable hardware is verified on both D1L and D1Pro.
7. [ ] Add a saved manual screen-orientation setting for installations where the
   USB plug/cable requires the panel to sit differently. Support only orientations
   proven safe on both D1Pro and D1L, and rotate display content and touch mapping
   together; test all four corners after every supported rotation.
8. [ ] Complete the compact dashboard/header clock. The pinned Seeed SDK exposes
   no battery-backed RTC driver. With explicit approval, the panel now starts a
   non-blocking `pool.ntp.org` client and keeps every local control path independent
   of it; unreachable NTP leaves the header at `--:--`. Settings provides six
   persisted timezone presets with current DST rules and truthful save failure.
   D1Pro hardware confirms NTP acquisition and correct Bucharest conversion.
   Keep open until timezone persistence across a power cycle, the Time-screen save
   interaction, and offline-control independence are hardware-tested. Later let the captive portal
   transfer browser time as a local fallback; public NTP must never become required.
9. [x] Persist a credential-free presentation cache for selected dashboard tiles
   (device hardware ID, feature stable ID, last verified display name, and verified
   visual family). On boot, render cached selections immediately as explicitly
   offline until authenticated `/config` refreshes them. Dashboard schema 3 stores
   only bounded non-secret presentation metadata and migrates schema 1/2 identities
   without inventing labels. A successful authenticated config backfills or refreshes
   names and verified feature type by hardware ID plus stable ID. Unsupported or
   corrupt cache records fail closed, and stable IDs are never used as fake labels.
   Hardware acceptance must still prove schema-2 migration, cold-boot rendering,
   reconnect replacement, and bounded memory use with nine selected features.
10. [ ] Improve saved-device endpoint metadata. Numeric saved endpoints now render
    as `IP`, other endpoints as `Hostname`, and nonstandard ports remain visible.
    Device schema 3 migrates schema-2 records and stores the bounded mDNS firmware
    string only after a successful authenticated hardware-ID match. Discovered
    firmware is current; offline stored firmware is explicitly `last verified`,
    and migrated records remain `FW unknown` until authenticated again. Keep open
    until migration, current discovery, offline display, and firmware refresh are
    accepted on hardware.

## Devices and features (P2)

1. [x] Before multiple devices, render every supported binary control returned by
   the currently connected device (bounded to the dashboard capacity). Keep a
   separate stable ID, confirmed state, status, and LVGL tile handle per control;
   route SSE/command confirmation only to the matching tile. Software support and
   host tests cover nine controls; both returned switches are visible and independently
   controllable on the D1Pro and D1L, with matching updates on both panels and iOS.
2. [x] Add multiple concurrent device sessions with bounded resource ownership.
   The implementation caps active devices at eight, matching the saved-device
   registry, and routes every command and event by
   hardware ID plus stable ID, serializes HTTP work through one bounded worker, and
   owns one SSE task per active slot. Multi-board behavior still requires hardware
   validation before release.
   A bounded round-robin metadata refresh now checks one active board every 15
   seconds because the current SSE API does not announce renamed features. It
   publishes only changed snapshots. EasyIot HTTP 409 means its non-blocking
   feature-access lease is busy; background refresh now defers that response
   silently without replacing Diagnostics, while foreground BUSY handling remains
   explicit and bounded. Multi-device soak testing remains required before release.
3. [ ] Add every verified EasyIot feature family with family-specific behavior.
   A garden board must show every returned `GARDEN_VALVE` independently (four
   valves when four are configured); the parser has a regression fixture, but a
   real garden board still needs hardware validation. Add remote EasyIot climate
   sensors next as non-clickable tiles: DHT/SHT4X can return JSON temperature plus
   humidity, while DS18B20 returns JSON temperature. Initial `/config` may omit a
   live sensor state, so show `Waiting for data` until SSE supplies it. Add covers,
   garage, security, energy, garden sensors, and level sensors only after their
   distinct command/value/unit semantics are verified.
   Add a centralized icon mapping from verified feature type/family to licensed
   LVGL/custom symbols (for example bulb, outlet, climate, cover, and warning).
   Never infer type from the user-facing feature name.
   Use the Onofre phone app as the reference for distinct socket, light, and
   cover cards on Home and in the control picker. Give sockets and lights clear
   On/Off states. Give covers Open/Close and show Stop or position only when
   confirmed by the board API. Use the generic switch card when board metadata
   describes a switch without identifying it as a socket. Extend the same
   approach to other verified feature types and check each on real hardware.
   The shared visual classifier and initial switch/light/garden/cover/sensor icon
   mapping are now host-tested; family-specific sensor/cover behavior and custom
   production artwork remain pending. The verified DHT11/21/22, SHT4X, and
   DS18B20 climate subset is now software-complete: selectable read-only tiles
   parse bounded JSON SSE values and start at `Waiting for data`. Keep this item
   open until a real EasyIot climate sensor validates live, reconnect, and offline
   behavior.
4. [x] Add a compact environment area for local temperature, humidity, CO₂, and
   TVOC through Seeed's ESP32-to-RP2040 UART/COBS protocol. Earlier D1Pro testing
   verified readings, independent expiry on hot-unplug, and recovery on replug.
   The D1L reported temperature and humidity with its external sensor attached.
   The current build shows only observed channels. A stale channel keeps its
   position with `--`. The card reports `LOCAL` when all observed channels are
   fresh, `PARTIAL` when some have expired, and `STALE` when all have expired.
   The card stays hidden until the first valid reading. Visual verification of
   the updated layout is pending on D1L and D1S.
5. [ ] Validate the single GX-display image on D1S, D1L, and D1Pro. It uses
   Seeed's D1/D1S profile to skip unused LoRa initialization. Each panel keeps
   its own settings. The D1S first boot and Wi-Fi connection passed. See the
   current hardware checks for remaining acceptance.
6. [ ] Hardware-check the temperature graph. Single-tap opens the graph for
   local and remote temperature readings. Remote tiles still support hold.
   The LVGL simulator verified the 32-sample history, live updates, gaps and
   return to Home. On D1S check a local sensor unplug/replug with the graph
   open and a tap on a real EasyIot board’s climate tile.

## Diagnostics, security, and maintenance (P2)

1. [ ] Add optional developer event tracing for confirmed actuator changes. Show
   the safe display name, confirmed state, verified feature family, and a readable
   command-origin label. Verify EasyIot's source enum before translating raw values
   such as `From: 5`; never guess their meaning, and never log credentials or HTTP
   authentication data. Keep this quiet in the normal user-facing UI. The
   default-off Kconfig path, redacted serial trace, boot identity, source/evidence
   labels, and host policy tests are implemented. EasyIot source verifies that
   `From: 5` is its internal `WEBPANEL` origin, but its SSE payload omits origin;
   the panel therefore reports `Origin: unavailable` and only the proven SSE or
   fresh-`/config` evidence. Keep open until D1Pro hardware confirms enablement,
   boot-mode output, external SSE change, panel-command confirmation, and absence
   of credential/network identity data; then disable it and repeat a smoke test.
2. [ ] Add panel display power management. Use the official top user-button BSP
   callback for manual screen wake/off, keep networking and truthful state updates
   alive while the LCD is off, and add persisted idle timers for dim then off.
   Any touch or top-button press should wake the display without also firing the
   touched actuator. The official BSP exposes binary backlight control; true PWM
   dimming needs separate implementation and hardware validation on both models.
   Binary top-button off/wake, suppressed wake touch, persisted Always-on/30 s/
   1 min/5 min/15 min idle-off presets, state-transition tests, source checks,
   and the ESP-IDF build are implemented. D1Pro proves button off/wake,
   30-second idle expiry, touch wake, and timeout persistence across a full power
   cycle. Keep open until D1Pro explicitly proves the wake touch did not operate
   the underlying tile and live state continuity while dark; repeat on D1L before
   release.
3. [ ] After panel OTA and rollback architecture are proven, investigate whether a
   true ESP-IDF bootloader logo is technically justified. Measure bootloader size,
   display-init duplication, boot delay, corrupted-app recovery, rollback, and
   serial-flashing behavior first. Keep the app-level branded startup screen as the
   production default unless bootloader rendering passes every recovery gate.
4. [x] Split the current UI implementation into focused modules: shared theme and
   widgets, startup, onboarding, dashboard, settings, and device management. Keep
   one bounded public UI controller and avoid duplicating screen state or styles.
   Shared widgets, startup, Dashboard, Devices, manual/local login, feature
   selection, Settings, and Diagnostics now have separate view modules.
5. [x] Add the first redacted diagnostics screen with version, uptime, free heap,
   bounded session/device/dashboard counts, and build-mode status. Keep this safe
   summary always available in Settings. Put verbose developer fields behind an
   ESP-IDF Kconfig/menuconfig option that is OFF by default; never expose
   credentials, authorization data, or full SSIDs in either mode.
6. [ ] Add truthful reconnect count, categorized last error, and RP2040 link health
   after those data sources are explicitly modeled. Do not display placeholders or
   infer RP2040 health on D1L. Wi-Fi and aggregate local-SSE reconnect counts plus
   bounded Wi-Fi/EasyIot error categories are now implemented and host-tested
   without exposing network identity, device identity, credentials, or raw reason
   codes. Valid, range-checked RP2040 sensor frames now provide the separate link
   evidence: Diagnostics remains unchanged on D1L/no-evidence boots, reports the
   number of fresh D1Pro channels while live, becomes stale only after all observed
   channels expire, and recovers on a later valid frame. Keep this open for D1Pro
   live/stale/recovery and D1L absent-status hardware validation.
7. [ ] Decide the physical credential threat model before choosing NVS or flash
   encryption for production.
8. [ ] Add panel OTA. Use published GitHub Releases as the source for version
   and revision metadata. Settings → Updates should show the installed and
   available releases and require confirmation before installation. Compare an
   explicit release revision so development commits do not appear as updates.
   - Settings → Updates and the Home header's FW. label open the release
     screen. An automatic HTTPS check reads public GitHub release metadata,
     compares the exact published build, and shows the release version only
     when newer. A newer prerelease is called a test version. The FW. label
     indicates a newer published build in green after a successful check.
     Check after Wi-Fi connects, then daily, with retries after failures.
     The D1S live check and touch-to-install flow passed. Verify the offline
     behavior on hardware.
   - Verify the two-slot flash layout and rollback on one USB-connected panel.
     The candidate uses two 3,904 KiB app slots at `0x10000` and `0x420000`,
     with 8 KiB of OTA metadata at `0x7f0000`, outside the legacy partitions.
     The Wi-Fi, board credential, and dashboard NVS regions retain their offsets
     and sizes. The one-time migration should verify the legacy partition table,
     then write the bootloader, partition table, first app, and blank OTA metadata
     as separate regions. Confirm that the first app boots from `ota_0` and
     restores settings before writing the other slot. The project USB flash
     tasks now recognize both installed layouts and stage updates on an OTA
     panel’s inactive slot. D1S Flash + Monitor verified the installed +56
     against the signed release, wrote +58 to slot 1, and captured first-boot
     confirmation and UI startup. The user confirmed the saved Home controls
     returned in their usual positions. The user toggled the same control
     from the phone app and from the D1S. Each change appeared on the other
     screen almost instantly.
     The D1S standalone Flash Panel task passed for +60. It verified the app
     in slot 0 and its boot record, and the user reported Home back online.
     On D1S +58, USB readback with the cache bypassed verified all 1,584,640
     application bytes and the embedded SHA-256 at 115200 baud. That run needed
     zero retries. In a separate read-only test, a deliberately dropped frame
     at `0x476a00` recovered on the second attempt. The returned bytes matched
     the build and the panel reported UI ready after restart.
   - Use the public EasyIot-Panel GitHub Releases for the panel's signed OTA
     artifacts. Keep GitHub credentials off the panel. The existing merged USB
     downloads remain available for fresh installations.
   - Publish an app-only OTA image with signed metadata identifying the project,
     flash layout, release revision, size, and SHA-256. Use a panel-specific
     signing key and keep its private half on the publishing machine. Verify
     the signature and image before selecting the inactive slot for boot.
     Confirm the new app after local startup checks for storage, the display,
     and core tasks. A working internet connection or a reachable EasyIot board
     is unnecessary for boot confirmation. Keep saved data readable by the
     previous slot during the rollback window. RP2040 firmware stays outside
     the OTA package.
     Pending first boots now require a fresh display refresh after local
     initialization and have a startup deadline. They defer Wi-Fi request
     processing and dashboard recovery writes until firmware confirmation.
     D1S passed the USB migration with saved Wi-Fi and Home controls preserved.
     A slot 1 boot that missed confirmation was marked aborted and rolled back
     to slot 0. The healthy `0.3.3+51` app confirmed from slot 1 and booted from
     the same slot again after a restart. Checksums verified that USB staging
     preserved the settings partitions and the first app.
   - D1S showed the green firmware indicator and byte-based progress bar.
     The user confirmed the OTA installed 0.3.4. The LCD briefly displayed
     shifted and doubled text during download. On the D1S retest from
     0.3.4+55 to 0.3.5+56, the screen stayed steady through the check and
     download. The user confirmed the installed version and saved boards on Home.
     Review the update colors against the app in the next UI batch.
   - On the Mac, the firmware installer rejected an invalid signature before
     opening the inactive slot. Early EOF and a read error halfway through
     the signed 0.3.5+56 package both aborted the simulated write and kept
     the previous boot selection. A damaged payload also failed verification.
     Retrying the intact package selected the byte-identical release image.
     On D1S, still verify that a dropped download leaves the running firmware
     and saved boards intact after restart, then retry the valid release.
     Physical rejection of an invalid signature is also pending.
9. [ ] Add CI for host tests and clean ESP-IDF 5.1.x ESP32-S3 builds.
10. [x] Add an automated milestone-version consistency check for CMake, TODO, and
   the latest released changelog heading. A complete release checklist remains
   future work.
11. [x] Add fast normal-workflow source checks for Python syntax, unresolved
    conflict markers, whitespace, local-only agent-memory isolation, default-off
    verbose diagnostics, and credential/private-identity firmware log arguments.
    Run them through `make source-check` and automatically through metadata/check.
12. [x] Make startup Wi-Fi-aware instead of extending the splash with a fake fixed
   delay. When saved credentials exist, begin reconnecting behind the truthful
   initialization splash and go directly to Dashboard/Devices after `GOT_IP`.
   Missing/rejected credentials or a bounded connection timeout must leave the
   splash for an explicit Wi-Fi setup/reconnecting state. Keep a short readable
   minimum logo hold, but never label a network wait as completed progress. The
   bar tracks network search and association at 90%. The final step names the
   destination. Home receives the online state before its first draw, and the
   splash uses the saved theme. The setup fallback still opens after 15 seconds
   of waiting for Wi-Fi after services start.
   - [ ] On D1S, visually check the splash-to-Home transition in both themes and
     the Wi-Fi setup fallback with an unavailable network. The earlier +60
     report of a brief LCD glitch needs a physical comparison.
13. [ ] Add an optional first-boot/recovery captive portal alongside touchscreen
   Wi-Fi setup. Follow the verified EasyIot behavior pattern—temporary SoftAP,
   wildcard DNS, AP-only HTTP handler, bounded asynchronous scan, masked password,
   and explicit connection result—but do not copy board-template fields or the
   public fixed AP password. Generate a per-panel setup password/code, display it
   only on the D1 screen, time out and shut down the AP, and persist station
   credentials only after `GOT_IP`. Keep touchscreen provisioning available if a
   phone cannot open the captive page. The bounded implementation now includes a
   random per-activation WPA2 code, AP-only HTTP, wildcard A-record DNS, an
   EasyIot-style deduplicated/tappable network scan, manual hidden-network entry,
   truthful browser status, and a ten-minute timeout. D1Pro Windows/Chrome testing
   proves automatic captive detection, scanned selection, successful POST,
   `GOT_IP`, Dashboard return, credential persistence, and automatic reconnect
   after restart. The exact validated image was also flashed with hash verification
   to the D1L ESP32-S3; its RP2040 was untouched. Keep this item open until D1L
   captive behavior itself, wrong-password correction, explicit AP-disappearance,
   timeout teardown, and continued touchscreen fallback are physically verified.
   The next candidate hides nearby networks by default, exposes them through a
   magnifying-glass action, and uses small rows in a bounded scroll area like the
   verified EasyIot portal interaction. Selecting an SSID now collapses that list
   before focusing the password. Its host tests and firmware build pass;
   confirm the compact layout and network selection on hardware before closing it.
   The forget-network transition now also refreshes the visible Methods page as
   soon as the phone portal starts, so its new SSID and setup code should appear
   without navigating away; D1Pro physical confirmation remains required.
14. [x] Add a deliberate firmware-export command separate from normal `build/`
   output. Export versioned, dated `.bin` images and SHA-256 metadata into distinct
   `release/candidate/` and `release/test/` folders, following the proven EasyIot
   and Wire Cutter workflow without inventing a Debug/Release build distinction.
   Refuse to export a stale binary whose embedded version does not match the
   current source identity, and never include credentials or local configuration.
   `make export-test` now permits modified development sources, while
   `make export-candidate` requires a clean tree. Both create dated app-only and
   full ESP32-S3 images with verified SHA-256 metadata in Git-ignored owned
   directories. Full images contain no saved credentials. Their padding
   overwrites default NVS when written at `0x0`. Use separate-region flashing
   for a configured panel.
15. [x] Reduce VS Code to the supported guarded workflow: one default normal
   Build task and visible selectable-port Flash, Flash + Monitor, and Monitor
   buttons. Disable the conflicting desktop CMake and ESP-IDF extension controls
   in this workspace, retain advanced commands as terminal Make targets, and
   enforce the button/port safety rules through `make source-check`.
16. [ ] Add EasyIot board firmware management in **My boards** using the Onofre
   app as a reference. Show the installed firmware and any compatible update
   for each saved board. Show the app’s small lime ↑ badge at the top right of
   the Onofre board icon when a compatible update is confirmed for that board.
   Add **Check all boards**, an individual **Update**,
   and **Update all** for eligible boards. Show the board list and target
   versions before confirmation. Run updates one board at a time and verify the
   reported version after each reconnect. Show offline, unsupported, interrupted,
   and failed results per board. Verify the supported EasyIot board update API
   and hardware compatibility rules before enabling installation.
   The single-board path uses the board’s local `POST /auto-update` after
   confirmation and a fresh identity, variant and installed-version check.
   On D1S +69, a saved ESP8266 board updated from 9.248 to 9.249. After an
   initial verification timeout, the panel displayed **Firmware updated**.
   My boards showed FW 9.249 and the lime update arrow cleared. Verify Cancel on
   hardware when another board has an update available.
   **Check all boards** and **Update all** are implemented. Hardware checks remain
   for two eligible boards, an unavailable board and a verification timeout.
   Availability is implemented. Like the EasyIot WebUI, the panel reads `mcu` and `firmware`
   from the board's local `/config`, then looks up the plain-text release at
   `https://update.bhonofre.pt/firmware/latest-version/{mcu}`. Use the exact
   authenticated variant because mDNS can advertise only the chip family.
   Add board can show the icon before saving when every supported variant
   matching the advertised MCU has a newer release. On D1S +68, the user saw the
   arrow appear a few seconds after discovery, before saving.
   Compare dotted versions numerically. On lookup failure, leave availability
   unknown. The ESP8266 lookup returned 9.249 on 2026-12-07.

17. [ ] Add **Reboot board** to the selected board’s details. Confirm the named
   board before sending the authenticated request and verify its return on the LAN.

## Optional OnOfre account integration (P3 / blocked)

1. [ ] Determine whether account-level adopted-device synchronization is required in
   addition to local-only operation.
2. [ ] If required, obtain Bruno's authorized mobile/backend API documentation or
   source. Do not guess credentials, scrape the app, or reverse-engineer a private
   protocol without permission.
3. [ ] Keep direct LAN operation usable without internet even if optional account
   synchronization is added later.

# Done

## Project and hardware foundation

1. [x] Created a separate native ESP-IDF/CMake repository with no PlatformIO file.
2. [x] Pinned Seeed SDK v1.1.0 and ESP-IDF v5.1.1.
3. [x] Passed D1Pro display/touch gate A without modifying RP2040 firmware.
4. [x] Implemented and hardware-tested Wi-Fi scan, masked password entry, DHCP,
   persistence, and reconnect after reboot on D1Pro.
5. [x] Added host-tested Wi-Fi retry/authentication policy.

## EasyIot protocol foundation

1. [x] Verified `_bhonofre._tcp`, challenge-negotiated HTTP Digest on current
   hardware, `GET /config`,
   `POST /actuators/control`, and `/events` against the EasyIot source.
2. [x] Added a bounded `/config` parser with stable-ID and duplicate validation.
3. [x] Added bounded asynchronous mDNS discovery and normalization tests.
4. [x] Pinned Espressif mDNS 1.11.3 and validated the ESP-IDF build.
5. [x] Hardware-tested an EasyIot debug build that returns `/config`, control,
   and SSE without authentication. Blank credentials connect; iOS state changes
   reach the D1Pro and D1Pro commands are confirmed back in the iOS app.
