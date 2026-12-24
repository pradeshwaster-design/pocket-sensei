# Pocket Sensei — Phase 1 Testing Guide

How to test every feature added in **Phase 1** (FaceEngine + 37 expressions, idle
life, live-escalating touch gestures, hold-duration soothing, mood/bond
persistence, night mode, events, weather reactions, 400 kHz I2C, anti-burn-in
drift).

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
Touch: interrupt ready on GPIO4 (falling/rising edges, 8 ms debounce)
NTP synced: ...
WiFi connected: IP=10.180.194.6  RSSI=-58 dBm
Weather updated: 25.0 C, code 0 (Clear)
Reaction: happy (6000 ms)
Weather reaction: happy + Clear icon, 25 C
Event: Christmas
```

The exact order can vary slightly (NTP/weather take a few seconds). The boot
splash itself prints nothing extra to serial — the `Touch: interrupt ready`
line is printed just before it starts, and `WiFi connected` / `NTP synced` /
`Weather updated` arrive whenever the background connection completes.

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
| `list` | List all 37 expressions with numbers |
| `show <n\|name>` | Hold an expression (number or name, e.g. `show 6`, `show love`, `show heart`). A bare number like `6` also works; new faces are `33`–`36` (`enraged`, `livid`, `bliss`, `euphoric`) |
| `next` | Next expression (wraps around) |
| `face` / `auto` | Resume autonomous idle mode |
| `info` | Runtime state: screen, sleeping, pose, blink, gaze, mood, bond, event, weather, WiFi, touch summary, and a `live=… xN lvl=N sleepCand=… sleepArmed=… sootheLvl=…` line |
| `stats` | `mood`, `bond`, `touches`, `lastSeen` |
| `touch` | Touch diagnostics: pin level, pending taps, queue, IRQ count, dropped edges, last gesture, last tap length, plus the live-streak/sleep/soothe line |
| `sim <gesture>` | Test gesture logic over serial without the pad (uses the same interrupt-event queue). See the list in section 3.5: `tap`, `double`, `triple`, `pats`, `pet`, `bliss`, `euphoric`, `rapid`, `furious`, `enraged`, `livid`, `long`, `soothe`, `cancel`, `sleep` |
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
(sick), `mad` (angry), `rage`/`fuming` (enraged), `seething`/`berserk` (livid),
`blissful`/`content` (bliss), `euphoria`/`ecstatic`/`overjoyed` (euphoric),
`naughty` (mischief), `sleeping` (asleep). Names are case-insensitive and
ignore spaces/underscores.

---

## 10. Log reference (useful lines to look for)

```
State loaded: mood=70 bond=5 touches=0 lastSeen=...
Touch: interrupt ready on GPIO4 (falling/rising edges, 8 ms debounce)
WiFi connected: IP=...  RSSI=... dBm
NTP synced: DD-MM-YYYY HH:MM
Offline decay: X h away, mood A -> B
Event: Christmas
Weather updated: 25.0 C, code 0 (Clear)
Reaction: happy (6000 ms)
Weather reaction: happy + Clear icon, 25 C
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
