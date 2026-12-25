# Pocket Sensei — Feature Research & Roadmap

Research notes gathered from popular open-source desk-pet / robot-face projects and
commercial desktop companions, plus a prioritized feature menu for our hardware:
**ESP32-C3 + 0.96" SSD1306 128x64 OLED + TTP223 touch + WiFi**.

## Reference projects

| Project | Stars | Why it matters |
|---|---|---|
| [FluxGarage/RoboEyes](https://github.com/FluxGarage/RoboEyes) | ~1.0k | Vector robot eyes library: moods (tired/angry/happy/default), look positions, curiosity, sweat drops, flicker, one-shot anims (confused, laugh, blink), autoblinker, idle mode |
| [hey-its-brian/deskbot](https://github.com/hey-its-brian/deskbot) | — | Same hardware (ESP32-C3 Super Mini + 0.96" SSD1306): 12 eased expressions hidden behind blinks, weighted autonomous mood engine, saccades, random/double blinks, sub-pixel bob, bored after 90 s, sleeps after 5 min, poke/pat reactions, floating Z's, tears, sweat, spiral eyes, 6 s weather glances, web control page, anti-burn-in pixel wander |
| [ZnFr60/ESP32C3-Desk-pet](https://github.com/ZnFr60/ESP32C3-Desk-pet) | — | ESP32-C3 + OLED + MPU6050: 23+ expressions, 9 activities (drinking, reading, eating, dancing, drawing, gaming, exercising), 0–100 mood that grows/decays, single/double/triple/3 s-hold gestures, auto-dim + sleep, NTP sync at boot/midnight, web provisioning in NVS |
| [MehediEEE45/Delta-Bot](https://github.com/MehediEEE45/Delta-Bot) | — | Web dashboard, 9 expressions, tap = next screen / triple = back / double = random face / hold = sleep, Pomodoro ring, to-do list, virtual pet with feeding + hunger, 16x16 pixel canvas, desk guard alarm, night mode (moon & stars 22:00–06:00), quotes, music, browser voice commands, boot name-card animation |
| [Rayan7717/Focus_Bot_Desktop_Pet_Based_on_esp32C3](https://github.com/Rayan7717/Focus_Bot_Desktop_Pet_Based_on_esp32C3) | ~25 | 10 emotional states, 18 animations, 5 personality traits, bond level, circadian rhythm, touch pattern recognition (single/double/long/rapid/multi), persistent memory in EEPROM, vibration + OLED feedback |
| [krishh-9085/kiwi](https://github.com/krishh-9085/kiwi) | — | ESP32-S3 AI companion: 36 emotions + 10 pet moods driven by (valence, arousal) vector with spring damping, 2 eye skins, idle yawns / desk sighs / 8 idle cameos (chai, cookie, sneeze, bubble, book, lofi, stretch, whistle), overlay screens, NVS reminders, Tamagotchi meal + petting, AQI, OTA + web portal |
| [iMohammadReza/mochan-esp32](https://github.com/iMohammadReza/mochan-esp32) | — | RoboEyes faces, captive-portal web control panel, SLEEP/WIGGLE/CURIOUS idle modes, 5-minute auto-personality loop, buzzer melodies (chirp, giggle, purr, startup jingle, Mario coin, Nokia, Star Wars), dice roll mini-game, clock mode |
| [VIDAKHOSHPEY22/Dumirror_Robo](https://github.com/VIDAKHOSHPEY22/Dumirror_Robo) | — | 19 static faces (normal, side-eye, heart eyes, touch, cry, dizzy, kiss, warm, hot, chilly, cold, angry, confused, laugh, sleepy, knocked out, wink, lol, sad) + animations (sneeze, blink, look left/right, big smile, heartbeat, sleep breathing, wake up, hiccup, chew) + temperature-driven expressions |
| [lsa709680-source/esp32-sh1106-oled-emojis-web](https://github.com/lsa709680-source/esp32-sh1106-oled-emojis-web) | ~24 | 18 expressions on 128x64 OLED switched from a web UI |
| [jagraj-babbar/Smart-DeskPet-Robot](https://github.com/jagraj-babbar/Smart-DeskPet-Robot) | — | ESP32-C3 + OLED + MPU6050: double tap = loving, many taps = angry, shake = dizzy, tilt-level eyes, blinking, battery indicator, buzzer, deep sleep |
| [SukunDev/ESP32-Pet-Robot](https://github.com/SukunDev/ESP32-Pet-Robot) | — | RoboEyes moods, shake/tilt/lift detection, microphone sound reactions, touch reactions (including annoyed on wake), auto sleep, smooth transitions |
| [stack-chan/stack-chan](https://github.com/stack-chan/stack-chan) & [m5stack/StackChan](https://github.com/m5stack/StackChan) | ~2.0k / ~1.7k | MOD app gallery, browser face editor, web simulator, BLE preferences, MediaPipe face/hand tracking, AI voice chat, servos |
| [78/xiaozhi-esp32](https://github.com/78/xiaozhi-esp32) | ~35k | AI voice chatbot firmware with OLED emoji/emotion faces, wake word, MCP tool actions, IoT control |
| [Blueforcer/awtrix3](https://github.com/Blueforcer/awtrix3) | ~2.3k | App platform ideas: pre-installed apps (time, date, temperature, humidity, battery), custom apps without recompiling, notifications, animated icons, fullscreen animations, effects, HTTP/MQTT API, Home Assistant discovery, RTTTL melodies |
| [cgro00/desk-robot](https://github.com/cgro00/desk-robot) | ~300 | Face + voice + camera, pan-tilt neck, PC as the brain |
| [PetoiCamp/OpenCatEsp32-Quadruped-Robot](https://github.com/PetoiCamp/OpenCatEsp32-Quadruped-Robot) | ~600 | Open-source quadruped pet framework (movement/gait inspiration for later hardware) |
| EMO (LivingAI), Vector (Anki/Digital Dream Labs), Eilik (Energize Lab), Ropet | commercial | Petting/head-touch reactions, hundreds of expressions + idle activities, dances, games, alarms, weather, sulking when ignored, touch zones (head/belly/back), shake reactions, personality and care/growth, face/emotion recognition |

## Feature menu

### 1. Face & character engine (no extra hardware)

- **FaceEngine refactor**: parameterized vector eyes (rounded rect, discs, arcs, brows, mouths, blush, hearts, spirals, X eyes, `^ ^` happy arcs, `> <`, teardrops) with eased interpolation.
- **Blink-hide transitions**: eyes close, bitmap/pose swaps, eyes open — makes any expression change read as alive.
- **30+ expressions**: neutral, smile, happy, excited, laugh, wink, love/heart eyes, kiss, cute, shy/blush, sad, crying, angry, furious, surprised, curious, suspicious/side-eye, confused, thinking, bored, sleepy, asleep, waking, dizzy, knocked out, sick/sweat, cold/shiver, hot/melting, scared, mischievous, proud, zen, robot/error.
- **Idle life engine**: random autoblinks (fast close, slow open, occasional double blinks), saccades to random points, occasional glance front, micro bob, weighted autonomous mood picks.
- **Boredom & sleep**: visibly bored after ~90 s, yawn, sleeps after inactivity with floating Z's and dimming; wake-up stretch.
- **Mood physics**: 0–100 mood or (valence, arousal) vector with spring damping; grows with interaction, decays over time; bond level; circadian rhythm (sleepy at night, lively mornings); NVS persistence.
- **Multi-frame animations**: boop/startle, petting hearts, purr, laugh bounce, angry steam, sneeze, hiccup, snack/chew, heartbeat, sleep breathing, wake-up, dizzy spirals, crying waterfall, dance groove, weather glances (sun/rain/storm/snow/fog), loading, name-card intro, thinking dots.
- **Anti-burn-in**: slowly wander the whole face by a few pixels; dim screen when idle.

### 2. Touch reactivity (existing TTP223)

- **Gesture engine**: single tap, double tap, triple tap, long press, hold, rapid/multi taps, petting streaks.
- **Reaction ideas**: single = boop then smile; double = random expression / love; triple = next screen or back; hold = duration-based soothing (current: 0.7 s cute → 2.5 s love → 5 s bliss → 8 s euphoric); double tap + 6.5 s hold = sleep (current); live rapid taps = angry → furious → enraged → livid (current); live calm taps = pats → petting → bliss → euphoric (current); wake = startled or annoyed yawn; 3 s hold = guard / menu (planned).
- **Desk guard**: web-armed mode; touch triggers flashing alarm face (and buzzer later).
- **Bond / petting meter**: repeated care builds affection; too much poking makes Sensei grumpy.
- **Remappable gestures** from web dashboard.

### 3. Productivity & desk utilities (WiFi + OLED only)

- **Pomodoro / focus timer** with sweeping ring, pause/resume on tap, break reminders, session counter.
- **Countdown timer, stopwatch, multiple alarms/reminders** (persisted in NVS).
- **To-do list** (5–8 tasks) added from web page, ticked on device/web, survives reboot.
- **Expanded weather**: feels-like, humidity, rain probability, wind, sunrise/sunset, daily max/min, AQI (Open-Meteo air-quality endpoint); animated weather glances; rain/heat/cold alerts.
- **Clock styles**: big clock, ring clock, analog face, 12/24 h, weekday, day-progress bar.
- **Night mode**: moon-and-stars screen 22:00–06:00, back to normal at 06:00.
- **Daily wisdom / quote / joke** (fits the Sensei theme); decision maker (8-ball, dice, coin flip).
- **Pixel canvas**: draw 16x16 art from the phone straight onto the OLED.
- **Notification endpoint**: `GET /notify?text=...` marquee for reminders, builds, Home Assistant, ntfy/Zapier webhooks.
- **Coding companion**: optional PC script to show focus/build/usage status and trigger faces (inspired by the Claude/Codex desk-buddy repos).
- **Web dashboard** served from the device: pick expression/mood, timers, tasks, settings, WiFi setup, live preview, OTA firmware update, mDNS name (e.g. `pocket-sensei.local`).

### 4. Games & fun

- Dice roll, coin flip, rock-paper-scissors against the touch pad, magic 8-ball, reaction tap game, tiny slot/snake, Tamagotchi feeding + hunger, petting.
- Special-date reactions: Friday dance, Monday groan, midnight fireworks, New Year, birthdays; festival skins (Diwali lamps, Christmas hat, Holi colors).
- With buzzer: RTTTL tunes (startup jingle, happy chirp, angry beep, sad tone, alarm, hourly chime, giggles, purr).

### 5. Character / emoji packs

- **Sensei** (default): current cute face + wisdom quotes, zen moods.
- **Robo / Pixar** (RoboEyes-style rectangular eyes with moods, curiosity, sweat, flicker).
- **Kaomoji / emoji pack**: 16–32 px bitmap emojis — 😀 😄 😆 😉 😍 😘 🥰 😋 😎 🤩 🥳 🤔 🤨 😐 😑 😶 😴 🥱 😪 😢 😭 😡 🤬 😱 😨 😰 🥶 🥵 🤒 🤕 🤢 🤮 🤧 😇 😈 👻 🤖 🎉 ❤️ 💔 ⭐ 🔥 💤 💢 💥 ❓ ❗ 🎵 ☕ 📚 🎮 🍪.
- **Cat** (ears, whiskers, paws, purr), **ghost** (seasonal), **sprout/plant** that grows with care, **festive** variants.
- **Skin switching** from the web dashboard or long-press menu.

### 6. Optional hardware add-ons (ranked by impact per cost)

1. **Passive buzzer** on a free GPIO (e.g. GPIO7) — chirps, purr, startup jingle, alarm, melodies; huge personality boost for ~₹20.
2. **MPU6050 6-axis** on the shared I2C bus (`0x68`) — tilt gaze, shake = dizzy, lift = surprised, drop = pain, tap = boop, level eyes; most popular sensor in similar projects for ~₹100–150.
3. **Mood light**: onboard LED (GPIO8, active low) for breathing/pulse, or external WS2812 on a free GPIO.
4. **Extra touch pads** (GPIO0/1/2/3/7/10 via more TTP223 modules) — head/left cheek/right cheek/belly distinct reactions like Eilik.
5. **LDR light sensor** (ADC + resistor) — auto-dim, sleep when dark, "good morning" when light returns.
6. **Microphone** (I2S INMP441 or analog MAX4466) — clap detection, sound-level reactive eyes/music visualizer; wake word needs ESP32-S3.
7. **Battery + TP4056 + divider on ADC** — battery indicator, low-battery behaviour, deep sleep.
8. **Servos / wheels** (needs motor driver + separate 5 V) — head nod/tilt, dance, edge-detecting roaming.
9. **Camera / face tracking** — not possible on ESP32-C3; would need ESP32-S3/CAM, or PC-side MediaPipe relayed over the network/BLE.

## Engineering notes

- **Flash / RAM**: current build (Phase 2 Milestone 1) uses ~42% of the 3 MB app slot
  (`huge_app.csv`, ~1.33 MB) and ~15% of static RAM (~50 KB); about 150 KB heap stays free
  at runtime, leaving room for Phase 2 features.
- **I2C speed**: 400 kHz since Phase 1 (up from 100 kHz) for smoother 20–30 fps
  animations; partial/dirty-rect redraws are a future optimisation.
- **Animations**: store frames in `PROGMEM`, keep per-frame rendering lightweight.
- **Non-blocking rule (done in Phase 2 M1)**: blocking network work runs in a separate
  FreeRTOS task (`net_worker`) and serial output goes through a ring buffer + writer task
  (`serial_out`), because the ESP32-C3 USB-CDC driver can block up to ~2 s per write once
  the host stops reading. `loopMaxGapMs` (`heap` / `info` / `/api/status`) tracks the worst
  main-loop gap so regressions are easy to spot. Keep new features off the main loop too.
- **Web**: dashboard HTML lives in `web_ui.h` (`PROGMEM`), ASCII-only, no external
  resources; all handlers run in `loop()` context (`webServer.handleClient()`), so they may
  touch app state directly but must stay fast. Async jobs return 202 and are polled via
  `/api/status` (`net.busy`), never awaited in a handler.
- **Persistence**: `Preferences` (NVS) for mood, bond, touches, WiFi credentials
  (`wifi_ssid` / `wifi_pass`); settings/reminders can join them later.
- **Keep the repo free of credentials**: WiFi stays in git-ignored `secrets.h` or is
  provisioned through the setup portal and stored in NVS. Passwords are never returned by
  the API or written to logs.

## Recommended roadmap

### Phase 1 — Character upgrade (no new hardware) — done
FaceEngine with eased transitions + blink-hide; 30+ expressions (37 now); idle life (blinks,
saccades, glance, micro-bob, boredom, yawn, cameos); richer touch gestures + reactions;
mood/bond/circadian persistence in NVS; night mode; special-date & weather reactions;
400 kHz I2C; anti-burn-in shift.

### Phase 2 — Desk utility + web (no new hardware)

**Milestone 1 — done (see [WEB_API.md](WEB_API.md) and [TESTING.md](TESTING.md) sections 13–17):**

- [x] Built-in web dashboard: live OLED preview, status tiles, 37 expression buttons +
      Next/Auto, mood/bond sliders, night/sleep/wake/event/weather/reset controls,
      15-gesture touch simulator, WiFi/portal card
- [x] REST API (`/api/status`, `/api/expressions`, `/api/expression`, `/api/next`,
      `/api/auto`, `/api/mood`, `/api/bond`, `/api/sim`, `/api/weather/refresh`,
      `/api/night`, `/api/sleep`, `/api/wake`, `/api/event`, `/api/reset`,
      `/api/wifi/scan`, `/api/wifi/portal`, `/api/wifi/connect`)
- [x] mDNS (`http://pocket-sensei.local/`)
- [x] Captive-portal WiFi setup: AP `Pocket-Sensei-Setup` at `192.168.4.1`, DNS catch-all,
      network scan + join with 15 s timeout, NVS credential storage overriding `secrets.h`,
      60 s offline auto-fallback, auto-close on reconnect, `wifi reset` CLI
- [x] Background network worker for HTTPS weather + WiFi scans (async, 202 + poll, 409 busy)
- [x] Non-blocking serial output (ring buffer + writer task) + loop gap diagnostics

**Remaining for Phase 2:**

- [x] OTA firmware update through EspHub
- [x] Pomodoro / timer / alarms implemented and verified on the 0.4.0 device (see [FOCUS.md](FOCUS.md))
- [x] Pixel canvas 0.5.0 verified on device. Photo import and expanded slots implemented for 0.6.0 (see [PIXEL_CANVAS.md](PIXEL_CANVAS.md))
- [x] Touch tools, coin flip and dice implemented for 0.6.0, with physical verification pending (see [POCKET_TOOLS.md](POCKET_TOOLS.md))
- [ ] To-do list
- [ ] Quotes / wisdom
- [ ] Expanded weather + AQI
- [ ] 8-ball / rock-paper-scissors
- [ ] Notification endpoint

### Phase 3 — Cheap add-ons
Passive buzzer first, then MPU6050, then LED mood light / extra touch pads / LDR;
optional battery, mic, servos/wheels later.
