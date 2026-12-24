# Pocket Sensei

> *A little wisdom for your desk.*

A tiny ESP32-C3 desk companion with an expressive OLED face, touch controls, and WiFi-powered clock and weather, housed in a 3D-printed body.

## Features

**Phase 1 is live** — see [docs/TESTING.md](docs/TESTING.md) for a step-by-step test guide
and [docs/ROADMAP.md](docs/ROADMAP.md) for what is planned next.

- **FaceEngine with 37 vector expressions** — neutral, smile, happy, excited, laugh, wink, love, kiss, cute, shy, sad, cry, angry, furious, surprised, curious, suspicious, confused, thinking, bored, sleepy, asleep, waking, dizzy, ko, sick, cold, hot, scared, mischief, proud, zen, robot, enraged, livid, bliss, euphoric
- **Blink-hide transitions** — every expression swap happens behind a quick blink (eyes close, pose changes, eyes open)
- **Animated boot splash** — ~1.5 s power-on screen with `POCKET SENSEI` + `Hello friend!`, twinkling corner stars, bouncing hearts, a bouncy blinking mini face, and a stage status line (`Loading state → Touch ready → Joining WiFi → Almost ready → Ready`) with animated dots and a smoothly filling progress bar
- **Idle life** — automatic blinks (including double blinks), eye saccades, micro-bob, weighted mood-based expression picks and a circadian rhythm (sleepy nights, lively mornings, calm evenings)
- **Live-escalating touch gestures** — single tap toggles face/info, double tap = love reaction, triple tap = next expression; fast tapping reacts live and escalates 4 angry → 8 furious → 12 enraged → 16 livid, calm petting escalates live 4 cute → 6 love → 10 bliss → 15 euphoric; holding soothes by duration (0.7 s cute → 2.5 s love → 5 s bliss → 8 s euphoric); double tap + hold the third press 10 s = sleep (petting and hold soothing never trigger sleep)
- **Mood, bond and touch counter** — persisted in NVS with runtime decay (1 per 5 min) and offline decay (1 per hour away); shown on the info screen as `M<mood> B<bond>`
- **Night mode** — after 20 s idle between 22:00 and 06:00 the OLED dims to a crescent moon + twinkling stars + floating Zzz + clock screen; a tap returns to the face
- **Special-date overlays** — Santa hat on Dec 25, fireworks on Jan 1, `Fri-yay!` on Fridays, `Ugh, Mon` on Mondays
- **Weather reactions** — a 6-second weather glance with matched expression, corner icon and temperature; refreshed every 15 min from Open-Meteo
- **Info screen** — WiFi status, NTP clock (UTC+5:30), date, live weather and mood/bond badge
- **Display polish** — 400 kHz I2C, 25 fps face rendering, anti-burn-in screen drift
- **Serial test CLI** — exercise expressions, events, night mode, weather icons, mood/bond and more over USB (type `help`)
- **Power saving** — OLED sleeps after 2 minutes of inactivity and wakes on touch with a stretch; the waking tap does not toggle screens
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
│   └── src/
│       ├── main.cpp   Pocket Sensei logic, gestures, mood/NVS, WiFi, weather, CLI
│       ├── face.h     FaceEngine API (expressions, overlays, night screen)
│       └── face.cpp   Vector face drawing (37 expressions + animations)
├── hardware/
│   └── stls/          3D printable parts (body, feet, hands, touch holder)
├── docs/
│   ├── Desk Buddy.docx  Original design document and sketch
│   ├── ROADMAP.md       Researched feature ideas, references and roadmap
│   └── TESTING.md       Phase 1 feature testing guide
└── tools/
    ├── sensei_cli.py    Interactive serial test console (pyserial)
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

- Power-on plays the **animated boot splash** (title, greeting, bouncy mini face, stage status + progress bar, ~1.5 s); touches during the splash are ignored
- Boots into the animated face (smile → idle engine); WiFi connects in the background (association is started just before the splash and finishes on its own)
- Connects to the configured 2.4 GHz hotspot, retrying every 30 s if unavailable
- On connect: syncs the clock over NTP (UTC+5:30) and fetches current weather
  from Open-Meteo (refreshed every 15 minutes), playing a 6 s weather reaction
- **Idle** — eyes blink, glance around and bob; expressions change every few
  seconds from a mood-and-time-of-day weighted pool, hidden behind a blink
- **Touch gestures** (TTP223 pad, **interrupt-driven** so short taps and taps during display/network work are queued and never missed; 8 ms edge debounce):
  - resolution waits 320 ms of silence after a single tap, 380 ms after 2+ taps — only needed for 1–3 taps; from the 4th tap on, reactions update **live on the tap itself**
  - single tap — toggle face ↔ info screen (`WiFi`, `M… B…`, clock, date, weather)
  - double tap — love reaction
  - triple tap — next expression (steps through all 37; the third tap must be quick, under 0.35 s)
  - **fast tapping** (avg gap < 215 ms, ~5 taps/sec or faster) escalates live while you keep tapping: **4 taps = angry → 8 = furious → 12 = enraged → 16+ = livid** (max)
  - **calm tapping** (avg gap ≥ 215 ms, ~220–330 ms apart) escalates live while you keep tapping: **4 taps = gentle pats (cute) → 6 = petting (love, hearts) → 10 = bliss → 15+ = euphoric** (max)
  - each threshold fires on the tap that reaches it; the reaction lingers when you stop (2.5 s angry, 3.5 s furious, 4.8 s enraged, 6.5 s livid; 3 s cute, 4.5 s love, 5.5 s bliss, 6.5 s euphoric), and a 1.5 s pause ends the live streak
  - **hold soothing** (keep holding from idle or after any taps): **0.7 s = cute → 2.5 s = love → 5 s = bliss → 8 s+ = euphoric**; after release it lingers 3 s / 4.5 s / 6 s / 7.5 s. Hold soothing **never sleeps**, however long you hold
  - **sleep combo** — double tap, then immediately press and hold the third press: after 0.35 s the OLED shows `sleepy` with a **`Sleep in Ns` countdown + progress bar** at the bottom (serial logs `Sleep armed …` then `Sleep countdown: N s left` every second); keep holding to 10 s and it sleeps. Release early and it cancels (`Sleep cancelled …`). A quick third tap still counts as a triple tap. Petting and hold soothing never trigger sleep
- **Mood / bond** — saved in NVS; mood decays 1 per 5 min idle and 1 per hour away
- **Night mode** — 22:00–06:00, after 20 s idle: dim moon/stars/Zzz/clock screen;
  a tap returns to the face without toggling screens
- **Sleep** — after 2 minutes without touch the OLED powers down; touching it
  wakes the display with a stretch pose and does not change screens
- **Special dates** — Christmas hat (Dec 25), New Year fireworks (Jan 1),
  `Fri-yay!` (Fridays), `Ugh, Mon` (Mondays)
- Serial log at 115200 baud reports all events, plus a test CLI (`help`)

## Build & flash

Requires [PlatformIO Core](https://platformio.org/install/cli).

```bash
cd firmware
pio run                 # compile
pio run -t upload       # flash (add --upload-port COMx if needed)
```

Serial monitor runs at **115200 baud**. The build enables USB CDC on boot for the
ESP32-C3 native USB port (`ARDUINO_USB_CDC_ON_BOOT=1`).

The build uses the `huge_app.csv` partition table (3 MB app slot) so Phase 1+
features fit comfortably; the firmware sits at roughly 37% of the slot.

### Interactive test console

```bash
pip install pyserial        # once
python tools/sensei_cli.py COM5
```

Then type `help`, `list`, `show 6` (or just `6`), `touch`, `sim double`,
`event friday`, `icon storm`, `night on`, `stats`, etc. See
[docs/TESTING.md](docs/TESTING.md) for every command and what to expect on the
OLED. `sim <gesture>` exercises the touch logic without the pad:

- calm live escalation: `pats`, `pet`, `bliss`, `euphoric`
- anger escalation: `rapid`, `furious`, `enraged`, `livid`
- hold soothing: `long` (0.9 s), `soothe` (10.5 s, proves hold never sleeps)
- sleep combo: `sleep` (double tap + 10.2 s hold), `cancel` (released after 1.5 s)
- basics: `tap`, `double`, `triple`

`touch` shows live IRQ, queue, live-level, sleep-arm and soothe diagnostics.

### Quick serial CLI example

```
help
list
show 6            # love eyes (0..36 or name)
next              # kiss
face              # back to autonomous idle
mood 90           # lively expression pool
event newyear     # fireworks overlay
icon storm        # weather reaction demo
night on          # force night screen
night off
stats
reset
```

## Current status

- [x] Hardware test firmware: OLED detected at `0x3C`, WiFi connects, serial diagnostics working
- [x] Touch sensor verified on GPIO4 (TTP223, A/B open, 3.3 V)
- [x] Full Pocket Sensei application ported (SSD1306 driver, direct WiFi with retry, touch input with pull-down, sleep/wake fix)
- [x] Verified on hardware: WiFi connect, weather fetch, short tap (screen toggle), long press (soothing)
- [x] Verified on hardware: OLED sleep after 2 minutes of inactivity
- [x] **Phase 1 firmware** — FaceEngine + 37 expressions, animated boot splash with loading bar + mini face, idle life, gesture engine, mood/bond NVS, night mode, events, weather reactions, 400 kHz I2C, anti-burn-in drift
- [x] Phase 1 serial verification: all 37 expressions render without crash; WiFi/NTP/weather/Christmas event; auto night mode at 20 s idle; inactivity sleep at 2 min; CLI commands (show/next/face/info/stats/mood/bond/weather/icon/event/night/sleep/wake/reset/touch/sim)
- [x] Interrupt-driven touch input + fixed gesture tap count (all gesture branches verified with `sim` over serial)
- [x] Live escalation verified with `sim`: rapid tapping 4 angry → 8 furious → 12 enraged → 16 livid; calm petting 4 cute → 6 love → 10 bliss → 15 euphoric; hold soothing 0.7 s cute → 2.5 s love → 5 s bliss → 8 s euphoric (10.5 s hold stays awake and lingers); double-tap + 10 s third-press hold sleeps with on-screen countdown + progress bar and per-second serial countdown; early release cancels; triple tap still works
- [ ] Phase 1 visual + physical touch check on the OLED (use [docs/TESTING.md](docs/TESTING.md))
- [ ] Add project photos and wiring diagram

## License

No license added yet.
