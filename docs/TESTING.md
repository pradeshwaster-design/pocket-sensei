# Pocket Sensei — Phase 1 Testing Guide

How to test every feature added in **Phase 1** (FaceEngine + 33 expressions, idle
life, touch gestures, mood/bond persistence, night mode, events, weather
reactions, 400 kHz I2C, anti-burn-in drift).

> Everything below works on the current hardware — no extra parts needed.

## 0. Before you start

**Flash the latest firmware** (from `firmware/`):

```bash
pio run -t upload --upload-port COM5
```

**Open the serial console at 115200 baud.** Pick one:

```bash
# Interactive console (recommended) — type commands, see replies live
python tools/sensei_cli.py COM5

# PlatformIO monitor
cd firmware
pio device monitor -p COM5 -b 115200
```

Only one program can hold COM5 at a time, so close the console before uploading.

> While the board is asleep the OLED is off and it only prints when something
> happens. Tap the touch pad (or send `wake`) to wake it.

### What the serial log should show at boot

```
Pocket Sensei Phase 1 starting... (type 'help' for test commands)
State loaded: mood=70 bond=5 touches=0 lastSeen=...
NTP synced: ...
WiFi connected: IP=10.180.194.6  RSSI=-58 dBm
Weather updated: 25.0 C, code 0 (Clear)
Reaction: happy (6000 ms)
Weather reaction: happy + Clear icon, 25 C
Event: Christmas
```

The exact order can vary slightly (NTP/weather take a few seconds).

---

## 1. Expression showcase — test all 33 faces

Send these commands in the serial console:

| Command | What to do |
|---|---|
| `list` | Prints all 33 expressions with their numbers |
| `show <n>` or `show <name>` | Holds one expression (blink-hide transition) until you change it |
| `next` | Moves to the next expression |
| `face` / `auto` | Returns to autonomous idle behaviour |

Example: `show 6` or `show love`. While holding an expression the idle engine
is paused (`hold=forever` in `info`), so you can study each face.

| # | Name | Look for |
|---|---|---|
| 0 | `neutral` | Rounded eyes, flat mouth |
| 1 | `smile` | Rounded eyes, small smile |
| 2 | `happy` | `^ ^` eyes, open smile with tongue, blush |
| 3 | `excited` | Big sparkly eyes, big open smile, twinkles, blush |
| 4 | `laugh` | `> <` eyes, wide open mouth, twinkles |
| 5 | `wink` | One round eye, one `^` eye, smile, one blush |
| 6 | `love` | Heart-shaped eyes, floating hearts rising on the sides |
| 7 | `kiss` | `^` eye + round eye, puckered `o` mouth, winking small heart |
| 8 | `cute` | Extra-shiny big round eyes, cat `w` mouth, blush |
| 9 | `shy` | Eyes looking down, big blush slashes, tiny smile |
| 10 | `sad` | Worried brows, frown, single teardrop |
| 11 | `cry` | Squeezed `^ ^` eyes, wailing mouth, animated tear streams |
| 12 | `angry` | Slanted brows, gritted teeth, pulsing anger mark |
| 13 | `furious` | Steeper brows, bigger gritted teeth, steam puffs rising both sides |
| 14 | `surprised` | High brows, big round eyes, `O` mouth, `!` |
| 15 | `curious` | One round eye + one bigger raised eye, raised brow, `o` mouth, `?` |
| 16 | `suspicious` | Half-lidded eyes looking sideways, lowered brow, flat tilt mouth |
| 17 | `confused` | Mismatched eyes, asymmetric brows, wavy mouth, `?` |
| 18 | `thinking` | Eyes looking up-right, thought dots bubble top-left |
| 19 | `bored` | Half-lidded flat eyes, flat mouth, `...` |
| 20 | `sleepy` | Droopy eyes, yawn `o`, small floating `z Z` |
| 21 | `asleep` | Closed curved eyes, flat mouth, animated rising `Zzz` |
| 22 | `waking` | One eye open, one still closed, stretch marks, small `o` |
| 23 | `dizzy` | Two rotating spiral eyes, animated wavy mouth |
| 24 | `ko` | `X X` eyes, wavy mouth, stars orbiting above the head |
| 25 | `sick` | Squeezed eyes, worried brows, wiggling wavy mouth, sweat drops |
| 26 | `cold` | Worried brows, chattering zigzag mouth, shiver lines, whole face jitters |
| 27 | `hot` | Droopy melting eyes with drips, panting mouth with tongue out, sweat, heat waves |
| 28 | `scared` | Wide ring eyes with tiny pupils, high brows, big `O` mouth, shaking, sweat |
| 29 | `mischief` | Narrowed side glance, one sly lowered brow, smirk |
| 30 | `proud` | `^ ^` eyes, big smile, four twinkling sparkles |
| 31 | `zen` | Closed curved eyes, gentle smile, one twinkle |
| 32 | `robot` | Rectangular framed eyes with moving square pupils, antenna, segmented mouth |

**Blink-hide:** every expression change (CLI, idle change, triple tap) happens
behind a quick blink: eyes close (~70 ms), the pose swaps, eyes open (~130 ms).
Watch for it — it should never look like a hard cut.

**Also test:**
- `next` repeatedly walks through the list in order.
- `face` resumes idle mode (log: `Auto idle mode`).
- An unknown name gives `Unknown expression '...' (try 'list')`.

> The clock is ticking: if it is between 22:00 and 06:00 the automatic night
> screen may appear after 20 s idle. `show`/`next`/`face` dismiss it automatically,
> or use `night off` first.

---

## 2. Idle life (autonomous behaviour)

Send `face` and watch the OLED for 1–3 minutes without touching it.

What you should see:
- **Automatic blinks** every ~2–6 seconds (fast close, slower open), with
  occasional **double blinks**.
- **Eye saccades** — eyes glance randomly around, often looking back at you.
- **Micro-bob** — subtle vertical breathing motion (faster bounce while
  laughing/excited, slow and calm while sleepy/zen/asleep).
- **Weighted idle expressions** every ~2.5–6 seconds, chosen from a mood pool:
  - `mood < 35`: mostly sad / bored / sleepy / neutral / thinking / zen
  - `35–64`: smile / neutral / curious / thinking / happy / wink / bored / cute / suspicious
  - `>= 65`: smile / happy / cute / excited / wink / love / proud / mischief / curious / laugh
- **Circadian rhythm** (uses the local clock):
  - **Morning 06:00–11:00** (bond: mood ≥ 55): livelier pool — excited, happy, laugh, wink, curious
  - **Evening 17:00–22:00**: calmer pool — zen, smile, proud, thinking, happy
  - **Night 22:00–06:00**: sluggish pool — sleepy, zen, bored, thinking, asleep
  - Test pools: `mood 15` then `face` → low energy; `mood 90` then `face` → lively.
    Right now (night hours) you will mostly see sleepy/zen picks; change mood and
    compare.

**Anti-burn-in drift:** watch a held expression (e.g. `show 1`) for ~30 seconds.
The whole face slowly wanders ±1–2 px horizontally and vertically (17 s / 23 s
sine cycles) so no pixels stay lit permanently.

**Performance:** I2C runs at **400 kHz** and the face renders at **25 fps**
(40 ms frame interval); the info/night screens refresh at 4–7 fps.

---

## 3. Touch gestures (TTP223 pad on GPIO4)

The firmware waits **380 ms of silence after your last tap** before deciding what
gesture you made, so every tap gesture feels responsive but resolves just after
you stop tapping.

| Gesture | How | What happens | Serial log |
|---|---|---|---|
| **Single tap** | 1 tap, wait | Toggles **face ↔ info screen** (returning to face shows a smile boop) | `Taps: x1`, `Single tap - info screen` / `Single tap - face (boop)` |
| **Double tap** | 2 taps, each gap < 380 ms | Love reaction (random of love / kiss / wink / cute / shy) for 4 s, back to face screen | `Taps: x2 ...`, `Double tap - love reaction` |
| **Triple tap** | 3 quick taps | Shows the **next expression** and holds it (steps through all 33) | `Taps: x3 ...`, `Expression: <name> (n/33) [next]` |
| **Gentle pats** | 4–5 taps, calm | Cute reaction for 3 s | `Taps: x4/x5`, `Gentle pats - cute` |
| **Petting / purr** | 6 or more taps, each about **150–350 ms apart** (avg gap ≥ 140 ms) | Love reaction with floating hearts for 5 s, bond grows | `Taps: x6+ ...`, `Petting - purr (hearts)` |
| **Rapid mashing** | 4–7 taps, each gap **< ~140 ms** | Angry face for 2.5 s | `Rapid taps - annoyed (angry)` |
| **Angry mashing** | 8+ taps, each gap < ~140 ms | Furious face with steam for 3.5 s | `Rapid taps - annoyed (furious)` |
| **Long press** | Hold **0.7 s**, then release | 20 s **cute loop**: cute → wink → love → happy → cute → mischief → excited → love, swapping every ~1.1 s | `Long press - cute expression loop (20 s)`, later `Cute loop finished` |
| **Hold 3 s** | Keep holding past 3 s | Forces OLED **sleep** immediately (cute loop starts at 0.7 s, sleep wins at 3 s) | `Hold 3s - forced sleep`, `Sleeping (hold 3s)` |
| **Wake tap** | Tap while display is asleep | Wakes the board, shows the `waking` stretch pose briefly; this tap is **consumed** (no screen toggle, no gesture) | `Touched - woke from sleep` |
| **Night mode tap** | Tap while the dim night screen is showing | Exits night mode (contrast back to normal, face returns); this tap is **consumed** | `Night wake - night screen dismissed`, `Night mode off` |

**Tips for getting the gestures right:**
- Every gap between taps must be **under 380 ms** for the taps to count as one
  multi-tap gesture.
- *Petting*: tap rhythm like slow typing (~3–4 taps per second, 6+ taps).
- *Rapid*: mash as fast as you can (roughly 8–10 taps per second, 4+ taps).
- If you pause too long in the middle, the earlier taps resolve as their own
  gesture (e.g. 2 taps + pause = double tap).
- For the 3 s hold in a test: hold down continuously — don't lift at 0.7 s.

**Note:** the physical pad is single-zone, so gestures are distinguished by
count and rhythm; there are no separate head/belly zones.

---

## 4. Mood, bond and persistence

**Where to see it:**
- **Info screen** (single tap): top-right badge `M<mood> B<bond>` (e.g. `M70 B5`)
- Serial: `stats` → `stats: mood=70 bond=5 touches=0 lastSeen=...`
- Serial: `info` → full runtime state

**Mood / bond changes from touch** (all logged above):

| Action | Mood | Bond | Touch counter |
|---|---|---|---|
| Single tap | +2 | — | +1 |
| Double tap | +5 | +2 | +2 |
| Triple tap | +2 | — | +3 |
| Gentle pats (4–5) | +3 | +2 | +n |
| Petting (6+, calm) | +6 | +3 | +n |
| Rapid mashing | −4 | — | +n |
| Long press (cute loop) | +4 | +1 | +1 |

**Test it:**
1. Send `reset` → `Reset: mood=70 bond=5 touches=0`.
2. Pet the pad (6+ calm taps) → `stats` shows mood +6, bond +3, touches +6.
3. Mash it (8+ fast taps) → `stats` shows mood −4 and the same bond.
4. Single tap to the info screen → badge shows the new `M… B…` values.

**Manual overrides (clamped 0–100, saved immediately):**
- `mood 30`, `mood 90`, `bond 50` …
- After setting, `face` applies the mood pool to idle picks.

**Decay:**
- **Runtime decay:** mood drops by 1 every 5 minutes (never below 10). Watch for
  `Mood decay -> N` in the log.
- **Offline decay:** on the first clock sync after a long power-off, mood drops
  by 1 per hour away (max 40, floor 10) and logs
  `Offline decay: X h away, mood A -> B`.
  To test quickly: set `mood 80`, let it save (`sleep` command or `bond`/`mood` or
  any gesture saves immediately), power the board off, and power it back on
  after some hours. A reboot after <1 h away shows no decay.

**Persistence (NVS) test:**
1. `mood 42` → `Mood set to 42` (saved to NVS right away).
2. `bond 17` → `Bond set to 17`.
3. Press the board's reset button (or disconnect/reconnect power, or re-flash).
4. Boot log: `State loaded: mood=42 bond=17 touches=...` — values survived.
5. `reset` restores defaults (mood 70, bond 5, touches 0) and saves.

---

## 5. Night mode

**Automatic (22:00–06:00 local time):**
1. Send `face` and stay idle during night hours.
2. After **20 s** idle the display switches (dimmed, contrast 90) to the night
   screen: crescent moon top-right, twinkling stars, floating `z Z`, and a large
   clock at the bottom. Log: `Night mode on (idle at night)`.
3. **Tap once** → night mode exits (brightness restored, face comes back). This
   tap does not toggle screens or trigger any other gesture.
4. Stay idle another 20 s → night mode enters again.
5. **2 minutes** with no touch → OLED sleeps. Log: `Sleeping (inactivity 2min)`.
   The 2-minute timer restarts when night mode appears.
6. Tap while asleep → `Touched - woke from sleep`, the `waking` stretch pose shows
   for ~1.6 s, then idle resumes. The waking tap is consumed.

**Forced (any time of day):**
- `night on` → immediate night screen, dim contrast, log `Night mode on (forced)`.
  (Also works while asleep — it wakes the display into night mode.)
- `night off` → exits, log `Night mode off`.
- `info` while in night mode shows `screen=NIGHT`.
- `show` / `next` / `face` also leave night mode.
- **Careful:** if it is currently between 22:00 and 06:00, automatic night mode
  will re-enter after another 20 s of idle; that is expected.

**Sleep / wake manual tests:**
- `sleep` → screen goes dark immediately, log `Sleeping (CLI)`.
- `wake` → wakes, stretch pose; log `Woke (CLI)`.
- Touch tests: hold 3 s → forced sleep; tap → wake (consumed).

---

## 6. Special-date events

Automatic (uses the local date from NTP):

| Date | Event | What you see |
|---|---|---|
| **December 25** | Christmas | Santa hat (cone + fluffy brim + pom-pom) perched on the face; moves with the head |
| **January 1** | New Year | Fireworks bursting in the top corners + `New Year!` |
| **Every Friday** | Friday | `Fri-yay!` text in the top-left corner |
| **Every Monday** | Monday | `Ugh, Mon` text in the top-left corner |

Today is **25 December**, so the **Santa hat appears automatically** on boot
(log `Event: Christmas`) — you should already see it on the face, including in
the `show` expression showcase.

**Force any event with the serial CLI:**

| Command | Result |
|---|---|
| `event christmas` | Santa hat on the current face |
| `event newyear` | Fireworks + `New Year!` |
| `event friday` | `Fri-yay!` |
| `event monday` | `Ugh, Mon` |
| `event off` | No event overlay (disables auto too) |
| `event auto` | Back to automatic calendar detection |

Notes:
- A forced event overrides the automatic one until you send `event auto`.
- The overlays are drawn on top of any expression; combine with `show 2` (happy)
  for a festive face.
- The weather overlay (top-right) and event overlays are independent; Friday /
  Monday text is top-left, hat is top-centre, weather icon is top-right.
- `info` shows the active event and whether it is forced, e.g.
  `event=Christmas (auto=Christmas forced=1)`.

---

## 7. Weather reactions

The device fetches current weather from Open-Meteo (Kalpakkam area coordinates
`9.9252, 78.1198` in `firmware/src/main.cpp`):
- on WiFi connect,
- every **15 minutes**,
- whenever you send `weather`.

On every successful fetch it plays a **6-second weather glance**:
- expression changes to a weather-matched mood,
- eyes glance toward the top-right,
- a small weather icon + rounded temperature (`25C`) appears in the top-right
  corner for 6 seconds, then disappears.

| Weather (WMO code) | Icon | Reaction expression |
|---|---|---|
| Clear (0) | Sun with rays | `happy` |
| Cloudy (1–3) | Cloud | `zen` |
| Fog (45–48) | Cloud + fog lines | `confused` |
| Rain / showers (51–67, 80–82) | Cloud + rain lines | `sad` |
| Snow (71–77) | Cloud + snowflakes | `cold` |
| Storm (95+) | Cloud + lightning bolt | `scared` |

**Test it:**
1. `weather` → logs `Weather updated: 25.0 C, code 0 (Clear)`,
   `Reaction: happy (6000 ms)`, `Weather reaction: happy + Clear icon, 25 C`.
   Watch the face become happy with a sun + `25C` in the top-right for 6 s.
2. After 6 s the overlay fades and idle resumes.
3. To test **all six icons** without waiting for the right weather, use the
   built-in demo command:

| Command | Shows |
|---|---|
| `icon clear` | `happy` + sun + temp for 6 s |
| `icon cloudy` | `zen` + cloud + temp for 6 s |
| `icon rain` | `sad` + rain cloud + temp for 6 s |
| `icon snow` | `cold` + snow cloud + temp for 6 s |
| `icon storm` | `scared` + storm cloud with lightning + temp for 6 s |
| `icon fog` | `confused` + fog cloud + temp for 6 s |
| `icon off` | Clears the overlay immediately |

(Each demo logs `Weather demo: <pose> + <icon> icon` and uses the live
temperature if one was fetched, otherwise `0C`.)

4. The **info screen** (single tap) shows the real live weather text at the
   bottom, e.g. `25.0C Clear` — or `Weather unavailable` if no fetch has
   succeeded.
5. Weather fetch failures are logged (`Weather request failed: HTTP ...` /
   `Weather parse error: ...`); check `info`'s `wifi=` / `weather=` fields.

---

## 8. Info screen

Single tap the pad to open, single tap again to return (or it shows when you
wake on that screen).

Shows:
- Top-left: `WiFi OK` or `WiFi OFF`
- Top-right: **`M<mood> B<bond>`** badge (new in Phase 1)
- Centre: large clock `HH:MM AM/PM`
- Below: date `DD-MM-YYYY`
- Bottom: live weather e.g. `25.0C Clear` (or `Weather unavailable`)
- When night mode is active, night screen replaces both face and info screens
  until dismissed.

---

## 9. Serial CLI reference

Type `help` any time for the built-in list.

| Command | Description |
|---|---|
| `help` | List all serial commands |
| `list` | List all 33 expressions with numbers |
| `show <n\|name>` | Hold an expression (number or name, e.g. `show 6`, `show love`, `show heart`) |
| `next` | Next expression (wraps around) |
| `face` / `auto` | Resume autonomous idle mode |
| `info` | Runtime state: screen, sleeping, pose, blink, gaze, mood, bond, event, weather, WiFi |
| `stats` | `mood`, `bond`, `touches`, `lastSeen` |
| `mood <0-100>` | Set mood (saved immediately) |
| `bond <0-100>` | Set bond (saved immediately) |
| `weather` | Fetch weather now and play the 6 s reaction |
| `icon <clear\|cloudy\|rain\|snow\|storm\|fog\|off>` | Demo any weather icon + reaction |
| `event <christmas\|newyear\|friday\|monday\|off\|auto>` | Force or clear calendar events |
| `night on` / `night off` | Force night screen on/off |
| `sleep` / `wake` | Force OLED sleep / wake |
| `reset` | Reset mood=70, bond=5, touches=0 and save |

Aliases accepted for `show`: `heart`/`hearteyes`/`inlove` (love),
`knockedout`/`dead`/`xeyes` (ko), `sideeye` (suspicious), `queasy`/`sweat`
(sick), `mad` (angry), `naughty` (mischief), `sleeping` (asleep). Names are
case-insensitive and ignore spaces/underscores.

---

## 10. Log reference (useful lines to look for)

```
State loaded: mood=70 bond=5 touches=0 lastSeen=...
WiFi connected: IP=...  RSSI=... dBm
NTP synced: DD-MM-YYYY HH:MM
Offline decay: X h away, mood A -> B
Event: Christmas
Weather updated: 25.0 C, code 0 (Clear)
Reaction: happy (6000 ms)
Weather reaction: happy + Clear icon, 25 C
Expression: love (6/33) [show]
Taps: x2, avg gap 180 ms
Single tap - info screen
Single tap - face (boop)
Double tap - love reaction
Petting - purr (hearts)
Rapid taps - annoyed (angry|furious)
Gentle pats - cute
Long press - cute expression loop (20 s)
Cute loop finished
Hold 3s - forced sleep
Sleeping (hold 3s)
Sleeping (inactivity 2min)
Touched - woke from sleep
Night mode on (idle at night)
Night mode on (forced)
Night mode off
Night wake - night screen dismissed
Mood decay -> N
```

---

## 11. Troubleshooting

| Problem | Check |
|---|---|
| OLED blank or garbled after boot | I2C is now 400 kHz. If your module/wires dislike it, lower `Wire.setClock(400000)` in `firmware/src/main.cpp` to `100000` and re-flash |
| Nothing on serial | Close other programs using COM5; baud 115200; on native USB the port re-enumerates after reset |
| Touch taps seem delayed by ~0.4 s | Expected: multi-tap gestures resolve after 380 ms of silence |
| Petting becomes angry (or vice versa) | Calm taps need avg gap ≥ 140 ms; rapid mashing needs avg gap < 140 ms |
| Hold 3 s only starts cute loop | Keep holding without lifting through 3 s |
| Night screen appears after 20 s idle | Expected between 22:00 and 06:00; tap once to dismiss, or use `night off` / `show` / `face` |
| Board seems dead after 2 minutes | OLED is asleep — tap the pad or send `wake` over serial |
| Weather shows 0C in `icon` demo | No real weather fetched yet; send `weather` once |
| `weather` fails | Check `info` for `wifi=1`; WiFi retries every 30 s; hotspot must be 2.4 GHz |
| Clock/date shows `--:--` | NTP needs WiFi; check WiFi logs |

---

## 12. Feature checklist

- [ ] Boot logs: WiFi, NTP, weather, `Event: Christmas`
- [ ] All 33 expressions via `list` + `show` (or triple tap)
- [ ] Blink-hide transition on every pose change
- [ ] Idle blinks, double blinks, saccades, micro-bob, weighted picks
- [ ] Mood pools: `mood 15` vs `mood 90` + `face`
- [ ] Single tap: info ↔ face; info shows `M… B…` badge and clock/date/weather
- [ ] Double tap: love reaction
- [ ] Triple tap: next expression
- [ ] Gentle pats, petting (hearts), rapid mashing (angry), furious mashing
- [ ] Long press 0.7 s: 20 s cute loop
- [ ] Hold 3 s: forced sleep
- [ ] Wake tap: waking pose, tap consumed
- [ ] Persistence: set mood/bond, reboot, `State loaded` matches
- [ ] `reset` restores defaults
- [ ] Night mode auto (after 20 s idle at night) + tap dismiss
- [ ] `night on` / `night off`
- [ ] Inactivity sleep after 2 min and wake-on-touch
- [ ] Events: `event christmas` / `newyear` / `friday` / `monday` / `off` / `auto`
- [ ] Weather reaction on boot / `weather`, all six icons via `icon …`
- [ ] Anti-burn-in drift on a held expression
