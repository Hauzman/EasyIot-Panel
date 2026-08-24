# EasyIot-Panel

Local-only touchscreen control panel for EasyIot devices on the same Wi-Fi network, targeting both the Seeed Studio SenseCAP Indicator D1L and D1Pro from one codebase. The project must remain useful with either panel deployed independently; D1Pro builds additionally expose its environmental sensors.

## Current scope

The current firmware proves hardware gate A and the implemented portion of Wi-Fi gate B on a physical D1Pro. It initializes the official Seeed BSP, runs LVGL on the 480×480 display, accepts touch input, scans for Wi-Fi, supports manual SSID entry, masks password input, stores credentials in a versioned project-owned NVS namespace only after `GOT_IP`, and reconnects automatically after reboot. Wi-Fi state is visible as setup, scanning, connecting, online, reconnecting, authentication failed, or error.

Hardware gate A passed on a physical D1Pro on 2026-08-24. Wi-Fi association, DHCP, credential persistence, and reboot reconnection also passed that day. AP-loss recovery and corrected-build wrong-password handling still require real-hardware validation. EasyIot discovery/control is not implemented yet, D1Pro sensor integration remains deferred, and D1L hardware validation remains outstanding.

## Visual language

The product UI will adapt the existing EasyIot WebUI visual system to LVGL and 480×480 touch interaction. Verified dark-theme tokens are background `#080b0f`, panel `#0f151c`, raised panel `#151d26`, divider `#1e2833`, primary text `#dfe7ee`, muted text `#7c8b9a`, brand/on `#97d700`, healthy `#43c78a`, warning `#f5a623`, error `#e5484d`, and informational blue `#5b9bd5`. State meaning must remain consistent; colour is never the only status indicator.

The WebUI uses a system monospace stack. Firmware will use a redistributable embedded monospace font with equivalent hierarchy rather than copying proprietary system fonts. The HTML layout itself will not be copied or scraped.

## Requirements

- SenseCAP Indicator D1L or D1Pro
- ESP-IDF 5.1.1 (the validated baseline)
- Git submodules initialized

## Build

```sh
git submodule update --init --recursive
idf.py set-target esp32s3
idf.py build
```

Do not add credentials to source files or `sdkconfig.defaults`.

The Seeed SDK is pinned as a Git submodule at v1.1.0 commit
`77edb8d2b9a92fc67965c1b2d4a838f0d09a1800`. Optional LoRaWAN radio-stack
components are excluded because gate A does not use them. Several included
Seeed components contain fixed-width integer format warnings, so the root
CMake file makes `-Wno-error=format` apply only to Seeed-owned targets. Project
components retain ESP-IDF's standard warning policy.

## Hardware validation

After a clean build, flash and monitor with the device's ESP32-S3 USB port:

```sh
idf.py -p PORT flash monitor
```

On an unconfigured panel, select or manually enter the SSID, enter the password using the on-screen keyboard, close it with the checkmark, and press `CONNECT`. Credentials must never appear in logs and are persisted only after the panel receives an IP address. The connected D1Pro passes this flow and reconnects after reboot; repeat hardware gate A and gate B later on the D1L before claiming both-model validation.

Host-test the platform-independent Wi-Fi policy and EasyIot parser after
exporting the ESP-IDF 5.1.x environment so `IDF_PATH` is available:

```sh
/opt/homebrew/bin/cmake -S tests/host -B /tmp/easyiot-panel-host-tests -G Ninja \
  -DCMAKE_MAKE_PROGRAM=/opt/homebrew/bin/ninja
/opt/homebrew/bin/cmake --build /tmp/easyiot-panel-host-tests
/opt/homebrew/bin/ctest --test-dir /tmp/easyiot-panel-host-tests --output-on-failure
```
