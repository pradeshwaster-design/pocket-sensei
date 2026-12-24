# Pocket Sensei

> *A little wisdom for your desk.*

A tiny ESP32-C3 desk companion with an expressive OLED face, touch controls, and WiFi-powered clock and weather, housed in a 3D-printed body.

## Features

- **OLED face** — animated expressions (smile, look left/right, blink, cute, angry) on a 0.96" 128x64 SSD1306 display
- **Touch control** — short tap switches between the emoji face and the info screen; long press (~0.7 s) starts a 20 s cute-expression sequence
- **Info screen** — WiFi status, NTP clock (UTC+5:30), date, and live weather from Open-Meteo
- **Power saving** — OLED sleeps after 2 minutes of inactivity and wakes on touch
- **3D-printed enclosure** — body, feet, hands and touch-sensor holder STLs included

## Hardware

| Part | Details |
|---|---|
| MCU board | ESP32-C3 dev board (native USB Serial/JTAG) |
| Display | 0.96" OLED, SSD1306 128x64, I2C, address `0x3C` |
| Touch sensor | TTP223 capacitive touch module (digital output, active HIGH) |
| Enclosure | 3D-printed body, feet, hands, touch holder |

## Wiring / Pinout

| Signal | ESP32-C3 pin | Connects to |
|---|---|---|
| I2C SDA | **GPIO 5** | OLED `SDA` |
| I2C SCL | **GPIO 6** | OLED `SCL` |
| Touch input | **GPIO 4** | Touch module `OUT` / `SIG` |
| Power | **3V3** | OLED `VCC` and touch `VCC` |
| Ground | **GND** | OLED `GND` and touch `GND` |

```
ESP32-C3                         0.96" OLED (SSD1306)
  3V3  -------------------------  VCC
  GND  -------------------------  GND
  GPIO5 ------------------------  SDA
  GPIO6 ------------------------  SCL

ESP32-C3                         Touch module (TTP223)
  3V3  -------------------------  VCC
  GND  -------------------------  GND
  GPIO4 ------------------------  OUT / SIG
```

> Use 3.3 V for both modules — ESP32-C3 GPIOs are not 5 V tolerant.

### Touch module (TTP223) configuration

The module has two solder pads, **A** and **B**, that select output behaviour:

| A pad | B pad | Output mode | Use? |
|---|---|---|---|
| **Open** | **Open** | Momentary, **active HIGH** (HIGH while touched) | Yes — default, matches firmware |
| Bridged | Open | Toggle / latch, active HIGH | No |
| Open | Bridged | Momentary, active LOW | No (requires firmware change) |
| Bridged | Bridged | Toggle / latch, active LOW | No |

Leave **both A and B open** (do not bridge either pad, remove any factory link if present).
The firmware reads GPIO4 and treats `HIGH` as pressed, which matches the
momentary active-HIGH mode.

- Supply: **3.3 V** on VCC (TTP223 accepts 2.0–5.5 V, but 3.3 V keeps OUT at a
  safe logic level for the ESP32-C3, whose GPIOs are not 5 V tolerant)
- Signal: module `OUT` / `SIG` / `I/O` → **GPIO 4**
- Firmware uses `INPUT_PULLDOWN` on GPIO4 for a stable idle-low state

## Repository layout

```
pocket-sensei/
├── firmware/          PlatformIO project (Arduino framework)
│   ├── platformio.ini
│   ├── include/
│   │   ├── secrets.example.h   Template for WiFi credentials
│   │   └── secrets.h           Your credentials (git-ignored)
│   └── src/main.cpp   Pocket Sensei application firmware
├── hardware/
│   └── stls/          3D printable parts (body, feet, hands, touch holder)
├── docs/
│   ├── Desk Buddy.docx  Original design document and sketch
│   └── ROADMAP.md       Researched feature ideas, references and roadmap
└── tools/
    └── serial_capture.py  Serial log capture helper
```

## Configuration

WiFi credentials are kept out of the public repository. Before building:

```bash
cd firmware/include
cp secrets.example.h secrets.h
```

Then edit `secrets.h`:

```cpp
#define WIFI_SSID "your_wifi_name"
#define WIFI_PASS "your_wifi_password"
```

`secrets.h` is listed in `.gitignore` and must never be committed.

## Firmware behaviour

- Boots straight into the animated emoji face; WiFi connects in the background
- Connects to the configured 2.4 GHz hotspot, retrying every 30 s if unavailable
- On connect: syncs the clock over NTP (UTC+5:30) and fetches current weather
  from Open-Meteo (refreshed every 15 minutes)
- **Short tap** — toggles between the emoji face and the info screen
  (WiFi status, clock, date, weather)
- **Long press** (~0.7 s, released before sleep) — 20 second cute-expression loop
- **Sleep** — after 2 minutes without touch the OLED powers down; touching it
  wakes the display without changing screens
- Serial log at 115200 baud reports WiFi, weather, touch and sleep events

## Build & flash

Requires [PlatformIO Core](https://platformio.org/install/cli).

```bash
cd firmware
pio run                 # compile
pio run -t upload       # flash (add --upload-port COMx if needed)
```

Serial monitor runs at **115200 baud**. The build enables USB CDC on boot for the
ESP32-C3 native USB port (`ARDUINO_USB_CDC_ON_BOOT=1`).

## Current status

- [x] Hardware test firmware: OLED detected at `0x3C`, WiFi connects, serial diagnostics working
- [x] Touch sensor verified on GPIO4 (TTP223, A/B open, 3.3 V)
- [x] Full Pocket Sensei application ported (SSD1306 driver, direct WiFi with retry, touch input with pull-down, sleep/wake fix)
- [x] Verified on hardware: WiFi connect, weather fetch, short tap (screen toggle), long press (cute expression loop)
- [x] Verified on hardware: OLED sleep after 2 minutes of inactivity
- [ ] Verify info screen clock/date and wake-on-touch behaviour on the OLED
- [ ] Add project photos and wiring diagram

## License

No license added yet.
