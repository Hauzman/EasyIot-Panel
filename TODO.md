# EasyIot-Panel To Do

- Owner: Alexandru Hauzman
- Updated: 2026-08-25
- Current checkpoint: v0.2.0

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

# Active milestone: one device, one truthful actuator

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
4. [ ] Diagnose the EasyIot-board mDNS responder before proposing a source change.
   On the next failure, compare the panel scan with a simultaneous macOS
   `_bhonofre._tcp` browse before rebooting the board. Current EasyIot source does
   refresh mDNS after Wi-Fi reconnect, but an `MDNS.begin()` failure is not retried
   until another reconnect and there is no responder-health refresh while Wi-Fi
   remains up. This is a plausible cause, not yet a proven root cause.
5. [x] Make one discovered-device row selectable using hardware ID plus hostname/port;
   never use the displayed device name as identity.
6. [x] Add bounded manual hostname/IP and port entry for networks where mDNS fails.
   The software flow and firmware build pass; real-device connection through this
   route still requires hardware validation.
7. [ ] Add a deliberate way to return to Wi-Fi setup without accidental credential
   deletion.
8. [ ] Do not add mobile-style `ADOPT ALL` until Bruno's account/backend contract
   is available and authorized. Board WebUI credentials are local API credentials,
   not Onofre account credentials. Until then, save boards individually after a
   verified local `/config` response and never label that operation `Adopt`.

## Local authentication and configuration (P1)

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
   connection refusal, malformed JSON, and unsupported feature data.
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

1. [ ] Validate corrected wrong-Wi-Fi-password behavior on D1Pro.
2. [ ] Turn the access point off and on; verify visible backoff and recovery without
   rebooting the panel.
3. [x] Unplug/reboot the EasyIot device; verify offline/reconnecting/stale states and
   automatic recovery.
4. [x] Physically change the actuator outside the panel and verify the panel follows
   the actual SSE/config state.
5. [ ] Repeat display/touch/Wi-Fi gates on D1L before claiming both-model support.

# After the proof of concept

## Current product focus: UI shell and layout (P1)

1. [ ] Finish a coherent 480x480 navigation shell for Dashboard, Devices, Wi-Fi,
   and Settings, using the verified OnOfre/EasyIot visual language. The 2026-08-25
   software pass aligns the branded header, section rules, action rows, forms,
   scrollbars, selector controls, and card-based Diagnostics; keep this open until
   the complete flow is accepted on both physical panels.
2. [x] Establish reusable header, card, spacing, typography, scrolling, and status
   patterns before adding more protocol feature families.
3. [ ] Hardware-test the complete navigation and touch flow on D1Pro and D1L,
   including long labels, empty/loading/error states, and back navigation.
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

## Selectable dashboard (P2)

0. [ ] Separate device discovery from dashboard management with a compact
   `DISCOVER` / `DASHBOARD` segmented view. `DISCOVER` owns mDNS scan, manual
   endpoint entry, and an explicit Connect action. `DASHBOARD` lists authenticated
   saved boards with their selected-control count and explicit Edit/Remove actions.
   Tapping a saved/active dashboard board must never silently route through the
   credential form; request credentials only when authentication is genuinely
   missing or rejected. Keep removal recoverable and require confirmation.
   The split `ADD BOARD` / `DASHBOARD` views and main navigation drawer are now
   implemented. Keep this item open until physical touch/layout acceptance and a
   recoverable removal confirmation are complete.
1. [x] Add a management list of discovered/saved devices; do not place every saved
   device on the dashboard automatically. Give each saved device an `Add all`
   checkbox for convenience, then expose individual supported feature checkboxes
   underneath. A user with four boards must be able to show only three boards—or
   only selected controls from those boards—without deleting the fourth board.
2. [x] Let the user select individual features using device hardware ID plus feature
   stable ID and persist the selection locally.
   Allow an optional short dashboard label for long names. Names currently use a
   fixed readable 16 px single line with ellipsis; never shrink below that size, and
   never use the display label as control identity.
3. [ ] Build a compact two-column EasyIot WebUI-style grid with roughly four primary
   touch controls visible without scrolling.
   Use the current provisional fixed 148x88 tiles in a three-by-three grid. Revisit
   width only after several real controls are rendered together. After fixed-size
   hardware acceptance, consider a Settings choice for Compact, Large, or Auto.
   Physical D1Pro inspection shows a fourth 3-card row can fit (12 controls total).
   Raise the registry/UI capacity only after the eight-session reconnect/long-idle
   gate passes; include schema migration, selection-limit, stack/heap, and touch
   acceptance rather than changing layout alone.
4. [ ] Add category filters, rooms/groups, ordering, and favourite editing.
   Ordering must use an explicit arrange mode: long-press a tile to enter, disable
   normal control taps while dragging, and persist the final order by device
   hardware ID plus feature stable ID when the user presses Done.
5. [ ] Keep explicit offline, reconnecting, authentication-failed, pending, stale,
   and command-unconfirmed text/icons; colour alone is insufficient.
6. [ ] Add a Settings theme selector for WebUI-style dark and light modes and
   persist the choice locally. Keep all semantic status colours centralized so
   both themes retain readable contrast.
7. [ ] Add a saved manual screen-orientation setting for installations where the
   USB plug/cable requires the panel to sit differently. Support only orientations
   proven safe on both D1Pro and D1L, and rotate display content and touch mapping
   together; test all four corners after every supported rotation.
8. [ ] Complete the compact dashboard/header clock. The pinned Seeed SDK exposes
   no battery-backed RTC driver; its example uses public SNTP, which is not a valid
   dependency for this local-only panel. The header now renders `--:--` until real
   local time exists. Add captive-portal/manual time transfer and timezone
   persistence; LAN/NTP may remain optional but must never be required.
9. [ ] Persist a credential-free presentation cache for selected dashboard tiles
   (device hardware ID, feature stable ID, last verified display name, and verified
   visual family). On boot, render cached selections immediately as explicitly
   offline/reconnecting until authenticated `/config` refreshes them. The current
   registry remembers identities only, so selected controls from sessions that do
   not restore are reserved in capacity but cannot yet be rendered honestly. Never
   substitute a stable ID as a fake user-facing name.
10. [ ] Improve saved-device endpoint metadata. Label a numeric saved endpoint as
    `IP` and a non-numeric endpoint as `Hostname`; do not call every saved address
    an IP. Persist and display the last authenticated board firmware version with
    an explicit `last verified` meaning while the board is offline, then replace it
    with current mDNS or `/config` data after reconnection.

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
   publishes only changed snapshots and must be hardware-tested with multiple
   devices before release.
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
   The shared visual classifier and initial switch/light/garden/cover/sensor icon
   mapping are now host-tested; family-specific sensor/cover behavior and custom
   production artwork remain pending. The verified DHT11/21/22, SHT4X, and
   DS18B20 climate subset is now software-complete: selectable read-only tiles
   parse bounded JSON SSE values and start at `Waiting for data`. Keep this item
   open until a real EasyIot climate sensor validates live, reconnect, and offline
   behavior.
4. [x] Add a compact D1Pro environment area for its built-in temperature,
   humidity, CO2, and tVOC through Seeed's existing ESP32-to-RP2040 UART/COBS
   protocol. The bounded streaming parser, stale state, hidden-on-D1L behavior,
   and host tests are implemented. Real D1Pro values, independent hot-unplug
   expiry (`--`/`STALE` for temperature and humidity while CO2/tVOC remain live),
   and automatic hot-replug recovery to `LOCAL` are hardware-validated. D1L
   fail-closed behavior still requires physical validation.
5. [ ] Keep D1L and D1Pro in one codebase; either panel must work independently.
   Seeed's official SDK groups both as the same D1L/D1Pro ESP32 board target, so use
   one firmware image and independent per-panel settings. Keep the environment
   strip dormant unless valid RP2040 sensor frames are received.

## Diagnostics, security, and maintenance (P2)

1. [ ] Add optional developer event tracing for confirmed actuator changes. Show
   the safe display name, confirmed state, verified feature family, and a readable
   command-origin label. Verify EasyIot's source enum before translating raw values
   such as `From: 5`; never guess their meaning, and never log credentials or HTTP
   authentication data. Keep this quiet in the normal user-facing UI.
2. [ ] Add panel display power management. Use the official top user-button BSP
   callback for manual screen wake/off, keep networking and truthful state updates
   alive while the LCD is off, and add persisted idle timers for dim then off.
   Any touch or top-button press should wake the display without also firing the
   touched actuator. The official BSP exposes binary backlight control; true PWM
   dimming needs separate implementation and hardware validation on both models.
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
   infer RP2040 health on D1L.
7. [ ] Decide the physical credential threat model before choosing NVS or flash
   encryption for production.
8. [ ] Add panel OTA with integrity checking, failure recovery, and explicit user
   confirmation.
9. [ ] Add CI for host tests and clean ESP-IDF 5.1.x ESP32-S3 builds.
10. [x] Add an automated milestone-version consistency check for CMake, TODO, and
   the latest released changelog heading. A complete release checklist remains
   future work.
11. [x] Make startup Wi-Fi-aware instead of extending the splash with a fake fixed
   delay. When saved credentials exist, begin reconnecting behind the truthful
   initialization splash and go directly to Dashboard/Devices after `GOT_IP`.
   Missing/rejected credentials or a bounded connection timeout must leave the
   splash for an explicit Wi-Fi setup/reconnecting state. Keep a short readable
   minimum logo hold, but never label a network wait as completed progress. The
   implementation holds the completed splash for at least 900 ms and exposes Wi-Fi
   settings after a 15-second connection bound; hardware timing remains to verify.
12. [ ] Add an optional first-boot/recovery captive portal alongside touchscreen
   Wi-Fi setup. Follow the verified EasyIot behavior pattern—temporary SoftAP,
   wildcard DNS, AP-only HTTP handler, bounded asynchronous scan, masked password,
   and explicit connection result—but do not copy board-template fields or the
   public fixed AP password. Generate a per-panel setup password/code, display it
   only on the D1 screen, time out and shut down the AP, and persist station
   credentials only after `GOT_IP`. Keep touchscreen provisioning available if a
   phone cannot open the captive page.
13. [ ] Add a deliberate firmware-export command separate from normal `build/`
   output. Export versioned, dated `.bin` images and SHA-256 metadata into distinct
   `release/candidate/` and `release/test/` folders, following the proven EasyIot
   and Wire Cutter workflow without inventing a Debug/Release build distinction.
   Refuse to export a stale binary whose embedded version does not match the
   current source identity, and never include credentials or local configuration.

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
