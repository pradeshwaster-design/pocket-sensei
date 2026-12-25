# Pocket Sensei on EspHub

Pocket Sensei can run **completely inside EspHub**: the EspHub Bootloader stays
on the board and the full Pocket Sensei application runs from the `app`
partition. Firmware updates then go over Wi-Fi from the EspHub Hub — no USB
cable is needed after the initial EspHub setup.

## How it works

`firmware-esphub/` is a separate ESP-IDF project that compiles the **same
sources** as the Arduino build (`firmware/src/*.cpp`) in place, with
`ESPHUB_APP=1`. The PlatformIO project in `firmware/` is untouched and both
builds stay in sync.

Boot order (`firmware-esphub/main/app_main.cpp`):

1. `eh_agent_start()` — EspHub SDK: NVS, `esp_netif`, default event loop, Hub
   connection task, built-in Hub commands (`help`, `version`, `heap`, `wifi`).
2. `initArduino()` — Arduino core runtime (NVS is already initialised, so its
   erase-on-error path never runs).
3. FreeRTOS task `pocket_sensei` (12 KB stack) runs the original `setup()` and
   then `loop()` from `firmware/src/main.cpp`.

Build inputs:

| Piece | Version / source |
|---|---|
| ESP-IDF | v5.5.7 (any 5.5.x should work) |
| `eh_agent` (EspHub SDK) | v9.6.3 from GitHub (managed component) |
| `espressif/arduino-esp32` | 3.3.13 (managed component, same 3.3 line as PlatformIO) |
| `bblanchon/arduinojson` | 7.4.3 (managed component) |
| U8g2 | 2.36.18, vendored in `firmware-esphub/components/u8g2` (fonts trimmed to the four the firmware uses) |

Flash / partition layout (`firmware-esphub/partitions.csv`) matches the
EspHub `esp32c3-4mb` Bootloader already on the board:

```
nvs        0x9000    24K
otadata    0xf000     8K
phy_init  0x11000     4K
launcher_a 0x20000  960K
launcher_b 0x110000 960K
app       0x200000    2M   <- the only slot EspHub OTA writes for kind=app
```

`check_sizes.py` warns that `launcher_a` / `launcher_b` are too small for the
binary; that is expected — only the 2 MB `app` slot matters.

The app version comes from `firmware-esphub/version.txt` (ESP-IDF `PROJECT_VER`).
It is shown by `/api/status` (`fw`) and reported to EspHub as the application
version. Bump it for every OTA you publish.

## Wi-Fi ownership (app-managed)

Pocket Sensei keeps its own Wi-Fi stack (station, setup portal, web server,
mDNS, NTP, weather). The app does **not** call `eh_manage_wifi()`; the SDK
only listens for the IP event and attaches the Hub MQTT session once the
station has an address.

Station credentials at boot, in order:

1. Pocket Sensei NVS (`pocket-sensei` namespace, `wifi_ssid` / `wifi_pass`),
   written by the setup portal.
2. EspHub shared saved networks (`eh_wifi_list()`, NVS `eh/wifis`, most
   recently used first) — the network the Bootloader or an earlier app session
   used for OTA.
3. Nothing saved: the station stays offline and after 60 s offline the setup
   portal opens automatically (`Pocket-Sensei-Setup`, `http://192.168.4.1/`).

`secrets.h` is **not** compiled into the EspHub build, so the OTA image never
contains Wi-Fi credentials. The boot log reports the source as
`WiFi creds: NVS (SSID "...")` (from either NVS store) or `WiFi creds: none`.

Joining a network from the setup portal saves it to both stores
(`saveWiFiCreds()` also calls `eh_wifi_add()`), so the Bootloader can still
reach the Hub for the next OTA on the new network. The SDK also remembers the
network the app joins by itself once the station gets an IP.

`eh_wifi_apply_tx_power()` is called after `WiFi.mode(WIFI_STA)` and after
`WiFi.mode(WIFI_AP_STA)` (portal) so EspHub's shared transmit-power ceiling
(8.5 dBm by default) stays in force while Pocket Sensei owns the radio.

`wifi reset` clears the Pocket Sensei NVS credentials, removes all EspHub saved
networks and reboots. Hub `wifi_scan` is not available in app-managed mode (the
local dashboard / setup-portal scan still works); Hub `wifi_add` / `wifi_remove`
still edit the shared saved-network list.

## Logs

Under `ESPHUB_APP`, `serial_out.cpp` emits complete lines with
`ESP_LOGI("pocket-sensei", "%s", line)` instead of writing to USB CDC, so
EspHub's `logs_read` sees the same lines as a serial console would show.

Remote console capture starts **off** for every boot. Call
`logs_set(enabled=true)` once, then poll `logs_read` with the returned
`process_id` and `cursor`. Capture belongs to the current boot, so enable it
again after a reboot or OTA. Lines logged before capture is enabled —
including the boot banner and the `WiFi creds:` line — are not retrievable
through `logs_read`; check `/api/status` for the credential source and network
state, or a USB serial console for the boot banner.

## Build

Prerequisites: ESP-IDF 5.5.x for `esp32c3` (tested with v5.5.7).

```powershell
# PowerShell: activate ESP-IDF once per shell
Set-ExecutionPolicy -Scope Process -ExecutionPolicy Bypass -Force
$env:IDF_PATH = "C:\Espressif\frameworks\esp-idf-v5.5.7"
$env:IDF_TOOLS_PATH = "C:\Espressif"
. "$env:IDF_PATH\export.ps1"

cd firmware-esphub
idf.py set-target esp32c3     # first time, or after deleting sdkconfig + build
idf.py build
```

Output: `firmware-esphub/build/pocket-sensei-esphub.bin` — the app image for
the `app` partition. It must be **≤ 2,097,152 bytes** (v0.3.0 is 1,489,200
bytes / 0x16b930, about 71% of the slot). The first configure
downloads the managed components (Arduino core, ArduinoJson, EspHub SDK and
their dependencies) into `firmware-esphub/managed_components/` (git-ignored);
`dependencies.lock` is committed.

`firmware-esphub/sdkconfig.defaults` pins the settings that matter:

- DIO / 80 MHz / 4 MB flash and the EspHub partition table
- UART0 primary + USB Serial/JTAG secondary console (same as the Arduino build)
- `CONFIG_FREERTOS_HZ=1000` (required by Arduino-as-component)
- idle-task watchdog check off (same as Arduino's sdkconfig), 16 LWIP sockets
- selective Arduino compilation: only Wire, SPI, Preferences, FS, Hash,
  Network, WiFi, NetworkClientSecure, HTTPClient, DNSServer, AsyncUDP (included
  by `DNSServer.h`), ESPmDNS, WebServer
- `CONFIG_AUTOSTART_ARDUINO=n` (our `app_main()` starts the agent first)
- `CONFIG_MBEDTLS_CERTIFICATE_BUNDLE_DEFAULT_FULL=y` for HTTPS (weather,
  EspHub Hub) and `CONFIG_MBEDTLS_PSK_MODES=y` +
  `CONFIG_MBEDTLS_KEY_EXCHANGE_PSK=y`, which Arduino's `ssl_client.cpp`
  (`NetworkClientSecure`) needs to compile its functions at all

## OTA over EspHub

1. Check the device with `devices_get`. If it is in app mode, call
   `bootloader_enter` and wait until `online=true` and `info.role=bootloader`
   (record the new `process_id`).
2. `ota_prepare_upload(kind="app", size=<bytes of .bin>)` returns an upload URL,
   headers and an artifact URL. PUT the `.bin` with `Content-Type:
   application/octet-stream`; a `201` with `"uploaded": true` and the right
   size confirms the upload.
3. `ota_install(kind="app", url=<artifact url>, image_size_bytes=<size>)`.
4. Poll `ota_get(command_id)` until `status` is `succeeded`. The device reboots
   into the new app; confirm with `devices_get` (`online=true`, `role=app`,
   `software.application.version` equals `version.txt`, new `process_id`).
5. Optional: `logs_set(enabled=true)` then `logs_read` to watch the app log.

Rollback to a previous acknowledged OTA: `ota_rollback(target_command_id=...)`
(do not pass `erase_data` without permission).

## Limitations

- The app slot is 2 MB, so the EspHub build must stay below that size.
- EspHub Tunnel (`eh_tunnel_enable`) is not enabled; it would need LWIP
  loopback, larger mbedTLS buffers and ~47 KB of RAM on the ESP32-C3.
- USB flashing (`firmware/` PlatformIO build) remains the recovery path if the
  EspHub Bootloader is ever lost.
