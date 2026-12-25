# Pocket Sensei - Testing Guide (Phase 1 + Phase 2)

How to test every feature in the firmware:

- **Phase 1** (sections 1-12): FaceEngine + 37 expressions, idle life,
  live-escalating touch gestures, hold-duration soothing, mood/bond
  persistence, night mode, events, weather reactions, 400 kHz I2C, anti-burn-in
  drift.
- **Phase 2 Milestone 1** (sections 13-17): web dashboard, REST API, mDNS,
  async network worker (weather + WiFi scan), setup portal / captive fallback
  and NVS WiFi credentials.

> Everything below works on the current hardware - no extra parts needed.
> For the full API reference see [WEB_API.md](WEB_API.md).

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

### What you should see on boot (animated splash)

After reset or power-on the OLED plays a ~1.5 s boot animation:

1. **Title row** — `POCKET SENSEI` with two twinkling stars in the corners
   (they pulse big → small → dot).
2. **Greeting row** — `Hello friend!` flanked by two little bouncing hearts.
3. **Bouncy mini face** — two round shiny eyes that glance left/right and blink
   every ~1.7 s, with a small smile; the whole face bobs gently up and down.
4. **Status line** — moves through the stages with animated trailing dots and a
   percentage:
   `Loading state... 18%` → `Touch ready... 36%` → `Joining WiFi... 62%` →
   `Almost ready... 86%` → `Ready 100%`.
5. **Progress bar** — a rounded bar along the bottom fills smoothly from 0 to
   100% across those stages.

Then the splash disappears and the normal **smile** face starts (idle engine takes
over: blinks, glances, mood picks). Taps or holds on the touch pad **during the
splash are ignored**, so don't start a gesture until the face appears.

> The stages are boot pacing/feedback: by the time the splash starts, NVS state
> (`loadState()`), the touch interrupt and the OLED are already initialised, and
> WiFi association was kicked off just before it. `Joining WiFi` is a status
> label, not a blocking wait — the actual `WiFi connected` / NTP / weather logs
> can appear during the splash or a few seconds after it.

### What the serial log should show at boot

```
Pocket Sensei Phase 1 starting... (type 'help' for test commands)
State loaded: mood=70 bond=5 touches=0 lastSeen=...
WiFi creds: secrets.h (SSID "BOTPH")
(... help text ...)
Touch: interrupt ready on GPIO4 (falling/rising edges, 8 ms debounce)
Web: server started on port 80
WiFi connected: IP=10.180.194.6  RSSI=-48 dBm
mDNS: http://pocket-sensei.local/
NTP synced: ...
Event: Christmas
Weather fetch started (async)...
Weather updated: 25.0 C, code 0 (Clear)
Reaction: happy (6000 ms)
Weather reaction: happy + Clear icon, 25 C
Weather fetch OK
```

The exact order can vary slightly (NTP/weather take a few seconds; the first
weather fetch now runs in the background worker, so `Weather fetch started
(async)...` appears immediately and the result follows a few seconds later).
The boot splash itself prints nothing extra to serial — the `Touch: interrupt
ready` line is printed just before it starts, and `WiFi connected` / `mDNS:`
/ `NTP synced` / `Weather updated` arrive whenever the background connection
completes. `WiFi creds:` shows `secrets.h` or `NVS` (credentials saved through
the setup portal, see section 15).

---

## 1. Expression showcase — test all 37 faces

Send these commands in the serial console:

| Command | What to do |
|---|---|
| `list` | Prints all 37 expressions with their numbers |
| `show <n>` or `show <name>` | Holds one expression (blink-hide transition) until you change it. A bare number also works: just type `6` |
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
| 33 | `enraged` | Heavier brows, wider gritted teeth, twin pulsing anger veins, 4 steam puffs, flickering corner flames, two-axis shake |
| 34 | `livid` | Maximum rage: massive brows, wide strained ring eyes, giant serrated fanged maw, forehead vein, flickering lightning bolts, 6 steam puffs, 4 big flames, heavy wide shake, and a periodic inverted-screen "seeing red" flash |
| 35 | `bliss` | Deep calm: closed content eyes with lashes, strong blush, gentle smile, slow drifting hearts, soft twinkling sparkles, slow breathing bob |
| 36 | `euphoric` | Peak joy: delighted `^ ^` eyes, wide open smile with tongue, strong blush, rising hearts on both sides, 4 bright sparkles, excited bouncing bob |

> Indices 0–32 are unchanged, so old numbers and names still map to the same faces.
> Aliases for the new faces: `rage` / `fuming` → `enraged`,
> `seething` / `berserk` → `livid`, `blissful` / `content` → `bliss`,
> `euphoria` / `ecstatic` / `overjoyed` → `euphoric`.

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

Touch is now **interrupt-driven**: a hardware interrupt (GPIO4 `CHANGE`, 8 ms
debounce) timestamps every press and release into a queue. Even a very short tap
or a tap during an OLED refresh / weather fetch is captured, so taps are not
missed by the main loop. See `touch` in the console to confirm interrupts are
firing (`irq=` increases when you tap).

Only the first three taps wait for silence before reacting:
- **320 ms** after tap 1 (so a single tap toggles the screen quickly)
- **380 ms** after tap 2 (room for triple taps and the sleep combo)

**From the 4th tap on, the reaction updates live on the tap itself** — no
waiting for silence. Fast tapping (average gap **< 215 ms**) escalates anger;
calm tapping (average gap **≥ 215 ms**) escalates soothing. The level is based
on the streak count, and the reaction lingers after you stop; a **1.5 s pause**
ends the live streak (log `Live rapid/calm ended at xN`).

### 3.1 Live anger escalation (fast tapping, avg gap < 215 ms)

| Tap count | Level | Face | Linger | Log |
|---|---|---|---|---|
| 4 | angry | `angry` | 2.5 s | `Live rapid x4 - angry! keep tapping: x8 furious, x12 enraged, x16 livid` |
| 8 | furious | `furious` | 3.5 s | `Escalated x8 - FURIOUS! keep tapping: x12 enraged, x16 livid` |
| 12 | enraged | `enraged` | 4.8 s | `Escalated x12 - ENRAGED! keep tapping: x16 livid` |
| 16+ | livid (max) | `livid` | 6.5 s | `Escalated x16 - LIVID!! (max anger)` |

Each threshold fires on the tap that reaches it, so you see `angry` at tap 4,
`furious` at tap 8, `enraged` at tap 12 and `livid` at tap 16 **while you are
still tapping**. Keep tapping past 16 and it stays at `livid`. When you stop,
the face lingers for that level's linger time, then idle resumes.

### 3.2 Live calm escalation (calm tapping, avg gap ≥ 215 ms)

| Tap count | Level | Face | Linger | Log |
|---|---|---|---|---|
| 4 | gentle pats | `cute` | 3.0 s | `Live calm x4 - gentle pats (cute)! keep tapping: x6 love, x10 bliss, x15 euphoric` |
| 6 | petting | `love` (hearts) | 4.5 s | `Escalated x6 - petting (love, hearts)! keep tapping: x10 bliss, x15 euphoric` |
| 10 | bliss | `bliss` | 5.5 s | `Escalated x10 - bliss! keep tapping: x15 euphoric` |
| 15+ | euphoric (max) | `euphoric` | 6.5 s | `Escalated x15 - EUPHORIC!! (max soothing)` |

The calm/rapid split is decided from the average gap at the 4th tap and stays
fixed for that streak.

### 3.3 Hold-duration soothing (keep holding)

Holding the pad down soothes the longer you hold. It starts at **0.7 s** and
escalates while your finger stays down:

| Held for | Face | Linger after release | Log |
|---|---|---|---|
| 0.7 s | `cute` | 3.0 s | `Long press - soothing: cute (hold 2.5 s love, 5 s bliss, 8 s euphoric)` |
| 2.5 s | `love` | 4.5 s | `Soothing escalated L2 - love (held 2.5 s)` |
| 5.0 s | `bliss` | 6.0 s | `Soothing escalated L3 - bliss (held 5.0 s)` |
| 8.0 s+ | `euphoric` | 7.5 s | `Soothing escalated L4 - euphoric (held 8.0 s)` |

On release the current face lingers for its level's linger time, then idle
resumes: `Soothing released: euphoric after 10.5 s (lingers 7.5 s)`.

> **Hold soothing never sleeps**, no matter how long you hold (10 s, 30 s, …).
> The old 20 s cute loop is gone. Sleep now requires the explicit combo below.

### 3.4 Sleep combo — double tap, then hold the third press 10 s

1. Double tap (two quick taps within the normal window).
2. Press again **immediately** — the third press must start within **380 ms**
   of the second tap's release.
3. **Keep holding** that third press — do not lift your finger:
   - after **0.35 s** the OLED shows `sleepy` plus a fixed **`Sleep in 10s`**
     countdown text and a **progress bar** along the bottom edge. The bar fills
     as you keep holding, counts `10s → 9s → … → 1s`, and pulses in the last
     3 seconds. The serial log shows
     `Sleep armed - KEEP HOLDING 9.6 s more to sleep (10 s total; watch the OLED countdown, release cancels)`
     and then once per second
     `Sleep countdown: 9 s left (keep holding)`, `8 s left`, … `1 s left`
   - keep holding until **10 s total** → the bar fills, the OLED sleeps, and the
     log shows
     `Sleeping (double-tap + hold 10s)` and
     `Sleep: double-tap + hold 10 s - forced sleep`
   - release **before 10 s** → sleep is cancelled, the log shows
     `Sleep cancelled - released after X s (need full 10 s hold)` and the face
     returns to idle
4. A **quick third press** (released in under 0.35 s) is not a sleep attempt —
   it still counts as a normal **triple tap** (next expression).
5. Once asleep, the release of your finger is consumed; the dim/sleeping OLED
   stays off until you **tap the pad again** or send `wake` (`Touched - woke from sleep`).

> **If it keeps saying `Sleep cancelled - released after 0.6 s / 1.9 s / 3.1 s`,
> the combo worked and armed correctly — the finger was simply lifted before the
> 10 s mark.** Keep the third press down until the `Sleep in Ns` bar on the OLED
> reaches the end (or the serial log counts down to `Sleeping (double-tap + hold 10s)`).

Sleep is only entered by this combo, by 2 minutes of inactivity, or by the CLI
`sleep` command. Petting, rapid tapping and hold soothing never put it to sleep.

### 3.5 Gesture summary

| Gesture | How | What happens | Serial log |
|---|---|---|---|
| **Single tap** | 1 tap, wait ~0.32 s | Toggles **face ↔ info screen** (returning to face shows a smile boop) | `Taps: x1, avg gap 0 ms`, `Single tap - info screen` / `Single tap - face (boop)` |
| **Double tap** | 2 taps, next press within ~320 ms | Love reaction (random of love / kiss / wink / cute / shy) for 4 s, back to face screen | `Taps: x2, avg gap … ms`, `Double tap - love reaction` |
| **Triple tap** | 3 quick taps, each next press within ~380 ms, third released in under 0.35 s | Shows the **next expression** and holds it (steps through all 37) | `Taps: x3 ...`, `Expression: <name> (n/37) [next]` |
| **Fast tapping** | 4+ taps, avg gap **< 215 ms** | Live escalation: 4 `angry` → 8 `furious` → 12 `enraged` → 16+ `livid` (see 3.1) | `Taps: x4, avg gap … ms -> live rapid (reacting now)`, `Live rapid x4 - angry! ...`, `Escalated xN ...` |
| **Calm tapping / petting** | 4+ taps, avg gap **≥ 215 ms** | Live escalation: 4 `cute` → 6 `love` → 10 `bliss` → 15+ `euphoric` (see 3.2) | `Taps: x4, avg gap … ms -> live calm (reacting now)`, `Live calm x4 - gentle pats (cute)! ...`, `Escalated xN ...` |
| **Hold soothing** | Hold **0.7 s+**, any length | `cute` at 0.7 s → `love` at 2.5 s → `bliss` at 5 s → `euphoric` at 8 s; lingers 3 / 4.5 / 6 / 7.5 s after release; never sleeps (see 3.3) | `Long press - soothing: cute ...`, `Soothing escalated L2/L3/L4 ...`, `Soothing released: ...` |
| **Sleep combo** | Double tap, then press + hold the third press **10 s** | 0.35 s: `sleepy` + `Sleep in 10s` countdown + progress bar (armed); keep holding → bar fills, 10 s: OLED sleep; release early cancels (see 3.4) | `Sleep armed - KEEP HOLDING …`, `Sleep countdown: N s left (keep holding)`, `Sleeping (double-tap + hold 10s)`, `Sleep: double-tap + hold 10 s - forced sleep`, or `Sleep cancelled - released after … (need full 10 s hold)` |
| **Wake tap** | Tap while display is asleep | Wakes the board, shows the `waking` stretch pose briefly; this tap is **consumed** (no screen toggle, no gesture) | `Touched - woke from sleep` |
| **Night mode tap** | Tap while the dim night screen is showing | Exits night mode (contrast back to normal, face returns); this tap is **consumed** | `Night wake - night screen dismissed`, `Night mode off` |

**Tips for getting the gestures right:**
- For single/double/triple taps, the next finger-down must happen before the
  silence window expires (320 ms after tap 1, 380 ms after tap 2). Each tap
  itself can be as short as you like.
- *Calm tapping (cute → love → bliss → euphoric)*: tap like slow typing, about
  **3 taps per second** (~250–320 ms between taps, 4+ taps; average gap must
  stay **≥ 215 ms**). Keep tapping without a 1.5 s pause to escalate.
- *Fast tapping (angry → furious → enraged → livid)*: tap faster, about
  **5+ taps per second** (~170–200 ms between taps; average gap must be
  **< 215 ms**). Start from idle: taps 1–3 just build the streak (you may see
  info/love/next-expression after a pause, but if you keep tapping the 4th tap
  takes over live), tap 4 = angry, 8 = furious, 12 = enraged, 16 = livid.
- If you pause longer than 1.5 s mid-streak, the live streak ends (the current
  reaction still lingers) and the next tap starts a fresh count.
- If you pause too long during taps 1–3, the earlier taps resolve as their own
  gesture (e.g. 2 taps + pause = double tap).
- For **hold soothing**, just press and keep holding; watch it climb from cute
  to euphoric at 2.5 / 5 / 8 s. You can lift at any time — it lingers, never sleeps.
- For the **sleep combo**: double tap, then press down again right away and
  hold. After ~0.35 s you should see `sleepy` with `Sleep in 10s` and a growing
  progress bar at the bottom of the OLED. **Keep holding until the bar fills and
  the screen turns off** (10 s total). If you let go before 10 s it cancels. A
  quick third tap gives triple tap instead.
- The logs always show the real tap count (e.g. `Taps: x2, avg gap 180 ms`),
  never `x0`. An empty sequence can never trigger a reaction.
- The average gap is measured between finger releases. Use
  `Taps: x5, avg gap 200 ms` (fast) or `Taps: x6, avg gap 240 ms` (calm) as targets.

**Check touch input and reactions:**
1. Send `touch` → shows `pin=`, `down=`, `pending=`, `taps=`, `ring=`, `irq=`,
   `dropped=`, `skipped=`, then `lastGesture=`, `lastTapLen=`, and a live line
   `touch: live=none x0 lvl=0 sleepCand=0 sleepArmed=0 sootheLvl=0` (during a
   streak: `live=rapid x8 lvl=2` or `live=calm x10 lvl=3`, etc.).
2. Tap the pad once and send `touch` again → `irq` should have increased by 2
   (press + release), `lastTapLen` should be ~50–200 ms, and `lastGesture=single`
   after ~0.32 s. If `irq` stays 0 when you touch, the TTP223 output is not
   reaching GPIO4 (check wiring/power).
3. Use `sim <gesture>` to test the gesture logic without the pad (it wakes the
   board and exits night mode first). Wait for the previous sim to finish
   (about 2 s for tap streaks, ~11 s for `soothe`/`sleep`) before sending the next:
   - `sim tap` → single tap: info screen, `Taps: x1`
   - `sim double` → love reaction, `Taps: x2`
   - `sim triple` → next expression, `Taps: x3`
   - `sim pats` → live calm x4 → `cute` (3000 ms), no further levels
   - `sim pet` → live calm x4 `cute` → x6 `love` (4500 ms)
   - `sim bliss` → x4 `cute` → x6 `love` → x10 `bliss` (5500 ms)
   - `sim euphoric` → x4 → x6 → x10 → x15 `euphoric` (6500 ms, max)
   - `sim rapid` → live rapid x4 `angry` (2500 ms), streak ends at x5
   - `sim furious` → x4 `angry` → x8 `furious` (3500 ms)
   - `sim enraged` → x4 → x8 → x12 `enraged` (4800 ms)
   - `sim livid` → x4 → x8 → x12 → x16 `livid` (6500 ms, max)
   - `sim long` → 0.9 s hold: `cute` at 0.7 s, released 0.9 s, lingers 3.0 s
   - `sim soothe` → 10.5 s hold: `cute` → `love` (2.5 s) → `bliss` (5 s) →
     `euphoric` (8 s), stays awake past 10 s, lingers 7.5 s after release
   - `sim cancel` → double tap + third press held 1.5 s then release:
     `Sleep armed - KEEP HOLDING …`, `Sleep countdown: 9 s left (keep holding)`,
     then `Sleep cancelled - released after 1.5 s (need full 10 s hold)`
   - `sim sleep` → double tap + third press held 10.2 s: arms at ~0.35 s (OLED
     shows the `Sleep in Ns` countdown + progress bar), logs countdown
     `9 s left` … `1 s left`, then sleeps at 10 s
     (`Sleeping (double-tap + hold 10s)`); release is consumed because the
     board is already asleep — send `wake` or tap the pad to wake

   `sim` prints `Sim: queued N tap(s), M ms apart` and, for each command, a
   matching `Sim: …` description line. During `soothe`, `touch`/`info` at ~9 s
   should show `sootheLvl=4`, `pose=euphoric`, `sleeping=0`, `down=1`.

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
| Calm streak x4 (gentle pats, cute) | +3 | +2 | counted per tap |
| Calm streak x6 (petting, love) | +3 | +1 | +1 per tap |
| Calm streak x10 (bliss) | +2 | +1 | +1 per tap |
| Calm streak x15 (euphoric) | +2 | +1 | +1 per tap |
| Fast streak x4 (angry) | −3 | — | +1 per tap |
| Fast streak x8 (furious) | −4 | — | +1 per tap |
| Fast streak x12 (enraged) | −5 | — | +1 per tap |
| Fast streak x16 (livid) | −6 | — | +1 per tap |
| Hold soothing start (0.7 s, cute) | +3 | +1 | +1 |
| Hold soothing L2 (2.5 s, love) | +2 | +1 | — |
| Hold soothing L3 (5 s, bliss) | +2 | +1 | — |
| Hold soothing L4 (8 s, euphoric) | +2 | +1 | — |

Mood and bond changes are applied at each escalation step (the x4 step counts
as the first step of the streak). Sleeping, single and triple taps also add to
the touch counter as before.

**Test it:**
1. Send `reset` → `Reset: mood=70 bond=5 touches=0`.
2. Pet the pad with 6 calm taps (~240 ms apart) → `stats` shows mood +6
   (+3 pats +3 petting), bond +3 (+2 +1), touches +6.
3. Mash it with 8 fast taps (avg gap < 215 ms) → `stats` shows mood −7
   (−3 angry, −4 furious) and the same bond.
4. Mash 16 fast taps → mood −18 total (−3, −4, −5, −6) and face `livid`.
5. Hold the pad ~10.5 s → mood +9 (+3 start, +2 × 3 escalations), bond +4, touches +1.
6. Single tap to the info screen → badge shows the new `M… B…` values.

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
- Touch tests: **double tap, then press and hold the third press 10 s** →
  `sleepy` + `Sleep in Ns` countdown/progress bar at 0.35 s, forced sleep at
  10 s (`Sleeping (double-tap + hold 10s)`); releasing early cancels
  (`Sleep cancelled - released after … (need full 10 s hold)`). A plain long
  hold only soothes (cute → love → bliss → euphoric) and never sleeps.
  Tap → wake (consumed).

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
1. `weather` → returns at once with `Weather fetch started (async)...` (the
   HTTPS fetch runs in the background worker since Phase 2); a moment later
   logs `Weather updated: 25.0 C, code 0 (Clear)`,
   `Reaction: happy (6000 ms)`, `Weather reaction: happy + Clear icon, 25 C`,
   `Weather fetch OK`.
   Watch the face become happy with a sun + `25C` in the top-right for 6 s.
   If another network job (weather fetch or WiFi scan) is already running, the
   request is ignored with a message instead of stacking up (`weather` returns
   immediately and `/api/weather/refresh` answers 409).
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
| `list` | List all 37 expressions with numbers |
| `show <n\|name>` | Hold an expression (number or name, e.g. `show 6`, `show love`, `show heart`). A bare number like `6` also works; new faces are `33`–`36` (`enraged`, `livid`, `bliss`, `euphoric`) |
| `next` | Next expression (wraps around) |
| `face` / `auto` | Resume autonomous idle mode |
| `info` | Runtime state: screen, sleeping, pose, blink, gaze, mood, bond, event, weather, WiFi, touch summary, a `live=… xN lvl=N sleepCand=… sleepArmed=… sootheLvl=…` line, and a `web= mdns= portal= portalAuto= portalTrying= creds= heap= loopMaxGap=` line |
| `stats` | `mood`, `bond`, `touches`, `lastSeen` |
| `touch` | Touch diagnostics: pin level, pending taps, queue, IRQ count, dropped edges, last gesture, last tap length, plus the live-streak/sleep/soothe line |
| `sim <gesture>` | Test gesture logic over serial without the pad (uses the same interrupt-event queue). See the list in section 3.5: `tap`, `double`, `triple`, `pats`, `pet`, `bliss`, `euphoric`, `rapid`, `furious`, `enraged`, `livid`, `long`, `soothe`, `cancel`, `sleep` |
| `mood <0-100>` | Set mood (saved immediately) |
| `bond <0-100>` | Set bond (saved immediately) |
| `weather` | Start an async weather fetch in the background worker; when it finishes, play the 6 s reaction. Logs `Weather fetch started (async)...` then `Weather updated` / `Reaction` / `Weather reaction` / `Weather fetch OK` |
| `icon <clear\|cloudy\|rain\|snow\|storm\|fog\|off>` | Demo any weather icon + reaction |
| `event <christmas\|newyear\|friday\|monday\|off\|auto>` | Force or clear calendar events |
| `night on` / `night off` | Force night screen on/off |
| `sleep` / `wake` | Force OLED sleep / wake |
| `reset` | Reset mood=70, bond=5, touches=0 and save |
| `web` | Web dashboard URL, mDNS state, credentials source (`secrets.h` / `nvs`) and setup portal state |
| `portal` / `portal on` / `portal off` | Show portal state / open the setup AP `Pocket-Sensei-Setup` at `192.168.4.1` / close it (STA stays connected; manual close suppresses auto-reopen this boot) |
| `wifi reset` | Forget the WiFi credentials saved in NVS and reboot (falls back to `secrets.h`). Needs serial access |
| `heap` | Free heap, minimum free heap, heap size, largest allocatable block, network worker stack free and `loopMaxGap` |

Aliases accepted for `show`: `heart`/`hearteyes`/`inlove` (love),
`knockedout`/`dead`/`xeyes` (ko), `sideeye` (suspicious), `queasy`/`sweat`
(sick), `mad` (angry), `rage`/`fuming` (enraged), `seething`/`berserk` (livid),
`blissful`/`content` (bliss), `euphoria`/`ecstatic`/`overjoyed` (euphoric),
`naughty` (mischief), `sleeping` (asleep). Names are case-insensitive and
ignore spaces/underscores.

---

## 10. Log reference (useful lines to look for)

```
State loaded: mood=70 bond=5 touches=0 lastSeen=...
WiFi creds: secrets.h (SSID "BOTPH")
WiFi creds: NVS (SSID "...")
Touch: interrupt ready on GPIO4 (falling/rising edges, 8 ms debounce)
Web: server started on port 80
WiFi connected: IP=...  RSSI=... dBm
mDNS: http://pocket-sensei.local/
mDNS: failed to start
NTP synced: DD-MM-YYYY HH:MM
Offline decay: X h away, mood A -> B
Event: Christmas
Weather fetch started (async)...
Weather updated: 25.0 C, code 0 (Clear)
Reaction: happy (6000 ms)
Weather reaction: happy + Clear icon, 25 C
Weather fetch OK
Weather fetch failed: ...
Woke (web)
Taps: x1, avg gap 0 ms
Single tap - info screen
Sim: queued 1 tap(s), 0 ms apart
Touch sim: ... / Sim ignored: touch input is currently down
Sim: exited night mode first
WiFi scan: 3 network(s)
Portal: setup AP "Pocket-Sensei-Setup" open at http://192.168.4.1/ (web request)
Portal: setup AP "Pocket-Sensei-Setup" open at http://192.168.4.1/ (CLI)
Portal: setup AP "Pocket-Sensei-Setup" open at http://192.168.4.1/ (no WiFi link for 60 s, auto fallback)
Portal: already open
Portal: setup AP closed (still connected to saved WiFi)
Portal: setup AP closed; retrying saved WiFi...
Portal: already off
Portal: open took N ms (WiFi driver)
Portal: close took N ms (WiFi driver)
Portal: trying to join "BOTPH"...
Portal: joined "BOTPH"; credentials saved to NVS (portal closed)
Portal: could not join "BOTPH" (timeout); saved credentials unchanged
Portal: closed automatically (WiFi connected)
WiFi credentials cleared from NVS; rebooting...
WiFi connection lost
WiFi retry...
Net worker: failed to start (weather/scan disabled)
web: server=1 mdns=1 creds=secrets.h ssid="BOTPH"
web: dashboard http://10.180.194.6/  (http://pocket-sensei.local/)
web: setup portal off (Setup portal is off)
web: setup portal ON - join WiFi "Pocket-Sensei-Setup" then open http://192.168.4.1/  (Setup portal is open)
heap: free=157596 minFree=91744 size=281996 maxAlloc=114676 netStackFree=6712 loopMaxGap=148 ms
info: web=1 mdns=1 portal=0 portalAuto=0 portalTrying=0 creds=secrets.h heap=157596 loopMaxGap=148
Expression: love (6/37) [show]
Expression: enraged (33/37) [show]
Expression: livid (34/37) [show]
Expression: bliss (35/37) [show]
Expression: euphoric (36/37) [show]
Taps: x2, avg gap 180 ms
Single tap - info screen
Single tap - face (boop)
Double tap - love reaction
Taps: x3, avg gap 180 ms
Expression: happy (2/37) [next]
Taps: x4, avg gap 200 ms -> live rapid (reacting now)
Reaction: angry (2500 ms)
Live rapid x4 - angry! keep tapping: x8 furious, x12 enraged, x16 livid
Reaction: furious (3500 ms)
Escalated x8 - FURIOUS! keep tapping: x12 enraged, x16 livid
Reaction: enraged (4800 ms)
Escalated x12 - ENRAGED! keep tapping: x16 livid
Reaction: livid (6500 ms)
Escalated x16 - LIVID!! (max anger)
Live rapid ended at x16 (last level livid)
Taps: x4, avg gap 240 ms -> live calm (reacting now)
Reaction: cute (3000 ms)
Live calm x4 - gentle pats (cute)! keep tapping: x6 love, x10 bliss, x15 euphoric
Reaction: love (4500 ms)
Escalated x6 - petting (love, hearts)! keep tapping: x10 bliss, x15 euphoric
Reaction: bliss (5500 ms)
Escalated x10 - bliss! keep tapping: x15 euphoric
Reaction: euphoric (6500 ms)
Escalated x15 - EUPHORIC!! (max soothing)
Live calm ended at x15 (last level euphoric)
Long press - soothing: cute (hold 2.5 s love, 5 s bliss, 8 s euphoric)
Soothing escalated L2 - love (held 2.5 s)
Soothing escalated L3 - bliss (held 5.0 s)
Soothing escalated L4 - euphoric (held 8.0 s)
Soothing released: euphoric after 10.5 s (lingers 7.5 s)
Sleep armed - KEEP HOLDING 9.6 s more to sleep (10 s total; watch the OLED countdown, release cancels)
Sleep countdown: 9 s left (keep holding)
Sleep countdown: 8 s left (keep holding)
...
Sleep countdown: 1 s left (keep holding)
Sleep cancelled - released after 1.5 s (need full 10 s hold)
Sleeping (double-tap + hold 10s)
Sleep: double-tap + hold 10 s - forced sleep
Sleeping (inactivity 2min)
Touched - woke from sleep
Night mode on (idle at night)
Night mode on (forced)
Night mode off
Night wake - night screen dismissed
Mood decay -> N
Sim: queued 2 tap(s), 180 ms apart
Sim: long press (held 0.9 s -> cute soothing, then lingers)
Sim: hold 10.5 s (cute -> love -> bliss -> euphoric; stays soothing past 10 s, never sleeps)
Sim: double tap + hold third press 1.5 s then release (sleep cancelled)
Sim: double tap + hold third press 10.2 s (sleeps at 10 s; send wake or tap to wake)
touch: pin=0 down=0 pending=0 taps=0 ring=0 irq=14 dropped=0 skipped=2
touch: lastGesture=double (1 s ago) lastTapLen=87 ms
touch: live=none x0 lvl=0 sleepCand=0 sleepArmed=0 sootheLvl=0
info: touch down=0 pending=0 taps=0 last=double irq=14 dropped=0
info: live=none x0 lvl=0 sleepCand=0 sleepArmed=0 sootheLvl=0
```

---

## 11. Troubleshooting

| Problem | Check |
|---|---|
| OLED blank or garbled after boot | I2C is now 400 kHz. If your module/wires dislike it, lower `Wire.setClock(400000)` in `firmware/src/main.cpp` to `100000` and re-flash |
| Nothing on serial | Close other programs using COM5; baud 115200; on native USB the port re-enumerates after reset |
| Touch taps seem delayed by ~0.3–0.4 s | Expected: single taps resolve after 320 ms of silence; sequences of 2+ taps wait 380 ms after the last tap |
| Every touch gives "Gentle pats - cute" / `Taps: x0` | Fixed: the real tap count is now passed to the gesture handler; re-flash the latest firmware |
| No reaction to touch, `touch` shows `irq=0` | Hardware path: check TTP223 VCC/GND/OUT to GPIO4 and that OUT goes HIGH when touched. Use `sim double` / `sim pet` to confirm firmware reactions |
| `sim` says it is ignored | Wait for queued simulated taps to finish (about 2 s) or release the pad if it is being held |
| `dropped=` increases in `touch` | Touch events overflowed the 64-event queue (only likely during a long network stall with constant tapping); release for a moment and retry |
| Calm petting becomes angry (or vice versa) | Calm taps need avg gap ≥ 215 ms; fast tapping needs avg gap < 215 ms. Check the `Taps: x4, avg gap Y ms -> live rapid/calm` log line |
| Cannot get angry at all | Target `avg gap < 215 ms`: 4+ taps at about 0.17–0.20 s between taps. The reaction only starts on the 4th tap. `sim rapid` proves the angry face works; `show angry` holds it directly |
| Anger stops at `angry` or `furious` | Escalation is live and needs a continuous fast streak: 4 = angry, 8 = furious, 12 = enraged, 16 = livid. A pause over 1.5 s ends the streak (`Live rapid ended at xN`) and the next tap starts over |
| Calm petting never reaches `bliss`/`euphoric` | Keep tapping without a pause: 4 = cute, 6 = love, 10 = bliss, 15 = euphoric. A pause over 1.5 s ends the streak |
| Holding longer never sleeps (old cute loop gone) | Expected: hold soothing escalates cute (0.7 s) → love (2.5 s) → bliss (5 s) → euphoric (8 s) and never sleeps. Sleep needs the combo: double tap, then press and hold the third press 10 s |
| Sleep combo does nothing / becomes triple tap | The third press must start within 380 ms of the second tap release and be held past 0.35 s (`sleepy` + `Sleep in Ns` countdown appear, log `Sleep armed`). A quick third tap (< 0.35 s) is a triple tap |
| `Sleep armed` appears, then `Sleep cancelled - released after 0.6 s / 1.9 s / 3.1 s` | The combo worked and armed correctly — the finger was lifted before the full 10 s. **Keep holding the third press** until the OLED `Sleep in Ns` countdown/progress bar fills and the screen turns off. The log counts down `Sleep countdown: N s left` every second after arming. Do not lift when `sleepy` first appears |
| `sim sleep` ends with the board asleep and no further replies | Expected — it sleeps at 10 s; send `wake` or tap the pad |
| `sim` ignored | A previous `sim` is still running (see `touch`: `down=1`, `live=rapid/calm`, `sleepArmed=1`), or the pad is physically held. Wait for it to finish (about 1–2 s for streaks, ~11 s for `soothe`/`sleep`) and retry |
| `Unknown command '0'` | Fixed: a bare expression number like `0` or `6` now selects that expression; you can also use `show 0` |
| Night screen appears after 20 s idle | Expected between 22:00 and 06:00; tap once to dismiss, or use `night off` / `show` / `face` |
| Board seems dead after 2 minutes | OLED is asleep — tap the pad or send `wake` over serial |
| Weather shows 0C in `icon` demo | No real weather fetched yet; send `weather` once |
| `weather` fails | Check `info` for `wifi=1`; WiFi retries every 30 s; hotspot must be 2.4 GHz |
| Clock/date shows `--:--` | NTP needs WiFi; check WiFi logs |
| Dashboard does not open at `http://pocket-sensei.local/` | Some networks/OS versions block mDNS; use the IP address from `web` or `info` (`http://<ip>/`). Your phone/PC must be on the same WiFi network; `web` should show `server=1 mdns=1` |
| Dashboard loads but values never update | The page polls `/api/status` every 2 s. Check the browser is on the same LAN as the board and no client isolation is enabled on the WiFi |
| `/api/weather/refresh` or WiFi scan returns 409 | The background worker runs one job at a time. Wait for `net.busy` / `weather.busy` to clear (a few seconds) and retry |
| Status polls feel slower while a WiFi scan runs | Expected: the ESP32-C3 has one radio, so scanning briefly takes it off-channel. The face and touch keep running and `loopMaxGap` stays small; polls recover when the scan finishes (~3 s) |
| Setup AP `Pocket-Sensei-Setup` not visible | Open it with `portal on` or the dashboard portal toggle, or let the board stay 60 s without WiFi. A manual close suppresses auto-reopen until reboot; `portal` shows the state. Check with a phone/PC WiFi list (2.4 GHz) |
| Portal join fails: `Could not join "..." (timeout)` | 15 s timeout. Check the SSID exists on 2.4 GHz (ESP32-C3 is 2.4 GHz only), password is 8-64 characters (or empty for an open network) and signal is strong enough. Saved credentials are unchanged and the portal stays open for another try |
| Joining from the dashboard over home WiFi drops the request | Expected: `/api/wifi/connect` drops the old STA link while trying the new credentials. On success the device saves and joins (portal closes); on timeout it reconnects to the saved network after ~15 s. Watch the live 202/countdown from a phone/laptop joined to `Pocket-Sensei-Setup` |
| No captive redirect when opening a random URL on the setup AP | On the AP every DNS name resolves to the device and unknown paths redirect to `http://192.168.4.1/`. Phones using private DNS / HTTPS-first may skip it; open `http://192.168.4.1/` directly |
| Weather/scan suddenly uses a different network than `secrets.h` | Credentials saved through the setup portal (NVS) override `secrets.h`. Boot log shows `WiFi creds: NVS (SSID "...")`. Run `wifi reset` over serial to clear them and reboot into `secrets.h` |
| Device freezes for seconds after closing the serial console | Fixed: serial logs now go through a ring buffer + writer task (`serial_out.h/.cpp`), so a closed or unread USB console can no longer stall the main loop. Flash the latest firmware and check `loopMaxGap` with `heap` |
| `loopMaxGap` is unexpectedly large (seconds) | Something blocked the loop. `info`, `heap` and the dashboard show `loopMaxGap`; normal is ~80-260 ms after boot and ~310 ms steady. Note what ran just before; `loopMaxGap` only resets on reboot |

---

## 12. Feature checklist

- [ ] Animated boot splash: `POCKET SENSEI` + twinkling stars, `Hello friend!` + bouncing hearts, bouncy blinking mini face, stage status with dots (`Loading state` → `Touch ready` → `Joining WiFi` → `Almost ready` → `Ready`), progress bar smoothly fills to 100%, then smile face appears (~1.5 s); taps during splash are ignored
- [ ] Boot logs: WiFi, NTP, weather, `Event: Christmas`
- [ ] All 37 expressions via `list` + `show` (or triple tap), including `enraged` (33), `livid` (34), `bliss` (35), `euphoric` (36)
- [ ] New animations: `enraged` flames/steam/shake, `livid` bolts/jagged maw/invert flash, `bliss` drifting hearts/sparkles, `euphoric` bouncing hearts
- [ ] Blink-hide transition on every pose change
- [ ] Idle blinks, double blinks, saccades, micro-bob, weighted picks
- [ ] Mood pools: `mood 15` vs `mood 90` + `face`
- [ ] Boot log: `Touch: interrupt ready on GPIO4 ...`
- [ ] `touch` before/after a real tap: `irq` increases, `lastTapLen` is sane, `live=`/`sootheLvl=` line updates
- [ ] `sim tap/double/triple` still work as before
- [ ] `sim pats/pet/bliss/euphoric`: calm live escalation 4/6/10/15
- [ ] `sim rapid/furious/enraged/livid`: anger live escalation 4/8/12/16
- [ ] `sim long` (0.9 s): cute soothing, lingers 3 s
- [ ] `sim soothe` (10.5 s): cute → love → bliss → euphoric, never sleeps, lingers 7.5 s
- [ ] `sim cancel`: armed `sleepy` at ~0.35 s, `Sleep countdown: 9 s left`, then cancelled on release at 1.5 s
- [ ] `sim sleep`: armed `sleepy` at ~0.35 s, counts down 9 → 1 s, sleeps at 10 s (`Sleeping (double-tap + hold 10s)`)
- [ ] Bare number (e.g. `6`) selects an expression
- [ ] Single tap: info ↔ face; info shows `M… B…` badge and clock/date/weather
- [ ] Double tap: love reaction
- [ ] Triple tap: next expression (quick third tap < 0.35 s)
- [ ] Real-pad calm tapping: 4 cute → 6 love → 10 bliss → 15 euphoric while tapping
- [ ] Real-pad fast tapping: 4 angry → 8 furious → 12 enraged → 16 livid while tapping
- [ ] Real-pad hold: 0.7 s cute → 2.5 s love → 5 s bliss → 8 s euphoric, lingers after release, never sleeps
- [ ] Real-pad sleep combo: double tap + immediate third press; `sleepy` + `Sleep in Ns` countdown/progress bar at ~0.35 s; keep holding as it counts to 1s and the bar fills; 10 s → sleep; early release cancels
- [ ] Wake tap: waking pose, tap consumed
- [ ] Persistence: set mood/bond, reboot, `State loaded` matches
- [ ] `reset` restores defaults
- [ ] Night mode auto (after 20 s idle at night) + tap dismiss
- [ ] `night on` / `night off`
- [ ] Inactivity sleep after 2 min and wake-on-touch
- [ ] Events: `event christmas` / `newyear` / `friday` / `monday` / `off` / `auto`
- [ ] Weather reaction on boot / `weather`, all six icons via `icon …`
- [ ] Anti-burn-in drift on a held expression

---

## 13. Web dashboard & mDNS (Phase 2)

**Boot check** - after flashing and opening the serial console, look for:

```
Web: server started on port 80
WiFi connected: IP=10.180.194.6  RSSI=-48 dBm
mDNS: http://pocket-sensei.local/
```

Type `web`:

```
web: server=1 mdns=1 creds=secrets.h ssid="BOTPH"
web: dashboard http://10.180.194.6/  (http://pocket-sensei.local/)
web: setup portal off (Setup portal is off)
```

**Open the dashboard** on a phone or PC joined to the same WiFi:

- `http://pocket-sensei.local/` (mDNS), or
- `http://<device-ip>/` (the IP printed by `web` / the boot log).

If `.local` does not resolve (some Windows setups, Android versions and
guest/enterprise WiFi block mDNS), use the IP address - the dashboard itself is
identical.

**What you should see:**

1. A header with the device name and live connection status; the page loads
   fully offline (no external fonts/scripts/CDNs).
2. **OLED preview** mirroring the 128x64 screen (yellow header / blue body
   split like the SSD1306), repainting as the face blinks and animates. It
   dims while the OLED is asleep.
3. **Status tiles**: pose/target, screen (face/info/night), idle seconds, mood,
   bond, touches, WiFi + IP + RSSI, weather text + temperature, free heap and
   `loopMaxGapMs`.
4. **Expressions** - 37 buttons (`neutral` .. `euphoric`), plus **Next** and
   **Auto**.
5. **Mood** and **Bond** sliders, **Reset progress**.
6. **Night on/off**, **Sleep**, **Wake**, **Weather refresh** (with a
   reaction on/off toggle), **Event** buttons/selector (Christmas, New Year,
   Friday, Monday, Off, Auto).
7. **Touch simulator** - one button per gesture: `tap`, `double`, `triple`,
   `pats`, `pet`, `bliss`, `euphoric`, `rapid`, `furious`, `enraged`, `livid`,
   `long`, `soothe`, `cancel`, `sleep`.
8. **WiFi & setup portal** card: portal toggle, **Scan networks**, scan
   results with signal strength/lock, SSID + password fields, **Connect**, and
   the live portal message.

**Try it:**

| Action | Expected |
|---|---|
| Click an expression (e.g. `love`) | OLED switches (blink-hide) and the preview follows; serial logs `Expression: love (6/37) [web]` |
| Click **Next** / **Auto** | Next expression / back to autonomous idle |
| Drag **Mood** to 90, **Bond** to 20 | OLED info screen badge `M90 B20`; `stats` shows the new values; survives reboot |
| Click **Night on**, then **Night off** | OLED shows/hides the moon+stars night screen |
| Click **Sleep**, then **Wake** | OLED off / wakes with stretch pose; serial logs `Woke (web)` |
| Pick `friday`, then `auto` | OLED shows `Fri-yay!` overlay, then returns to the automatic event |
| Click **Weather refresh** | Button shows busy; after ~2 s the weather tile updates and the OLED plays the 6 s weather reaction; serial logs the async fetch lines |
| Click **Reset progress** | Mood 70, bond 5, touches 0 |
| Touch simulator: `tap` | Single-tap behaviour (face <-> info) |
| Touch simulator: `double`, `rapid`, `long`, `cancel`, `sleep` | Same reactions as the serial `sim` commands (see section 3.5) |
| Click **Scan networks** | Spinner while scanning (~3 s), then a sorted list of nearby SSIDs (setup AP name excluded) |
| Click the portal toggle | AP `Pocket-Sensei-Setup` opens/closes; the card shows `Setup portal is open` / `Setup portal closed` |

The page polls `/api/status` every 2 s and repaints the preview every 120 ms.
If the board reboots, the page reconnects on the next poll.

---

## 14. REST API checks (Phase 2)

Full reference: [WEB_API.md](WEB_API.md). Quick manual checks with PowerShell
(`$b = "http://10.180.194.6"`; use your IP or `pocket-sensei.local`):

```powershell
$b = "http://10.180.194.6"

# status
$s = (Invoke-WebRequest "$b/api/status" -UseBasicParsing).Content | ConvertFrom-Json
$s.fw; $s.wifi; $s.weather; $s.diag

# expressions
(Invoke-WebRequest "$b/api/expressions" -UseBasicParsing).Content | ConvertFrom-Json | ForEach-Object { $_.count }

# hold an expression, then auto
Invoke-WebRequest "$b/api/expression" -Method Post -ContentType "application/json" -Body '{"name":"love"}' -UseBasicParsing
Invoke-WebRequest "$b/api/expression" -Method Post -ContentType "application/json" -Body '{"index":36}' -UseBasicParsing
Invoke-WebRequest "$b/api/auto" -Method Post -ContentType "application/json" -Body '{}' -UseBasicParsing

# mood / bond (query-arg fallback works too)
Invoke-WebRequest "$b/api/mood?value=60" -Method Post -UseBasicParsing
Invoke-WebRequest "$b/api/bond" -Method Post -ContentType "application/json" -Body '{"value":10}' -UseBasicParsing

# night / sleep / wake / event / reset
Invoke-WebRequest "$b/api/night" -Method Post -ContentType "application/json" -Body '{"on":true}' -UseBasicParsing
Invoke-WebRequest "$b/api/night" -Method Post -ContentType "application/json" -Body '{"on":false}' -UseBasicParsing
Invoke-WebRequest "$b/api/sleep" -Method Post -UseBasicParsing
Invoke-WebRequest "$b/api/wake" -Method Post -UseBasicParsing
Invoke-WebRequest "$b/api/event" -Method Post -ContentType "application/json" -Body '{"event":"friday"}' -UseBasicParsing
Invoke-WebRequest "$b/api/event" -Method Post -ContentType "application/json" -Body '{"event":"auto"}' -UseBasicParsing
Invoke-WebRequest "$b/api/reset" -Method Post -UseBasicParsing

# touch simulator
Invoke-WebRequest "$b/api/sim" -Method Post -ContentType "application/json" -Body '{"gesture":"double"}' -UseBasicParsing
```

What to verify:

1. **`/api/status`** returns `Cache-Control: no-store`, `fw: "0.2.0"`, the 37-face
   `oled` block, `weather.available` true after the boot fetch, `wifi` connected
   with IP + `mdns: true` + `web: true`, `portal`, `net`, `touch` and `diag`.
2. **`/api/expressions`** returns `count: 37` with indices 0..36
   (`neutral` .. `euphoric`).
3. **`/api/expression`** accepts name or index (and aliases like `heart`); wakes
   from night/sleep; invalid input (unknown name, index 37, -1, empty, `abc`,
   `5.5`) returns **400** with `{"ok":false,"error":"..."}`.
4. **`/api/next`** wraps around the list; **`/api/auto`** returns `mode: "auto"`.
5. **`/api/mood` / `/api/bond`** accept JSON, form or query values 0..100 and
   save them; out-of-range / fractional / missing -> 400.
6. **`/api/sim`**: unknown or missing gesture -> 400; a gesture sent while the
   pad is held or a previous sim is still queued -> 409 with the reason
   (`Touch input is currently down` / `Touch events are still queued ...`).
   `tap` toggles info/face; `double` = love; `triple` = next; `pats`/`pet`/
   `bliss`/`euphoric` and `rapid`/`furious`/`enraged`/`livid` escalate;
   `long` = cute soothing; `soothe` never sleeps; `cancel` arms and cancels the
   sleep combo; `sleep` sleeps (send `/api/wake` or tap to wake).
7. **`/api/night`**, **`/api/sleep`**, **`/api/wake`**, **`/api/event`**,
   **`/api/reset`** behave like their serial counterparts; bad values -> 400.
8. **Unknown routes**: `/api/nope` -> 404 JSON `Unknown API endpoint`;
   `/favicon.ico` -> 204; an unknown path on the home WiFi (STA) -> 302 to `/`
   (never to the setup AP address).
9. **Malformed JSON** body -> 400 JSON error (no crash, server keeps serving).
10. **`/api/weather/refresh`** returns **202** in well under half a second with
    `started: true, async: true`; a second refresh while busy -> 409; a scan
    request while weather is busy -> 409; `{"reaction":"maybe"}` -> 400. The
    fetch finishes in ~1.5-3 s (`weather.busy` true -> false, timestamps
    update, serial logs `Weather fetch started (async)...` -> `Weather updated`
    -> `Reaction` -> `Weather reaction` -> `Weather fetch OK`). Poll
    `/api/status` during the fetch: responses stay fast and `diag.loopMaxGapMs`
    does not jump.
11. **WiFi scan**: `POST /api/wifi/scan` -> 202, second POST -> 409, `GET
    /api/wifi/scan` shows `scanning: true` then results sorted strongest
    first, SSIDs unique, `Pocket-Sensei-Setup` filtered out, each entry has
    `ssid`, `rssi` (int), `secure` (bool); `ageSec` is small; `error` is empty;
    `diag.scanResults` matches the list length. Serial logs `WiFi scan: N
    network(s)`. A single radio briefly slows status polls while scanning, but
    `loopMaxGapMs` stays small.

---

## 15. WiFi setup portal (Phase 2)

The setup portal lets you put the board on a new WiFi network without
re-flashing. It is an open 2.4 GHz AP named **`Pocket-Sensei-Setup`** at
`http://192.168.4.1/` with a captive DNS server, while the normal STA link keeps
running in the background.

**Open / close it:**

1. Serial: `portal on` -> log `Portal: setup AP "Pocket-Sensei-Setup" open at
   http://192.168.4.1/ (CLI)`; `portal` / `web` / `/api/status` show it active
   with SSID and IP; `portal on` again -> `Portal: already open`.
2. Dashboard: toggle the portal switch (or `POST /api/wifi/portal` with
   `{"on":true}` / `{"on":false}`).
3. While the portal is open the normal WiFi stays connected: the dashboard,
   API, mDNS, clock and weather keep working, and the OLED/touch are unaffected.
4. `portal off` -> `Portal: setup AP closed (still connected to saved WiFi)`;
   the AP disappears from the WiFi list; a second `portal off` -> `Portal:
   already off`. A manual close also sets `portal.suppressed: true`, so the
   automatic fallback will not reopen the portal until the next reboot.

**Test from a phone or laptop (recommended - needs a second WiFi client):**

1. List WiFi networks on the phone/laptop -> **`Pocket-Sensei-Setup`** appears
   (open, 2.4 GHz).
2. Join it. The phone may show a "sign in to network" prompt; otherwise open
   `http://192.168.4.1/` or any `http://` address -> the captive DNS answers
   with the device and unknown paths redirect to `http://192.168.4.1/`.
3. The dashboard opens with the WiFi card. Press **Scan networks** -> nearby
   SSIDs (without `Pocket-Sensei-Setup`) appear with signal and lock icons.
4. **Wrong password test:** pick your SSID, type a wrong password, press
   **Connect**. The card shows `Connecting to "<ssid>"...` with a 15 s
   countdown; `GET /api/status` (from the AP client) shows `portal.trying: true`
   and `trySecLeft` counting down; a second connect while trying -> 409
   `Already trying to join a network`. After 15 s the board logs `Portal: could
   not join "<ssid>" (timeout); saved credentials unchanged`; the card shows
   `Could not join "<ssid>" (timeout). Check the password and try again.`; the
   portal stays open and the board reconnects to the previously saved WiFi.
5. **Correct password test:** press **Connect** with the right password (or an
   empty password for an open network). The POST returns 202 `trying: true,
   timeoutSec: 15`; on success the board logs `Portal: joined "<ssid>";
   credentials saved to NVS (portal closed)`, then `WiFi connected` /
   `mDNS: http://pocket-sensei.local/`; the AP closes, `portal.active` is
   false, `wifi.credsFromNvs` is true and `wifi.ssid` is the new network.
6. Reconnect the phone/laptop to your normal WiFi and open the dashboard via
   `http://pocket-sensei.local/` or the new IP. Reboot the board (or `wifi
   reset` then set up again) -> boot log shows `WiFi creds: NVS (SSID
   "<new-ssid>")`, proving the credentials persisted in NVS.
7. **Validation:** empty SSID, password 1-7 characters, password > 64
   characters -> 400 with a clear message and no drop of the current link;
   `/api/wifi/connect` while the portal is closed -> 409 `Open the setup portal
   first`. Passwords are never echoed back in responses or logs.

**Note - testing from a PC on the home WiFi (STA side):** `/api/wifi/connect`
drops the old STA association while it tries the new credentials, so the
client that sent the request loses its TCP connection before the 202 arrives
and cannot poll `/api/status` until the join finishes. That is expected: after
a wrong password the device is unreachable for ~15-17 s and then comes back on
the saved network with the portal still open; after correct credentials it
comes back within ~2-3 s on the new network with the portal closed and
`credsFromNvs: true`. Use the phone-on-AP flow above to observe the 202
response, the live countdown and the 409 "already trying".

**Automatic fallback (60 s offline):**

1. Power the board where its saved WiFi is not reachable (WiFi off / out of
   range) or temporarily break the link, and wait ~60 s.
2. Serial logs `Portal: setup AP "Pocket-Sensei-Setup" open at
   http://192.168.4.1/ (no WiFi link for 60 s, auto fallback)`; the AP becomes
   visible and the captive redirect works for clients on it.
3. The board keeps retrying the saved WiFi every 30 s in the background
   (`WiFi retry...`). When it reconnects, the fallback portal closes itself:
   `Portal: closed automatically (WiFi connected)` and mDNS / dashboard resume.
4. If you close a fallback portal manually, it stays closed for that boot
   (`portal.suppressed: true`).

---

## 16. WiFi credential reset & new CLI commands (Phase 2)

| Command | What to check |
|---|---|
| `web` | Prints `web: server=1 mdns=1 creds=secrets.h|nvs ssid="..."`, the dashboard URL(s), and portal state (off / ON with AP SSID, IP and message) |
| `portal` / `portal on` / `portal off` | Portal usage / open / close (see section 15) |
| `wifi reset` | Logs `WiFi credentials cleared from NVS; rebooting...`, the board reboots (ROM boot log), `State loaded` still has your mood/bond, and `WiFi creds: secrets.h (SSID "...")` shows the fallback to `secrets.h`. `web` then reports `creds=secrets.h` and `/api/status` has `wifi.credsFromNvs: false` |
| `heap` | `heap: free=... minFree=... size=... maxAlloc=... netStackFree=... loopMaxGap=... ms` |
| `info` | New last line: `info: web=1 mdns=1 portal=0 portalAuto=0 portalTrying=0 creds=secrets.h heap=... loopMaxGap=...` |
| `weather` | Returns immediately with `Weather fetch started (async)...`; the result lines follow a moment later |

**Closed-console stress check (optimisation regression test):**

1. Open a quick serial capture for a few seconds, then close it (so the USB
   host stops reading).
2. Trigger several log-producing actions through the dashboard/API (e.g. hold
   expressions, press **Weather refresh**).
3. `heap` / `/api/status` should still answer quickly and `loopMaxGap` must
   stay small (a +1 ms change was measured over 40 log-producing requests).
   Before the `serial_out` writer task this froze the board for seconds per
   log line.

---

## 17. Phase 2 feature checklist

- [ ] Boot log shows `WiFi creds:`, `Web: server started on port 80`, `WiFi connected`, `mDNS: http://pocket-sensei.local/`
- [ ] Dashboard opens at `http://pocket-sensei.local/` and at `http://<ip>/`
- [ ] Page is self-contained (loads with no internet/CDN), OLED preview animates and dims when sleeping
- [ ] Status tiles update live (mood, bond, touches, pose, screen, WiFi, weather, heap, loop gap)
- [ ] All 37 expression buttons + Next + Auto work from the dashboard
- [ ] Mood/bond sliders save and persist; Reset progress restores 70/5/0
- [ ] Night on/off, Sleep, Wake, Weather refresh (busy state + reaction), Event override/auto work
- [ ] All 15 touch-simulator buttons work; rapid/soothing/sleep/cancel behave like serial `sim`
- [ ] WiFi card: portal toggle, Scan networks (async, sorted list), SSID/password Connect form, status message
- [ ] `GET /api/status` has `ok`, `fw 0.2.0`, `oled`, `touch`, `weather`, `net`, `wifi`, `portal`, `diag`; `Cache-Control: no-store`
- [ ] `/api/expressions` = 37; `/api/expression`, `/api/next`, `/api/auto` work; invalid input -> 400 JSON
- [ ] `/api/mood`, `/api/bond` accept JSON and query/form; invalid -> 400
- [ ] `/api/sim`: accepted gestures, 400 unknown, 409 when busy
- [ ] `/api/weather/refresh`: 202 instant, 409 while busy, 400 bad reaction, async fetch + logs, loop gap unchanged
- [ ] `/api/wifi/scan`: POST 202, second 409, GET sorted/deduped/filtered results with `ssid`/`rssi`/`secure`
- [ ] Unknown `/api/*` -> 404 JSON; `/favicon.ico` -> 204; unknown path via STA -> 302 `/`; via setup AP -> 302 `http://192.168.4.1/`
- [ ] `portal on`/`portal off` (CLI, dashboard, API) open/close the AP; STA/dashboard stay up; already open/off messages
- [ ] AP `Pocket-Sensei-Setup` visible on a phone (open, 2.4 GHz); captive redirect from the AP client
- [ ] Portal wrong password: 15 s timeout message, portal stays open, saved creds unchanged, board returns to saved WiFi
- [ ] Portal correct password: 202, credentials saved to NVS, portal auto-closes, new WiFi + mDNS + dashboard work, boot shows `WiFi creds: NVS`
- [ ] Portal validation errors (empty SSID, short/long password, connect without portal)
- [ ] Manual portal close suppresses auto-reopen until reboot
- [ ] 60 s offline -> automatic fallback portal opens; closes itself when saved WiFi returns
- [ ] `wifi reset` clears NVS creds, reboots into `secrets.h` (`credsFromNvs: false`)
- [ ] `web`, `portal`, `wifi reset`, `heap`, updated `info` and async `weather` CLI outputs match
- [ ] Phase 1 features still work (section 12): 37 expressions, gestures, sleep combo, night/events/weather reactions, persistence, OLED/info screen
- [ ] Closed serial console no longer stalls the loop (`loopMaxGap` stays small under log-producing API calls)

---

## 18. EspHub build & Wi-Fi OTA

The EspHub build runs Pocket Sensei as an app under the EspHub Bootloader; the
phone/USB serial console is not available in this mode — use the dashboard
(`http://pocket-sensei.local/`), the OLED, touch gestures and EspHub `logs_read`.

### 18.1 Build (desktop)

```powershell
Set-ExecutionPolicy -Scope Process -ExecutionPolicy Bypass -Force
$env:IDF_PATH = "C:\Espressif\frameworks\esp-idf-v5.5.7"
$env:IDF_TOOLS_PATH = "C:\Espressif"
. "$env:IDF_PATH\export.ps1"
cd firmware-esphub
idf.py set-target esp32c3
idf.py build
```

- [ ] Build ends with `Project build complete`; `build/pocket-sensei-esphub.bin` exists
- [ ] Binary is ≤ 2,097,152 bytes (2 MB app slot); warnings about `launcher_a`/`launcher_b` are expected
- [ ] `build/pocket-sensei-esphub.bin` app descriptor version equals `firmware-esphub/version.txt`
- [ ] `firmware/` Arduino build still compiles: `pio run -e esp32c3` (from `firmware/`)

### 18.2 OTA upload (EspHub)

1. `devices_get` → note `process_id`, `online`, `info.role`.
2. If `role=app`: `bootloader_enter`, then wait for `online=true`, `role=bootloader`, new `process_id`.
3. `ota_prepare_upload(kind="app", size=<bin size>)` → PUT the bin with `Content-Type: application/octet-stream`; expect HTTP `201` and `"uploaded": true`.
4. `ota_install(kind="app", url=<artifact url>, image_size_bytes=<bin size>)` → returns `command_id`.
5. Poll `ota_get(command_id)` → `ack` → `succeeded` (`fw_info.version` = `version.txt`).
6. `devices_get` → `online=true`, `info.role=app`, `software.application.version` = `version.txt`, new `process_id`.

- [ ] Bootloader entered and reported a new `process_id` before upload
- [ ] Upload returned `201` with matching size
- [ ] OTA command reached `succeeded`; device came back online as `role=app` with the new version

### 18.3 Remote logs (EspHub)

Remote console capture starts **off** on every boot, so lines written during
boot (agent start, boot banner, `WiFi creds:` line, `Web: server started`,
`WiFi connected`, `mDNS: ...`) are not retrievable with `logs_read` after the
fact. Check the credential source and network state through `/api/status`
(`wifi.credsFromNvs`, `wifi.ssid`, `wifi.mdns`, `wifi.web`), and the boot
banner through a USB serial console (Arduino build) if needed.

- [ ] `logs_set(enabled=true)` succeeds (capture starts off on every boot); `logs_read` is empty before enabling
- [ ] After enabling, `logs_read` shows `pocket-sensei` lines from later activity: e.g. `Auto idle mode`, tap / double / triple / hold reactions, `Sleeping (inactivity 2min)`, `Expression: love (6/37) [web]`, `Weather fetch started (async)...`
- [ ] No Wi-Fi password or EspHub token appears in any log line

### 18.4 On-device behaviour (OLED, touch, dashboard, API)

- [ ] OLED plays the boot splash then shows the animated face; info screen (`single tap`), double tap, triple tap, hold soothing, rapid/calm escalation and the sleep combo work as in section 3
- [ ] Dashboard loads at `http://pocket-sensei.local/` (or `http://<ip>/`): OLED preview, expression buttons, mood/bond, night/sleep/event/weather, touch simulator, WiFi card
- [ ] `GET /api/status` → `fw` equals `version.txt` (`0.3.0`), `wifi.credsFromNvs: true`, `wifi.ssid` = configured network, weather + time valid
- [ ] Weather refresh and WiFi scan from the dashboard still work (background worker)
- [ ] Mood/bond/touches persist across an EspHub reboot (`devices_reboot` or power cycle): same values after boot
- [ ] Setup portal (`portal on` / dashboard) still opens `Pocket-Sensei-Setup`; joining a network saves it to Pocket Sensei NVS **and** the EspHub shared store
- [ ] `wifi reset` clears both credential stores and reboots; with no credentials the portal opens after 60 s offline (re-join to recover)
- [ ] `bootloader_enter` from app mode works (`role=bootloader`, new `process_id`), and `bootloader_exit` returns to the app (`role=app`, `version` = `version.txt`, state values intact, `wifi.credsFromNvs: true`)

### 18.5 Rollback / second OTA

- [ ] A second OTA (e.g. after bumping `version.txt`) installs and boots with the new version
- [ ] `ota_rollback(target_command_id=<previous OTA>)` returns the device to the earlier app (use `erase_data` only with permission)
