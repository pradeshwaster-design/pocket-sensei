# Pocket Sensei - Web Dashboard, REST API & WiFi Setup

Phase 2 Milestone 1 adds a built-in web dashboard, a small REST API, mDNS, a
captive-portal WiFi setup flow and a background network worker to Pocket
Sensei. Everything runs on the ESP32-C3 itself - no app, cloud account or
internet-exposed service is involved, and the dashboard needs no external
scripts, fonts or CDNs.

For the step-by-step test script see [TESTING.md](TESTING.md) (sections 13-17).

---

## 1. Quick start

1. Make sure the board is connected to the same WiFi network as your phone/PC
   (it joins the network from `firmware/include/secrets.h`, or the credentials
   saved through the setup portal).
2. Find the address:
   - Type `web` in the serial console, or check the boot log line
     `WiFi connected: IP=10.180.194.6  RSSI=-48 dBm`.
   - On most phones/laptops you can simply open **http://pocket-sensei.local/**
     (mDNS hostname `pocket-sensei`). Some Windows setups, Android versions and
     guest/enterprise WiFi networks block mDNS - use the IP address then.
3. Open the dashboard in a browser.

Boot log lines to confirm the web stack is up:

```
Web: server started on port 80
WiFi connected: IP=10.180.194.6  RSSI=-48 dBm
mDNS: http://pocket-sensei.local/
```

`web` on the serial console prints the dashboard URL, credentials source and
portal state:

```
web: server=1 mdns=1 creds=secrets.h ssid="BOTPH"
web: dashboard http://10.180.194.6/  (http://pocket-sensei.local/)
web: setup portal off (Setup portal is off)
```

---

## 2. Dashboard

The page is a single self-contained HTML document stored in
`firmware/src/web_ui.h` (read from flash with `PROGMEM`, served from `/` with
`Cache-Control: no-cache`). It is ASCII-only, uses `textContent` for every
dynamic value and avoids the short two-letter nickname for Pocket Sensei.

| Card | What it does |
|---|---|
| OLED preview | Canvas mirror of the 128x64 OLED (128x64 dots scaled up; yellow header / blue body split for the SSD1306). Repaint data comes from `/api/status` every 2 s and the canvas animates at ~120 ms. While the OLED is asleep the preview is dimmed |
| Status tiles | Pose / target, screen (face / info / night), idle seconds, mood, bond, touches, WiFi state + IP + RSSI, weather text + temperature, heap, loop gap |
| Expressions | Buttons for all 37 expressions (index 0-36), plus **Next** (`/api/next`) and **Auto** (`/api/auto`) |
| Feel | Mood and bond sliders (`/api/mood`, `/api/bond`), reset progress (`/api/reset`) |
| Screen & events | Night on/off, sleep, wake, event override (Christmas / New Year / Friday / Monday / Off / Auto), weather refresh with reaction on/off |
| Touch simulator | All 15 simulator gestures (`tap`, `double`, `triple`, `pats`, `pet`, `bliss`, `euphoric`, `rapid`, `furious`, `enraged`, `livid`, `long`, `soothe`, `cancel`, `sleep`) through `/api/sim` |
| Weather now | Manual `/api/weather/refresh` with a "fetching..." state while `net.busy` / `weather.busy` is true |
| WiFi & setup portal | Portal on/off, "Scan networks" (async, with spinner), list of found SSIDs + signal + lock, SSID/password form that posts to `/api/wifi/connect`, and a live portal status message + countdown while joining |

Polling: `GET /api/status` every 2 s. Errors are shown inline in the WiFi/portal
card; the page never sends the WiFi password anywhere except `POST
/api/wifi/connect` on the device itself.

---

## 3. API conventions

- Base URL: `http://pocket-sensei.local` or `http://<device-ip>`.
- Request bodies: small JSON objects (`Content-Type: application/json`).
  Every handler also accepts plain form/query arguments for easy `curl`
  testing, e.g. `curl -X POST "http://pocket-sensei.local/api/mood?value=80"`.
- Responses are JSON with `Cache-Control: no-store` (the HTML page uses
  `Cache-Control: no-cache`).
- Success responses include `"ok": true`; errors are
  `{"ok": false, "error": "<message>"}` with status 400 (bad input), 409
  (busy / conflict), 404 (unknown `/api/*`) or 503 (worker / WiFi not ready).
- Numbers are validated strictly: fractions, empty strings and out-of-range
  values are rejected with 400. Booleans accept `true/false` (JSON) or
  `1/0`, `on/off`, `yes/no` (strings/query args).
- Unknown non-API paths:
  - `/favicon.ico` -> 204.
  - Other unknown paths from a client on the **setup AP** ->
    302 to `http://192.168.4.1/` (captive portal redirect).
  - Other unknown paths from a client on the **home WiFi (STA)** -> 302 to `/`
    so a browser on the LAN is never bounced to the setup AP address.

### Endpoint summary

| Method | Path | Purpose |
|---|---|---|
| GET | `/` | Dashboard HTML |
| GET | `/api/status` | Full device state (polled by the dashboard) |
| GET | `/api/expressions` | List all 37 expressions (`index`, `name`) |
| POST | `/api/expression` | Hold an expression by `name` or `index` |
| POST | `/api/next` | Advance to the next expression |
| POST | `/api/auto` | Resume autonomous idle faces |
| POST | `/api/mood` | Set mood (`value` 0-100) |
| POST | `/api/bond` | Set bond (`value` 0-100) |
| POST | `/api/sim` | Queue a touch-simulator gesture |
| POST | `/api/weather/refresh` | Start an async weather fetch (optional reaction) |
| POST | `/api/night` | Force night screen on/off |
| POST | `/api/sleep` / `/api/wake` | Force OLED sleep / wake |
| POST | `/api/event` | Force or clear a calendar event |
| POST | `/api/reset` | Reset mood=70, bond=5, touches=0 |
| GET | `/api/wifi/scan` | Last scan state + results |
| POST | `/api/wifi/scan` | Start an async WiFi scan |
| POST | `/api/wifi/portal` | Open / close the setup portal |
| POST | `/api/wifi/connect` | Join a network from the open setup portal |

---

## 4. Endpoint details

### GET `/api/status`

Returns the whole runtime state. Trimmed example (values from hardware):

```json
{
  "ok": true, "fw": "0.2.0", "uptimeMs": 107983,
  "mood": 70, "bond": 5, "touches": 0,
  "time": "04:04 AM", "date": "25-12-2026", "timeValid": true, "hour": 4,
  "event": "Christmas", "autoEvent": "Christmas", "eventForced": false,
  "oled": {
    "screen": "night", "sleeping": false, "nightForced": false,
    "nightHour": true, "pose": "sleepy", "poseIndex": 20,
    "target": "sleepy", "targetIndex": 20, "hold": "none", "idleSec": 49
  },
  "touch": {
    "down": false, "tapPending": false, "tapCount": 0,
    "lastGesture": "none", "lastGestureAgeMs": 0, "irq": 0, "dropped": 0,
    "live": "none", "liveTaps": 0, "liveLevel": 0, "sleepArmed": false,
    "sootheLevel": 0
  },
  "weather": {
    "available": true, "tempC": 24.4, "code": 1, "text": "Cloudy",
    "icon": 2, "busy": false, "updatedAgeMs": 37759, "nextInMs": 860446
  },
  "net": { "busy": false, "task": "none", "worker": true, "scanning": false },
  "wifi": {
    "connected": true, "ip": "10.180.194.6", "ssid": "BOTPH", "rssi": -48,
    "mdns": true, "hostname": "pocket-sensei", "web": true,
    "credsFromNvs": false, "configuredSsid": "BOTPH"
  },
  "portal": {
    "active": false, "trying": false, "autoOpened": false, "suppressed": false,
    "ssid": "Pocket-Sensei-Setup", "ip": "192.168.4.1", "clients": 0,
    "message": "Setup portal is off", "trySsid": "", "trySecLeft": 0
  },
  "diag": {
    "freeHeap": 152792, "minFreeHeap": 84156, "heapSize": 281996,
    "maxAllocHeap": 114676, "loopMaxGapMs": 257, "netStackFree": 6696,
    "scanResults": 5
  }
}
```

Field notes:

- `oled.screen` is `face`, `info` or `night`; `oled.hold` is `none`, `temp` or
  `forever`; `pose` is the expression currently drawn (may be mid-transition),
  `target` is the one being animated towards.
- `oled.nightHour` means the clock is inside the 22:00-06:00 auto night window;
  `nightForced` means it was forced via `/api/night` or `night on`.
- `touch.lastGesture` uses gesture names (`single`, `double`, `triple`,
  `pats`, `petting`, `rapid`, `angry`, `furious`, `enraged`, `livid`, `cute`,
  `love`, `bliss`, `euphoric`, `soothe-cute`, ... `sleep`, `sleep-cancel`,
  `none`). `live` is `rapid`, `calm` or `none` during a live streak.
- `weather.updatedAgeMs` is `-1` until the first successful fetch.
- `net.task` is `none`, `weather` or `scan`. Only one background job runs at a
  time; `net.busy` / `net.scanning` describe it.
- `portal.message` is a human-readable status string; `portal.suppressed` is
  true after a manual close (auto-fallback will not reopen the portal until
  reboot); `portal.trySecLeft` counts down the 15 s join timeout.
- `diag.loopMaxGapMs` is the largest gap between two main-loop iterations since
  boot in milliseconds - the quickest way to see whether anything blocked the
  loop. `diag.netStackFree` is the remaining stack of the network worker task.
- Passwords and saved credentials are never included in status responses.

### GET `/api/expressions`

```json
{"ok": true, "count": 37, "expressions": [{"index": 0, "name": "neutral"}, ...]}
```

### POST `/api/expression`

Body `{"name": "love"}` or `{"index": 6}` (aliases like `heart` work; a bare
expression number is accepted as a string too). Wakes the OLED from sleep and
leaves night mode. Response:

```json
{"ok": true, "expression": "love", "index": 6, "target": "love"}
```

Errors: 400 `Missing expression name or index`, 400 `Unknown expression (use
name or index 0-36)`.

### POST `/api/next` / POST `/api/auto`

- `/api/next` -> `{"ok": true, "expression": "kiss", "index": 7}`
- `/api/auto` -> `{"ok": true, "mode": "auto"}`

### POST `/api/mood` / POST `/api/bond`

Body `{"value": 60}` (integer 0-100). Saved to NVS immediately.
Response `{"ok": true, "mood": 60}` / `{"ok": true, "bond": 10}`.
Error: 400 `value must be an integer 0-100`.

### POST `/api/sim`

Body `{"gesture": "double"}`. Gestures: `tap`, `double`, `triple`, `pats`,
`pet`, `bliss`, `euphoric`, `rapid`, `furious`, `enraged`, `livid`, `long`,
`soothe`, `cancel`, `sleep`.

Response `{"ok": true, "gesture": "double", "message": "Touch sim queued: double"}`.
Errors: 400 `Missing gesture` / `Unknown sim gesture (try 'sim tap')`; 409 when
the gesture cannot start right now, e.g. `Touch input is currently down` or
`Touch events are still queued (try again in a second)` (the same rules as the
serial `sim` command - wait for the previous sequence to finish).

### POST `/api/weather/refresh`

Body is optional: `{"reaction": true}` (default) plays the 6 s weather
reaction, `false` fetches silently. The fetch runs in the background worker and
the request returns immediately:

```json
{"ok": true, "started": true, "async": true, "reaction": true}    // 202
```

Errors: 400 `reaction must be true or false`; 409 `Weather fetch already in
progress` or `WiFi scan in progress, try again shortly`; 503 `No WiFi
connection`, `Network worker not ready` or `Could not queue weather fetch`.

Poll `GET /api/status` until `net.busy` is false (and/or `weather.updatedAgeMs`
resets). Serial log of a fetch:

```
Weather fetch started (async)...
Weather updated: 24.5 C, code 1 (Cloudy)
Reaction: zen (6000 ms)
Weather reaction: zen + Cloudy icon, 24 C
Weather fetch OK
```

### POST `/api/night`, `/api/sleep`, `/api/wake`

- `/api/night` body `{"on": true}` -> `{"ok": true, "night": true, "forced": true, "sleeping": false}`.
  Invalid/missing `on` -> 400 `on must be true or false`.
- `/api/sleep` -> `{"ok": true, "sleeping": true}` (same as `sleep`).
- `/api/wake` -> `{"ok": true, "sleeping": false, "wasSleeping": true}`
  (logs `Woke (web)` when it was asleep; safe to call when already awake).

### POST `/api/event`

Body `{"event": "friday"}` with `christmas`, `newyear`, `friday`, `monday`,
`off` or `auto`. Response `{"ok": true, "event": "Fri-yay", "auto": "Christmas", "forced": true}`.
Errors: 400 `Missing event`, 400 `Unknown event (christmas|newyear|friday|monday|off|auto)`.

### POST `/api/reset`

`{"ok": true, "mood": 70, "bond": 5, "touches": 0}` - same as `reset`.

### WiFi scan

- `GET /api/wifi/scan` - never blocks; returns the last result:

```json
{
  "ok": true, "scanning": false, "hasResults": true, "ageSec": 12, "error": "",
  "networks": [
    {"ssid": "BOTPH", "rssi": -56, "secure": true},
    {"ssid": "Airtel_sant_2724", "rssi": -81, "secure": true}
  ]
}
```

`ageSec` is -1 before the first scan; networks are sorted strongest first,
deduplicated by SSID, limited to the 32 strongest, and the setup AP name
`Pocket-Sensei-Setup` is filtered out. `scanning` is true while a scan runs.

- `POST /api/wifi/scan` - starts a scan in the worker:

```json
{"ok": true, "scanning": true}    // 202
```

Errors: 409 `Scan already in progress` or `Weather fetch in progress, try again
shortly`; 503 `Network worker not ready` / `Could not start scan`.

Scan takes about 2.5-3 s. The ESP32-C3 has a single radio, so while it scans the
STA link is briefly off-channel: dashboard/API polls can occasionally take a
few hundred milliseconds longer, but the face loop, touch handling and OLED are
not stalled (`diag.loopMaxGapMs` does not jump). Serial log: `WiFi scan: N network(s)`.

### Setup portal API

`POST /api/wifi/portal` with `{"on": true}` or `{"on": false}`:

```json
{"ok": true, "portal": true, "message": "Setup portal is open"}
```

- `on:true` opens the AP `Pocket-Sensei-Setup` (open network) at
  `192.168.4.1` + captive DNS, while the STA link stays connected.
- `on:false` closes it; if the station was connected it stays connected, and the
  portal is suppressed from auto-reopening for the rest of this boot.
- Error: 400 `on must be true or false`.

`POST /api/wifi/connect` with `{"ssid": "...", "password": "..."}` (only while
the portal is open):

- 409 `Open the setup portal first` / `Already trying to join a network`
- 400 `Missing ssid` / `SSID must be 1-32 characters` / `Password must be empty
  (open network) or at least 8 characters` / `Password must be at most 64
  characters`
- 202 `{"ok": true, "trying": true, "ssid": "...", "timeoutSec": 15}`

Joining drops the old STA association while it tries the new credentials (the
AP stays up), so a client that calls this **over the STA/home WiFi link will
lose its TCP connection** before the 202 arrives - that is expected. Clients
connected to `Pocket-Sensei-Setup` receive the 202 over `192.168.4.1`.

While joining: `portal.trying` is true, `portal.trySsid` is the target,
`portal.trySecLeft` counts down from 15. Outcomes:

- **Success**: credentials are saved to NVS (`wifi_ssid`, `wifi_pass`), the
  setup AP closes, `wifi.credsFromNvs` becomes true and `portal.message` is
  `Connected to "<ssid>". Portal closed.` Serial: `Portal: joined "<ssid>";
  credentials saved to NVS (portal closed)` then the normal `WiFi connected`,
  `mDNS:`, NTP and weather lines.
- **Timeout (15 s)**: saved credentials are unchanged, the device goes back to
  the previously saved network while the portal stays open, and
  `portal.message` is `Could not join "<ssid>" (timeout). Check the password
  and try again.` Serial: `Portal: could not join "<ssid>" (timeout); saved
  credentials unchanged`.

---

## 5. WiFi setup portal & credential handling

### When it opens

| Trigger | Behaviour |
|---|---|
| Dashboard "Open setup portal" / `POST /api/wifi/portal {"on":true}` | Opens manually (`portal.autoOpened=false`) |
| Serial `portal on` | Opens manually; logs `Portal: setup AP "Pocket-Sensei-Setup" open at http://192.168.4.1/ (CLI)` |
| No WiFi link for 60 s after boot or after a disconnect | Opens automatically as a fallback (`portal.autoOpened=true`); closes itself as soon as the saved network connects (`WiFi connected. Portal closed.` / `Portal: closed automatically (WiFi connected)`) |
| Manual close (`{"on":false}`, `portal off`, dashboard) | Closes the AP, keeps STA up; `portal.suppressed=true` so the fallback does not reopen it until reboot |

### Using it from a phone/laptop

1. Join the WiFi network **`Pocket-Sensei-Setup`** (open, no password).
2. Open any `http://...` address or `http://192.168.4.1/` - DNS answers every
   name with the device and unknown paths redirect to `http://192.168.4.1/`.
3. The dashboard opens with the WiFi card. Tap **Scan networks**, pick your
   2.4 GHz network (ESP32-C3 is 2.4 GHz only), enter the password (leave empty
   for an open network) and press **Connect**. The card shows
   `Connecting to "<ssid>"...` with a countdown; on success the AP closes and
   the device joins your network; on failure the message tells you it timed out
   and the portal stays open for another try.
4. Reconnect your phone/laptop to your normal WiFi and open
   `http://pocket-sensei.local/` (or the IP shown in the serial log / `web`).

Serial lines for the portal:

```
Portal: setup AP "Pocket-Sensei-Setup" open at http://192.168.4.1/ (web request)
Portal: trying to join "BOTPH"...
Portal: joined "BOTPH"; credentials saved to NVS (portal closed)
Portal: could not join "BOTPH" (timeout); saved credentials unchanged
Portal: setup AP closed (still connected to saved WiFi)
Portal: already open
Portal: already off
Portal: closed automatically (WiFi connected)
```

Normally opening/closing the AP takes ~25 ms / ~3 ms (plus a 20 ms settle
delay on open). If the WiFi driver ever takes 250 ms or more, the firmware logs
`Portal: open took N ms (WiFi driver)` or `Portal: close took N ms (WiFi driver)`
so a slow driver call can be spotted in the serial log.

### Credential storage & security notes

- Priority: NVS keys `wifi_ssid` / `wifi_pass` (saved only after a successful
  portal join) override the compile-time `WIFI_SSID` / `WIFI_PASS` from
  `firmware/include/secrets.h` (git-ignored). Boot log shows which source is
  active: `WiFi creds: secrets.h (SSID "BOTPH")` or `WiFi creds: NVS (SSID "...")`.
- `wifi reset` on the serial console clears both NVS keys, logs `WiFi
  credentials cleared from NVS; rebooting...` and restarts, falling back to
  `secrets.h`. There is no web/API endpoint to erase credentials - it needs
  physical serial access.
- Passwords are never echoed in API responses, status JSON, serial logs or the
  dashboard. The join helper buffer is wiped after each attempt.
- The setup AP is intentionally open so a phone can join it for first-time
  setup; it is only up while the portal is open and uses a local link only.
  The dashboard/API are plain HTTP on your local network - do not port-forward
  the device to the internet.
- The dashboard HTML is a static page stored in flash; dynamic values are
  inserted with `textContent`, never as HTML.

---

## 6. Background network worker

`firmware/src/net_worker.h` / `net_worker.cpp` run all blocking network work in
a dedicated FreeRTOS task (`netWorkerBegin`, `netWorkerSend`, `netWorkerPoll`,
`netWorkerStackFree`):

- Weather: HTTPS GET to Open-Meteo with ArduinoJson parsing, returns
  temperature + WMO code + error text. TLS is configured without certificate
  validation to keep the firmware image and RAM small (the payload is only a
  temperature and a weather code).
- WiFi scan: `WiFi.scanNetworks(..., 120 ms)` and copies up to 32 raw entries
  back to the loop; the loop dedupes/sorts and reads the SSIDs from the WiFi
  driver in loop context.

Request/result handoff uses single-slot queues; the worker never touches app
state. The loop calls `serviceNet()`, which dispatches finished results
(weather reaction, scan list) and clears `net.busy`.

State in `/api/status`: `net.busy`, `net.task`, `net.worker`, `net.scanning`,
`weather.busy`, `diag.netStackFree` (worker stack high-water free bytes,
typically ~6.7 KB free of 10 KB at runtime).

---

## 7. Keeping the loop responsive

The main loop order is:

```
handleSerial()        // CLI input (non-blocking reads)
handleTouch()         // interrupt-fed ring -> gestures, live escalation, soothing
servicePortal()       // finishes/times out a portal join
serviceNet()          // picks up finished worker results
maintainWiFi()        // connection state, 30 s retry, 60 s portal fallback
webServer.handleClient()
dnsServer.processNextRequest()   // only while the portal is open
... clock cache, animation, OLED refresh, sleep checks ...
```

Design choices that keep the face, touch handling and web server responsive:

- **No blocking network call in the loop**: weather (HTTPS) and WiFi scans run
  in the network worker task; the web handlers only queue requests.
- **Async CLI weather**: `weather` prints `Weather fetch started (async)...` and
  returns immediately; results arrive as logs a moment later.
- **Non-blocking serial output** (`serial_out.h` / `serial_out.cpp`): all
  `Log.printf` / `Log.println` calls format into a 4096-byte ring buffer that a
  small writer task feeds to the USB CDC port. Reason: on the ESP32-C3 the
  Arduino USB-CDC driver can block up to ~2 s per write once the host stops
  draining the port (for example after the serial monitor is closed), which
  used to freeze the whole device whenever it logged something. Now such a
  write only parks the writer task; if the host is gone the ring fills and new
  log lines are dropped instead of stalling the loop. While a console is open
  and reading, logs and CLI replies arrive as before.
- **Single-slot network jobs**: a second weather/scan request while one is
  running gets 409 instead of queueing work that could block the radio.
- **Observability**: `diag.loopMaxGapMs` (status/dashboard/`info`/`heap`) is
  the largest time between loop iterations since boot. On a healthy device it
  stays in the low hundreds of milliseconds (a fresh boot is ~80-260 ms; steady
  state ~310 ms after the splash and portal/page activity). Serving the 50 KB
  dashboard, an async weather refresh and an async scan do not increase it.

Measured on hardware during Phase 2 verification:

| Action | Observation |
|---|---|
| Dashboard `GET /` (50,629 bytes) | 157-340 ms response, loop gap unchanged |
| Async weather refresh with reaction | ~1.6-2.9 s background fetch; status polls stay responsive; loop gap unchanged (~257 ms steady state) |
| Async WiFi scan | ~2.7-3.0 s; loop gap unchanged; status polls may briefly slow (single radio off-channel) |
| Portal open / close | handler ~25 ms / ~3 ms in repeated cycles; loop gap stayed 313 ms |
| Serial console closed, then 40 log-producing requests | loop gap +1 ms (before the serial writer task: multi-second freezes, one 18 s stall reproduced) |

---

## 8. Quick API test examples

PowerShell (replace the IP if yours differs):

```powershell
$base = "http://10.180.194.6"
(Invoke-WebRequest "$base/api/status" -UseBasicParsing).Content | ConvertFrom-Json

# hold an expression
Invoke-WebRequest "$base/api/expression" -Method Post -ContentType "application/json" -Body '{"name":"love"}' -UseBasicParsing

# mood / night / weather
Invoke-WebRequest "$base/api/mood" -Method Post -ContentType "application/json" -Body '{"value":80}' -UseBasicParsing
Invoke-WebRequest "$base/api/night" -Method Post -ContentType "application/json" -Body '{"on":true}' -UseBasicParsing
Invoke-WebRequest "$base/api/weather/refresh" -Method Post -ContentType "application/json" -Body '{"reaction":true}' -UseBasicParsing

# back to idle
Invoke-WebRequest "$base/api/auto" -Method Post -ContentType "application/json" -Body '{}' -UseBasicParsing
```

curl:

```bash
curl http://pocket-sensei.local/api/status
curl -X POST http://pocket-sensei.local/api/expression -H "Content-Type: application/json" -d '{"index":6}'
curl -X POST "http://pocket-sensei.local/api/mood?value=60"
curl -X POST http://pocket-sensei.local/api/wifi/scan
curl http://pocket-sensei.local/api/wifi/scan
```

See [TESTING.md](TESTING.md) sections 13-17 for the full manual test checklist.
