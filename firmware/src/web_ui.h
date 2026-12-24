// =====================================================
// Pocket Sensei - web dashboard (self-contained page)
// =====================================================
// Served from flash with send_P(); no external fonts, scripts or CDNs, so it
// works on a phone hotspot or the offline setup portal. All dynamic values are
// written with textContent to keep the page safe against odd SSID names.
#pragma once
#include <Arduino.h>

static const char WEB_UI_HTML[] PROGMEM = R"HTML(<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<meta name="theme-color" content="#0a0f18">
<title>Pocket Sensei Dashboard</title>
<style>
:root {
  --bg: #080c14;
  --panel: #101725;
  --panel2: #0c1320;
  --line: #1f2c40;
  --ink: #e6f1fb;
  --muted: #8aa2b8;
  --accent: #5eead4;
  --accent2: #38bdf8;
  --warm: #fbbf24;
  --danger: #fb7185;
  --ok: #34d399;
  --radius: 16px;
  --mono: ui-monospace, SFMono-Regular, Consolas, "Liberation Mono", monospace;
  --sans: system-ui, -apple-system, "Segoe UI", Roboto, Helvetica, Arial, sans-serif;
}
* { box-sizing: border-box; }
html, body { margin: 0; padding: 0; }
body {
  background: radial-gradient(1100px 520px at 12% -8%, #123044 0%, transparent 60%),
              radial-gradient(900px 480px at 96% 0%, #2a1d3d 0%, transparent 55%),
              var(--bg);
  color: var(--ink);
  font-family: var(--sans);
  font-size: 14px;
  line-height: 1.45;
  min-height: 100vh;
}
.wrap { max-width: 1180px; margin: 0 auto; padding: 18px 16px 36px; }
.top { display: flex; flex-wrap: wrap; gap: 12px; align-items: center; justify-content: space-between; margin-bottom: 14px; }
.brand { display: flex; align-items: center; gap: 12px; }
.logo {
  width: 46px; height: 46px; border-radius: 14px; background: #050a12;
  border: 1px solid #26405a; position: relative; flex: 0 0 auto;
  box-shadow: 0 0 22px rgba(94, 234, 212, 0.18) inset;
}
.logo .eye { position: absolute; top: 13px; width: 7px; height: 11px; border-radius: 4px; background: var(--accent); box-shadow: 0 0 8px var(--accent); }
.logo .eye:first-child { left: 12px; }
.logo .eye:nth-child(2) { right: 12px; }
.logo .mouth { position: absolute; left: 50%; top: 28px; width: 16px; height: 8px; margin-left: -8px; border-bottom: 2px solid var(--accent); border-radius: 0 0 10px 10px; }
h1 { margin: 0; font-size: 22px; letter-spacing: 0.4px; font-weight: 700; }
.sub { margin: 2px 0 0; color: var(--muted); font-size: 12.5px; }
.badge { display: inline-block; padding: 1px 8px; border-radius: 999px; border: 1px solid var(--line); background: #0b1220; color: var(--muted); font-family: var(--mono); font-size: 11px; margin-left: 4px; }
.pills { display: flex; flex-wrap: wrap; gap: 8px; align-items: center; }
.pill { display: inline-flex; align-items: center; gap: 6px; padding: 6px 12px; border-radius: 999px; border: 1px solid var(--line); background: #0b1220; font-size: 12.5px; color: var(--muted); white-space: nowrap; }
.pill::before { content: ""; width: 8px; height: 8px; border-radius: 50%; background: #64748b; }
.pill.ok { color: #c9fbe9; border-color: #1e5548; background: #0b201b; }
.pill.ok::before { background: var(--ok); box-shadow: 0 0 8px var(--ok); }
.pill.off { color: #cbd5e1; }
.pill.err { color: #ffd5dc; border-color: #6b2434; background: #260f16; }
.pill.err::before { background: var(--danger); box-shadow: 0 0 8px var(--danger); }
.pill.link { text-decoration: none; }
.pill.link:hover { border-color: #33506f; color: var(--ink); }
.banner { display: none; margin: 0 0 14px; padding: 12px 14px; border-radius: 12px; border: 1px solid #6b4a16; background: linear-gradient(90deg, rgba(251, 191, 36, 0.14), rgba(251, 191, 36, 0.04)); color: #ffe6b0; font-size: 13px; }
.banner.show { display: block; }
.banner b { color: #fff3d6; }
.grid { display: grid; grid-template-columns: repeat(12, minmax(0, 1fr)); gap: 14px; }
.card { background: linear-gradient(180deg, rgba(19, 28, 44, 0.96), rgba(13, 20, 33, 0.96)); border: 1px solid var(--line); border-radius: var(--radius); padding: 14px; box-shadow: 0 10px 30px rgba(0, 0, 0, 0.25); min-width: 0; }
.col-5 { grid-column: span 5; }
.col-7 { grid-column: span 7; }
.col-6 { grid-column: span 6; }
.col-12 { grid-column: span 12; }
.card h2 { margin: 0 0 4px; font-size: 13px; letter-spacing: 0.9px; text-transform: uppercase; color: var(--accent); font-weight: 700; }
.card .hint { margin: 0 0 10px; color: var(--muted); font-size: 12px; }
.row { display: flex; flex-wrap: wrap; gap: 8px; align-items: center; }
.row.between { justify-content: space-between; }
.spacer { flex: 1 1 auto; }
button, select, input[type="text"], input[type="password"] { font: inherit; color: var(--ink); }
button {
  cursor: pointer; border: 1px solid #29405c; background: #152135; border-radius: 10px;
  padding: 8px 12px; font-size: 13px; transition: background 0.12s, border-color 0.12s, transform 0.06s;
}
button:hover { background: #1b2b45; border-color: #3b5a80; }
button:active { transform: translateY(1px); }
button:disabled { opacity: 0.45; cursor: not-allowed; }
button.primary { background: linear-gradient(180deg, #1c7f72, #14655c); border-color: #2aa596; color: #f0fffc; font-weight: 600; }
button.primary:hover { background: linear-gradient(180deg, #229486, #177468); }
button.warm { background: #3a2a10; border-color: #75561c; color: #ffe3a8; }
button.warm:hover { background: #4a3616; }
button.danger { background: #361420; border-color: #6d2639; color: #ffd5dd; }
button.danger:hover { background: #45192a; }
button.small { padding: 6px 10px; font-size: 12px; }
.preview-frame { position: relative; border-radius: 14px; background: #04070d; border: 1px solid #1c3550; padding: 8px; box-shadow: 0 0 30px rgba(56, 189, 248, 0.10) inset; }
canvas#oled { display: block; width: 100%; height: auto; aspect-ratio: 2 / 1; border-radius: 8px; background: #04070d; }
.preview-frame::after { content: ""; position: absolute; inset: 8px; border-radius: 8px; pointer-events: none; background: repeating-linear-gradient(0deg, rgba(255, 255, 255, 0.025) 0 1px, transparent 1px 3px); }
.chips { display: flex; flex-wrap: wrap; gap: 6px; margin-top: 10px; }
.chip { padding: 3px 9px; border-radius: 999px; background: #0c1625; border: 1px solid #1e334d; font-family: var(--mono); font-size: 11.5px; color: #a9c4da; }
.chip b { color: var(--ink); font-weight: 600; }
.tiles { display: grid; grid-template-columns: repeat(3, minmax(0, 1fr)); gap: 8px; }
.tile { background: var(--panel2); border: 1px solid #1b2b40; border-radius: 12px; padding: 9px 10px; min-width: 0; }
.tile .k { font-size: 10.5px; letter-spacing: 0.7px; text-transform: uppercase; color: var(--muted); }
.tile .v { margin-top: 2px; font-family: var(--mono); font-size: 14px; color: var(--ink); overflow-wrap: anywhere; }
.tile .v.small { font-size: 12px; }
.tile.wide { grid-column: span 3; }
.meter { height: 7px; border-radius: 999px; background: #16233a; overflow: hidden; margin-top: 5px; }
.meter > i { display: block; height: 100%; width: 0; border-radius: 999px; background: linear-gradient(90deg, var(--accent2), var(--accent)); transition: width 0.25s; }
.meter.bond > i { background: linear-gradient(90deg, #f472b6, #fbbf24); }
.toolbar { display: flex; flex-wrap: wrap; gap: 8px; align-items: center; margin-bottom: 10px; }
.expr-grid { display: grid; grid-template-columns: repeat(auto-fill, minmax(96px, 1fr)); gap: 6px; }
button.expr { display: flex; flex-direction: column; align-items: flex-start; gap: 1px; padding: 7px 9px; border-radius: 10px; background: #0e192a; border: 1px solid #1d314a; text-align: left; }
button.expr .num { font-family: var(--mono); font-size: 10px; color: #6f8aa4; }
button.expr .nm { font-size: 12.5px; color: #d7e7f5; }
button.expr:hover { background: #15263e; border-color: #36577e; }
button.expr.active { background: linear-gradient(180deg, #123f40, #0e2f33); border-color: var(--accent); box-shadow: 0 0 0 1px rgba(94, 234, 212, 0.25), 0 0 14px rgba(94, 234, 212, 0.15); }
button.expr.active .num { color: var(--accent); }
button.expr.active .nm { color: #eafffb; font-weight: 600; }
.field { display: flex; align-items: center; gap: 10px; margin-bottom: 10px; }
.field label { width: 52px; color: var(--muted); font-size: 12px; }
.field input[type="range"] { flex: 1 1 auto; accent-color: var(--accent); min-width: 0; }
.field .val { width: 34px; text-align: right; font-family: var(--mono); font-size: 13px; }
.subhead { margin: 14px 0 6px; font-size: 11px; letter-spacing: 0.8px; text-transform: uppercase; color: var(--muted); }
.subhead:first-of-type { margin-top: 4px; }
select, input[type="text"], input[type="password"] { width: 100%; background: #0b1422; border: 1px solid #23384f; border-radius: 10px; padding: 8px 10px; outline: none; }
select:focus, input[type="text"]:focus, input[type="password"]:focus { border-color: var(--accent); box-shadow: 0 0 0 2px rgba(94, 234, 212, 0.12); }
.sim-group { margin-bottom: 10px; }
.sim-group:last-child { margin-bottom: 0; }
.sim-btns { display: flex; flex-wrap: wrap; gap: 6px; }
.sim-btns button { padding: 7px 10px; font-size: 12.5px; }
.quick-grid { display: grid; grid-template-columns: repeat(2, minmax(0, 1fr)); gap: 8px; }
.quick-grid button { width: 100%; }
.quick-grid .full { grid-column: span 2; }
.wifi-layout { display: grid; grid-template-columns: minmax(0, 1fr) minmax(0, 1.1fr); gap: 16px; }
.kv { display: grid; grid-template-columns: 96px minmax(0, 1fr); gap: 4px 10px; font-size: 12.5px; margin-bottom: 10px; }
.kv dt { color: var(--muted); }
.kv dd { margin: 0; font-family: var(--mono); font-size: 12px; overflow-wrap: anywhere; }
.statusline { padding: 9px 11px; border-radius: 10px; border: 1px solid #1f3048; background: #0b1422; font-size: 12.5px; color: #b9d0e4; margin: 10px 0; }
.statusline.ok { border-color: #1e5548; color: #c9fbe9; }
.statusline.warn { border-color: #6b4a16; color: #ffe6b0; }
.statusline.err { border-color: #6b2434; color: #ffd5dc; }
.netlist { margin-top: 8px; display: flex; flex-direction: column; gap: 5px; max-height: 250px; overflow-y: auto; }
.netlist .empty { color: var(--muted); font-size: 12.5px; padding: 6px 2px; }
button.net { display: flex; align-items: center; gap: 8px; width: 100%; text-align: left; padding: 8px 10px; background: #0c1625; border: 1px solid #1d3048; }
button.net:hover { background: #14233a; }
button.net .ssid { flex: 1 1 auto; overflow: hidden; text-overflow: ellipsis; white-space: nowrap; font-family: var(--mono); font-size: 12.5px; }
button.net .rssi { font-family: var(--mono); font-size: 11px; color: var(--muted); }
button.net .sec { font-size: 10px; letter-spacing: 0.5px; padding: 1px 6px; border-radius: 999px; border: 1px solid #2a405c; color: #9fb9d2; }
button.net .sec.open { border-color: #1e5548; color: #a7f3d0; }
.form-note { color: var(--muted); font-size: 11.5px; margin: 8px 0 0; }
footer { margin-top: 18px; color: #6b849c; font-size: 12px; text-align: center; }
.toast { position: fixed; left: 50%; bottom: 18px; transform: translate(-50%, 16px); max-width: min(92vw, 520px); padding: 10px 16px; border-radius: 12px; background: #0f1c2e; border: 1px solid #2c4665; color: #dbeeff; font-size: 13px; box-shadow: 0 12px 34px rgba(0, 0, 0, 0.45); opacity: 0; pointer-events: none; transition: opacity 0.18s, transform 0.18s; z-index: 50; overflow-wrap: anywhere; }
.toast.show { opacity: 1; transform: translate(-50%, 0); }
.toast.ok { border-color: #1e6b57; color: #c9fbe9; }
.toast.err { border-color: #7a2a3c; color: #ffd5dc; }
.toast.info { border-color: #36577e; color: #d6e9ff; }
@media (max-width: 980px) {
  .col-5, .col-7, .col-6 { grid-column: span 12; }
  .wifi-layout { grid-template-columns: minmax(0, 1fr); }
}
@media (max-width: 560px) {
  .wrap { padding: 12px 10px 28px; }
  .tiles { grid-template-columns: repeat(2, minmax(0, 1fr)); }
  .tile.wide { grid-column: span 2; }
  h1 { font-size: 19px; }
  .card { padding: 12px; }
}
</style>
</head>
<body>
<div class="wrap">
  <header class="top">
    <div class="brand">
      <div class="logo" aria-hidden="true"><span class="eye"></span><span class="eye"></span><span class="mouth"></span></div>
      <div>
        <h1>Pocket Sensei</h1>
        <p class="sub">Desk companion dashboard <span id="fwBadge" class="badge">v-</span></p>
      </div>
    </div>
    <div class="pills">
      <span id="wifiPill" class="pill off">WiFi -</span>
      <span id="connPill" class="pill off">Connecting...</span>
      <a id="mdnsLink" class="pill link" href="http://pocket-sensei.local/" target="_blank" rel="noopener">pocket-sensei.local</a>
    </div>
  </header>

  <div id="portalBanner" class="banner" role="status"></div>

  <main class="grid">
    <section class="card col-7">
      <h2>OLED preview</h2>
      <p class="hint">Approximate live view of the 128x64 screen. Screen, face and overlays follow the device.</p>
      <div class="preview-frame"><canvas id="oled" width="256" height="128" aria-label="OLED preview"></canvas></div>
      <div class="chips">
        <span class="chip">screen <b id="chipScreen">-</b></span>
        <span class="chip">face <b id="chipPose">-</b></span>
        <span class="chip">hold <b id="chipHold">-</b></span>
        <span class="chip">idle <b id="chipIdle">-</b></span>
      </div>
    </section>

    <section class="card col-5">
      <h2>Status</h2>
      <p class="hint">Mood, bond and touch state are saved in NVS on the device.</p>
      <div class="tiles">
        <div class="tile">
          <div class="k">Face</div>
          <div class="v" id="stPose">-</div>
          <div class="sub" style="color:var(--muted);font-size:11px">target <span id="stTarget" style="font-family:var(--mono)">-</span></div>
        </div>
        <div class="tile">
          <div class="k">Mood</div>
          <div class="v" id="stMood">-</div>
          <div class="meter"><i id="barMood"></i></div>
        </div>
        <div class="tile">
          <div class="k">Bond</div>
          <div class="v" id="stBond">-</div>
          <div class="meter bond"><i id="barBond"></i></div>
        </div>
        <div class="tile">
          <div class="k">Clock</div>
          <div class="v" id="stClock">-</div>
        </div>
        <div class="tile">
          <div class="k">Event</div>
          <div class="v" id="stEvent">-</div>
        </div>
        <div class="tile">
          <div class="k">Touches</div>
          <div class="v" id="stTouches">-</div>
        </div>
        <div class="tile">
          <div class="k">Last gesture</div>
          <div class="v small" id="stGesture">-</div>
        </div>
        <div class="tile">
          <div class="k">Weather</div>
          <div class="v small" id="stWeather">-</div>
        </div>
        <div class="tile">
          <div class="k">Updated</div>
          <div class="v small" id="stWeatherAge">-</div>
        </div>
        <div class="tile">
          <div class="k">Uptime</div>
          <div class="v small" id="stUptime">-</div>
        </div>
        <div class="tile">
          <div class="k">Free heap</div>
          <div class="v small" id="stHeap">-</div>
        </div>
        <div class="tile">
          <div class="k">Max loop gap</div>
          <div class="v small" id="stLoop">-</div>
        </div>
        <div class="tile wide">
          <div class="k">Touch engine</div>
          <div class="v small" id="stTouchDbg">-</div>
        </div>
      </div>
    </section>

    <section class="card col-12">
      <div class="row between" style="margin-bottom:6px">
        <div>
          <h2>Expressions (37)</h2>
          <p class="hint" style="margin-bottom:0">Tap a face to hold it on the OLED. Auto returns to autonomous idle faces; Next cycles through the list.</p>
        </div>
        <div class="row">
          <button type="button" id="nextBtn" class="small">Next face</button>
          <button type="button" id="autoBtn" class="small primary">Auto idle</button>
        </div>
      </div>
      <div id="exprGrid" class="expr-grid"><p class="hint">Loading expressions...</p></div>
    </section>

    <section class="card col-6">
      <h2>Mood, bond &amp; quick controls</h2>
      <p class="hint">Sliders write straight to NVS. Quick controls mirror the serial CLI.</p>
      <div class="field">
        <label for="moodRange">Mood</label>
        <input id="moodRange" type="range" min="0" max="100" step="1" value="70">
        <span class="val" id="moodVal">70</span>
        <button type="button" id="moodSet" class="small">Set</button>
      </div>
      <div class="field">
        <label for="bondRange">Bond</label>
        <input id="bondRange" type="range" min="0" max="100" step="1" value="5">
        <span class="val" id="bondVal">5</span>
        <button type="button" id="bondSet" class="small">Set</button>
      </div>
      <div class="subhead">Screen</div>
      <div class="quick-grid">
        <button type="button" id="nightOnBtn" class="warm">Night on</button>
        <button type="button" id="nightOffBtn">Night off</button>
        <button type="button" id="sleepBtn">Sleep OLED</button>
        <button type="button" id="wakeBtn">Wake</button>
      </div>
      <div class="subhead">Weather &amp; event</div>
      <div class="quick-grid">
        <button type="button" id="weatherBtn" class="full">Refresh weather (async + reaction)</button>
      </div>
      <div class="row" style="margin-top:8px">
        <select id="eventSel" style="flex:1 1 150px;width:auto" aria-label="Event overlay">
          <option value="auto">Event: auto</option>
          <option value="off">Event: off</option>
          <option value="christmas">Christmas</option>
          <option value="newyear">New Year</option>
          <option value="friday">Friday</option>
          <option value="monday">Monday</option>
        </select>
        <button type="button" id="eventApply" class="small">Apply event</button>
      </div>
      <div class="subhead">Danger zone</div>
      <button type="button" id="resetBtn" class="danger small">Reset progress (mood 70, bond 5, touches 0)</button>
    </section>

    <section class="card col-6" id="simCard">
      <h2>Touch simulator</h2>
      <p class="hint">Injects synthetic touch edges into the same queue as the TTP223 pad.</p>
      <div class="sim-group">
        <div class="subhead">Taps &amp; holds</div>
        <div class="sim-btns">
          <button type="button" data-sim="tap">tap</button>
          <button type="button" data-sim="double">double</button>
          <button type="button" data-sim="triple">triple</button>
          <button type="button" data-sim="long">long</button>
          <button type="button" data-sim="soothe">soothe</button>
          <button type="button" data-sim="cancel">cancel</button>
          <button type="button" data-sim="sleep">sleep</button>
        </div>
      </div>
      <div class="sim-group">
        <div class="subhead">Calm petting (4 cute, 6 love, 10 bliss, 15 euphoric)</div>
        <div class="sim-btns">
          <button type="button" data-sim="pats">pats</button>
          <button type="button" data-sim="pet">pet</button>
          <button type="button" data-sim="bliss">bliss</button>
          <button type="button" data-sim="euphoric">euphoric</button>
        </div>
      </div>
      <div class="sim-group">
        <div class="subhead">Angry taps (4 angry, 8 furious, 12 enraged, 16 livid)</div>
        <div class="sim-btns">
          <button type="button" data-sim="rapid">rapid</button>
          <button type="button" data-sim="furious">furious</button>
          <button type="button" data-sim="enraged">enraged</button>
          <button type="button" data-sim="livid">livid</button>
        </div>
      </div>
      <p class="form-note">Sim gestures can take several seconds (hold soothing, sleep combo). Watch the OLED preview and Status tiles update while they run.</p>
    </section>

    <section class="card col-12">
      <h2>WiFi &amp; setup portal</h2>
      <p class="hint">The dashboard works on your home WiFi via mDNS or IP. To change WiFi, open the setup portal: join the open AP and use the form on <b>http://192.168.4.1/</b> (or this page while it is open).</p>
      <div class="wifi-layout">
        <div>
          <dl class="kv">
            <dt>WiFi</dt><dd id="wifiSsid">-</dd>
            <dt>IP address</dt><dd id="wifiIp">-</dd>
            <dt>Signal</dt><dd id="wifiRssi">-</dd>
            <dt>mDNS</dt><dd id="wifiMdns">-</dd>
            <dt>Saved creds</dt><dd id="wifiCreds">-</dd>
            <dt>Saved SSID</dt><dd id="wifiSaved">-</dd>
          </dl>
          <div class="row">
            <button type="button" id="portalOnBtn" class="warm">Open setup portal</button>
            <button type="button" id="portalOffBtn">Close portal</button>
          </div>
          <div id="portalStatus" class="statusline">Portal status loading...</div>
          <p class="form-note">After 60 s offline the device opens the setup portal by itself. The AP closes on its own once it joins a network from the portal. If the saved network comes back, the auto-opened portal also closes by itself.</p>
        </div>
        <div>
          <div class="row between" style="margin-bottom:8px">
            <div class="subhead" style="margin:0">Join a network</div>
            <button type="button" id="scanBtn" class="small">Scan networks</button>
          </div>
          <form id="connectForm" autocomplete="off">
            <div class="row" style="margin-bottom:8px">
              <input id="ssidInput" type="text" maxlength="32" placeholder="WiFi name (SSID)" aria-label="WiFi name" style="flex:1 1 160px;width:auto">
            </div>
            <div class="row" style="margin-bottom:8px">
              <input id="passInput" type="password" maxlength="64" placeholder="Password (leave empty for open WiFi)" aria-label="WiFi password" style="flex:1 1 160px;width:auto">
              <button type="submit" id="connectBtn" class="primary">Save &amp; connect</button>
            </div>
          </form>
          <div id="connectHint" class="form-note">Open the setup portal to enable connecting to a new network.</div>
          <div id="netList" class="netlist"><div class="empty">Click Scan networks to list nearby WiFi.</div></div>
          <p class="form-note">Credentials are saved to NVS only after the device joins successfully. To forget them, run <b>wifi reset</b> in the serial CLI.</p>
        </div>
      </div>
    </section>
  </main>

  <footer>Pocket Sensei dashboard - served locally by the ESP32-C3, no cloud dependency.</footer>
</div>
<div id="toast" class="toast" role="status" aria-live="polite"></div>

<script>
(function () {
  'use strict';
  function $(id) { return document.getElementById(id); }

  var statusData = null;
  var exprList = [];
  var moodDirty = false;
  var bondDirty = false;
  var eventDirty = false;
  var scanPolling = false;
  var portalWasTrying = false;

  function showToast(msg, kind) {
    var t = $('toast');
    t.textContent = msg;
    t.className = 'toast show ' + (kind || 'info');
    clearTimeout(showToast.timer);
    showToast.timer = setTimeout(function () { t.className = 'toast ' + (kind || 'info'); }, 3600);
  }

  function api(path, opts) {
    var o = Object.assign({ cache: 'no-store' }, opts || {});
    return fetch(path, o).then(function (res) {
      return res.text().then(function (txt) {
        var data = {};
        if (txt) { try { data = JSON.parse(txt); } catch (e) { data = {}; } }
        if (!res.ok || data.ok === false) {
          var err = new Error(data.error || ('Request failed (HTTP ' + res.status + ')'));
          err.status = res.status;
          throw err;
        }
        return data;
      });
    });
  }
  function post(path, body) {
    return api(path, { method: 'POST', headers: { 'Content-Type': 'application/json' }, body: JSON.stringify(body || {}) });
  }
  function act(fn, okMsg) {
    return fn().then(function (r) {
      var m = (typeof okMsg === 'function') ? okMsg(r) : (okMsg || r.message || 'Done');
      showToast(m, 'ok');
      refreshStatus();
      return r;
    }).catch(function (e) {
      showToast(e.message || 'Request failed', 'err');
      return null;
    });
  }

  // ---------- formatting ----------
  function fmtAge(ms) {
    if (ms === null || ms === undefined || ms < 0) return 'never';
    var s = Math.floor(ms / 1000);
    if (s < 60) return s + ' s ago';
    var m = Math.floor(s / 60);
    if (m < 60) return m + ' min ago';
    return Math.floor(m / 60) + ' h ' + (m % 60) + ' min ago';
  }
  function fmtUptime(ms) {
    var s = Math.floor(ms / 1000);
    var h = Math.floor(s / 3600), m = Math.floor((s % 3600) / 60), sec = s % 60;
    return (h > 0 ? h + 'h ' : '') + m + 'm ' + sec + 's';
  }
  function fmtKb(b) { return (b / 1024).toFixed(1) + ' KB'; }
  function setText(id, txt) { var el = $(id); if (el) el.textContent = txt; }
  function setClass(id, cls) { var el = $(id); if (el) el.className = cls; }

  // ---------- OLED preview ----------
  var OLED_W = 256, OLED_H = 128;
  var octx = $('oled').getContext('2d');
  var POSE_STYLE = {
    neutral:    { eyes: 'open',     mouth: 'flat' },
    smile:      { eyes: 'happy',    mouth: 'smile' },
    happy:      { eyes: 'arc',      mouth: 'smile' },
    excited:    { eyes: 'arc',      mouth: 'bigSmile' },
    laugh:      { eyes: 'arc',      mouth: 'openSmile' },
    wink:       { eyes: 'wink',     mouth: 'smile' },
    love:       { eyes: 'heart',    mouth: 'smile' },
    kiss:       { eyes: 'arc',      mouth: 'kiss' },
    cute:       { eyes: 'sparkle',  mouth: 'smile' },
    shy:        { eyes: 'open',     mouth: 'smallSmile' },
    sad:        { eyes: 'droop',    mouth: 'frown' },
    cry:        { eyes: 'droop',    mouth: 'frown', tears: true },
    angry:      { eyes: 'angry',    mouth: 'frown' },
    furious:    { eyes: 'angry',    mouth: 'grit' },
    surprised:  { eyes: 'round',    mouth: 'o' },
    curious:    { eyes: 'open',     mouth: 'smallO' },
    suspicious: { eyes: 'narrow',   mouth: 'flat' },
    confused:   { eyes: 'uneven',   mouth: 'wavy' },
    thinking:   { eyes: 'lookup',   mouth: 'flat' },
    bored:      { eyes: 'half',     mouth: 'flat' },
    sleepy:     { eyes: 'half',     mouth: 'smallO' },
    asleep:     { eyes: 'closed',   mouth: 'smallO' },
    waking:     { eyes: 'half',     mouth: 'smallO' },
    dizzy:      { eyes: 'spiral',   mouth: 'wavy' },
    ko:         { eyes: 'x',        mouth: 'flat' },
    sick:       { eyes: 'half',     mouth: 'wavy' },
    cold:       { eyes: 'closed',   mouth: 'shiver' },
    hot:        { eyes: 'half',     mouth: 'o' },
    scared:     { eyes: 'round',    mouth: 'o' },
    mischief:   { eyes: 'narrow',   mouth: 'smirk' },
    proud:      { eyes: 'arc',      mouth: 'smile' },
    zen:        { eyes: 'closed',   mouth: 'smile' },
    robot:      { eyes: 'robot',    mouth: 'grid' },
    enraged:    { eyes: 'angry',    mouth: 'grit', glow: true },
    livid:      { eyes: 'angry',    mouth: 'grit', glow: true, steam: true },
    bliss:      { eyes: 'heart',    mouth: 'smile' },
    euphoric:   { eyes: 'heart',    mouth: 'bigSmile', sparkles: true }
  };

  function line(c, x1, y1, x2, y2) { c.beginPath(); c.moveTo(x1, y1); c.lineTo(x2, y2); c.stroke(); }
  function ell(c, x, y, rx, ry, rot) { c.beginPath(); c.ellipse(x, y, rx, ry, rot || 0, 0, Math.PI * 2); }
  function arcStroke(c, x, y, r, a0, a1) { c.beginPath(); c.arc(x, y, r, a0, a1); c.stroke(); }
  function heart(c, x, y, s) {
    c.beginPath();
    c.moveTo(x, y + s * 0.95);
    c.bezierCurveTo(x - s * 1.6, y - s * 0.1, x - s * 0.9, y - s * 1.15, x, y - s * 0.35);
    c.bezierCurveTo(x + s * 0.9, y - s * 1.15, x + s * 1.6, y - s * 0.1, x, y + s * 0.95);
    c.fill();
  }

  function drawEye(c, x, y, style, side) {
    c.save();
    c.strokeStyle = c.fillStyle;
    if (style === 'open' || style === 'lookup') {
      ell(c, x, y + (style === 'lookup' ? -3 : 0), 8, 13); c.fill();
    } else if (style === 'happy') {
      arcStroke(c, x, y + 7, 13, Math.PI * 1.15, Math.PI * 1.85);
    } else if (style === 'arc') {
      arcStroke(c, x, y + 6, 14, Math.PI * 1.12, Math.PI * 1.88);
    } else if (style === 'wink') {
      if (side < 0) { ell(c, x, y, 8, 13); c.fill(); }
      else { arcStroke(c, x, y + 6, 14, Math.PI * 1.12, Math.PI * 1.88); }
    } else if (style === 'heart') {
      var old = c.fillStyle; c.fillStyle = '#ff8fb3'; heart(c, x, y, 12); c.fillStyle = old;
    } else if (style === 'sparkle') {
      ell(c, x, y, 8, 13); c.fill();
      var sx = x + side * 15, sy = y - 13;
      line(c, sx - 5, sy, sx + 5, sy); line(c, sx, sy - 5, sx, sy + 5);
    } else if (style === 'droop') {
      c.save(); c.translate(x, y); c.rotate(side * 0.32); ell(c, 0, 0, 8, 12); c.fill(); c.restore();
      line(c, x - 13, y - 12, x + 13, y - 6 + side * 2);
    } else if (style === 'angry') {
      c.lineWidth = 5;
      if (side < 0) line(c, x - 15, y - 17, x + 12, y - 7);
      else line(c, x + 15, y - 17, x - 12, y - 7);
      ell(c, x + side * -1, y + 4, 7, 8); c.fill();
    } else if (style === 'round') {
      ell(c, x, y, 12, 15); c.fill();
    } else if (style === 'narrow') {
      ell(c, x, y + 2, 11, 6); c.fill();
    } else if (style === 'uneven') {
      ell(c, x, y, 9, 13); c.fill();
      if (side < 0) { ell(c, x + 3, y + 5, 5, 5); c.fill(); }
    } else if (style === 'half') {
      c.save(); c.beginPath(); c.rect(x - 20, y - 2, 40, 26); c.clip(); ell(c, x, y + 2, 10, 12); c.fill(); c.restore();
      line(c, x - 14, y - 2, x + 14, y - 2);
    } else if (style === 'closed') {
      arcStroke(c, x, y - 6, 13, Math.PI * 0.15, Math.PI * 0.85);
    } else if (style === 'spiral') {
      c.lineWidth = 4;
      arcStroke(c, x, y, 12, 0, Math.PI * 1.55);
      arcStroke(c, x, y, 5, Math.PI, Math.PI * 2.5);
    } else if (style === 'x') {
      c.lineWidth = 5;
      line(c, x - 10, y - 10, x + 10, y + 10); line(c, x + 10, y - 10, x - 10, y + 10);
    } else if (style === 'robot') {
      c.lineWidth = 4;
      c.strokeRect(x - 12, y - 13, 24, 26);
      c.fillRect(x - 3, y - 3, 6, 6);
    } else {
      ell(c, x, y, 8, 13); c.fill();
    }
    c.restore();
  }

  function drawMouth(c, x, y, style) {
    c.save();
    c.strokeStyle = c.fillStyle;
    if (style === 'flat') {
      line(c, x - 13, y, x + 13, y);
    } else if (style === 'smile') {
      arcStroke(c, x, y - 9, 21, Math.PI * 0.2, Math.PI * 0.8);
    } else if (style === 'smallSmile') {
      arcStroke(c, x, y - 5, 13, Math.PI * 0.2, Math.PI * 0.8);
    } else if (style === 'bigSmile') {
      c.lineWidth = 6;
      arcStroke(c, x, y - 12, 25, Math.PI * 0.16, Math.PI * 0.84);
    } else if (style === 'openSmile') {
      c.beginPath(); c.arc(x, y - 12, 20, 0, Math.PI); c.closePath(); c.fill();
    } else if (style === 'frown') {
      arcStroke(c, x, y + 20, 20, Math.PI * 1.2, Math.PI * 1.8);
    } else if (style === 'o') {
      ell(c, x, y, 7, 8); c.stroke();
    } else if (style === 'smallO') {
      ell(c, x, y, 4.5, 5); c.stroke();
    } else if (style === 'grit') {
      c.lineWidth = 4;
      c.strokeRect(x - 21, y - 8, 42, 16);
      line(c, x - 21, y, x + 21, y);
      line(c, x - 7, y - 8, x - 7, y + 8);
      line(c, x + 7, y - 8, x + 7, y + 8);
    } else if (style === 'kiss') {
      arcStroke(c, x - 6, y, 6, -Math.PI * 0.5, Math.PI * 0.5);
      arcStroke(c, x + 6, y, 6, Math.PI * 0.5, Math.PI * 1.5);
    } else if (style === 'smirk') {
      c.beginPath(); c.moveTo(x - 16, y + 2); c.quadraticCurveTo(x, y + 12, x + 16, y - 6); c.stroke();
    } else if (style === 'wavy') {
      c.beginPath(); c.moveTo(x - 22, y);
      c.bezierCurveTo(x - 14, y - 8, x - 8, y + 8, x, y);
      c.bezierCurveTo(x + 8, y - 8, x + 14, y + 8, x + 22, y);
      c.stroke();
    } else if (style === 'grid') {
      c.lineWidth = 4;
      c.strokeRect(x - 20, y - 7, 40, 14);
      line(c, x - 7, y - 7, x - 7, y + 7);
      line(c, x + 7, y - 7, x + 7, y + 7);
    } else if (style === 'shiver') {
      c.beginPath();
      c.moveTo(x - 18, y);
      var pts = [-12, 6, -12, 6, -12, 6, -12, 6];
      for (var i = 0; i < pts.length; i++) c.lineTo(x - 18 + (i + 1) * 4.5, y + pts[i]);
      c.stroke();
    } else {
      line(c, x - 13, y, x + 13, y);
    }
    c.restore();
  }

  function drawFacePreview(c, d, poseName) {
    var st = POSE_STYLE[poseName] || POSE_STYLE.neutral;
    var ink = st.glow ? '#ffc27a' : '#dcf5ff';
    c.save();
    c.lineCap = 'round'; c.lineJoin = 'round';
    c.strokeStyle = ink; c.fillStyle = ink; c.lineWidth = 5;
    c.shadowColor = st.glow ? '#ff7a45' : '#38bdf8';
    c.shadowBlur = 14;
    // event / weather hints in the corners
    c.shadowBlur = 0;
    c.font = '10px ui-monospace, Consolas, monospace';
    if (d.weather && d.weather.available) {
      c.fillStyle = '#86a9c2'; c.textAlign = 'right';
      c.fillText(Math.round(d.weather.tempC) + 'C ' + d.weather.text, OLED_W - 9, 14);
    }
    if (d.event && d.event !== 'none') {
      c.fillStyle = '#ffd58a'; c.textAlign = 'left';
      c.fillText(d.event, 9, 14);
    }
    // gentle bob + gaze-like sway so the preview feels alive
    var t = Date.now();
    c.translate(Math.sin(t / 1400) * 3, Math.sin(t / 900) * 2);
    c.shadowBlur = st.glow ? 18 : 9;
    drawEye(c, 92, 54, st.eyes, -1);
    drawEye(c, 164, 54, st.eyes, 1);
    drawMouth(c, 128, 92, st.mouth);
    if (st.tears) {
      c.shadowBlur = 0; c.strokeStyle = '#7dd3fc'; c.lineWidth = 3;
      line(c, 80, 68, 78, 88); line(c, 176, 68, 178, 88);
    }
    if (st.sparkles) {
      c.shadowBlur = 0; c.lineWidth = 3;
      var sx = 26, sy = 36;
      line(c, sx - 6, sy, sx + 6, sy); line(c, sx, sy - 6, sx, sy + 6);
      line(c, 226 - 5, 96, 226 + 5, 96); line(c, 226, 91, 226, 101);
    }
    if (st.steam) {
      c.shadowBlur = 0; c.strokeStyle = '#ff9d6b'; c.lineWidth = 3;
      for (var s = -1; s <= 1; s += 2) {
        c.beginPath();
        c.moveTo(128 + s * 44, 26);
        c.quadraticCurveTo(128 + s * 50, 20, 128 + s * 44, 14);
        c.quadraticCurveTo(128 + s * 38, 8, 128 + s * 44, 2);
        c.stroke();
      }
    }
    c.restore();
    c.save();
    c.fillStyle = '#56748a'; c.font = '10px ui-monospace, Consolas, monospace'; c.textAlign = 'center';
    c.fillText(poseName, OLED_W / 2, 122);
    c.restore();
  }

  function drawSleep(c, d) {
    c.save();
    c.textAlign = 'center';
    var t = Date.now() / 800;
    for (var i = 0; i < 3; i++) {
      c.globalAlpha = 0.35 + 0.22 * i;
      c.fillStyle = '#8fb3c7';
      c.font = (14 + i * 8) + 'px ui-monospace, Consolas, monospace';
      c.fillText('z', 154 + i * 20, 62 - i * 15 + Math.sin(t + i) * 3);
    }
    c.globalAlpha = 1;
    c.font = '11px ui-monospace, Consolas, monospace';
    c.fillStyle = '#5d7a8c';
    c.fillText('Sleeping - OLED in power save', 128, 112);
    c.restore();
  }

  function drawNight(c, d) {
    c.save();
    var stars = [[22, 22], [52, 40], [78, 16], [198, 22], [228, 44], [182, 52], [30, 58], [220, 70]];
    c.fillStyle = '#a9c4da';
    for (var i = 0; i < stars.length; i++) {
      c.globalAlpha = 0.35 + 0.35 * (0.5 + 0.5 * Math.sin(Date.now() / 700 + i * 1.7));
      c.fillRect(stars[i][0], stars[i][1], 2, 2);
    }
    c.globalAlpha = 1;
    c.fillStyle = '#ffe9a8';
    c.beginPath(); c.arc(36, 96, 15, 0, Math.PI * 2); c.fill();
    c.fillStyle = '#04070d';
    c.beginPath(); c.arc(43, 91, 13, 0, Math.PI * 2); c.fill();
    c.fillStyle = '#e2eefb'; c.textAlign = 'center';
    c.font = 'bold 32px ui-monospace, Consolas, monospace';
    c.fillText(d.time || '--:--', 138, 74);
    c.fillStyle = '#7f9bb3'; c.font = '12px ui-monospace, Consolas, monospace';
    c.fillText(d.date || '--/--/----', 138, 98);
    c.restore();
  }

  function drawInfo(c, d) {
    c.save();
    c.fillStyle = '#8fb3c7'; c.font = '11px ui-monospace, Consolas, monospace';
    c.textAlign = 'left'; c.fillText(d.wifi.connected ? 'WiFi OK' : 'WiFi OFF', 8, 16);
    c.textAlign = 'right'; c.fillText('M' + d.mood + ' B' + d.bond, 248, 16);
    c.fillStyle = '#e6f6ff'; c.textAlign = 'center';
    c.font = 'bold 38px ui-monospace, Consolas, monospace';
    c.fillText(d.time || '--:--', 128, 54);
    c.fillStyle = '#9fb9cc'; c.font = '13px ui-monospace, Consolas, monospace';
    c.fillText(d.date || '--/--/----', 128, 74);
    c.fillStyle = '#8fb3c7'; c.font = '11px ui-monospace, Consolas, monospace';
    var wtxt = d.weather.available ? (Math.round(d.weather.tempC) + ' C ' + d.weather.text) : 'Weather --';
    c.fillText(wtxt, 128, 96);
    if (d.event && d.event !== 'none') { c.fillStyle = '#ffd58a'; c.fillText(d.event, 128, 116); }
    c.restore();
  }

  function drawOled(d) {
    var c = octx;
    c.setTransform(1, 0, 0, 1, 0, 0);
    c.clearRect(0, 0, OLED_W, OLED_H);
    c.fillStyle = '#04070d';
    c.fillRect(0, 0, OLED_W, OLED_H);
    if (!d || !d.oled) return;
    if (d.oled.sleeping) { drawSleep(c, d); return; }
    if (d.oled.screen === 'night') { drawNight(c, d); return; }
    if (d.oled.screen === 'info') { drawInfo(c, d); return; }
    drawFacePreview(c, d, d.oled.target || d.oled.pose);
  }

  // ---------- expressions ----------
  function markActiveExpression() {
    if (!statusData) return;
    var idx = String(statusData.oled.targetIndex);
    var grid = $('exprGrid');
    var btns = grid.querySelectorAll('button.expr');
    for (var i = 0; i < btns.length; i++) {
      var on = btns[i].dataset.index === idx;
      btns[i].classList.toggle('active', on);
      btns[i].setAttribute('aria-pressed', on ? 'true' : 'false');
    }
  }

  function loadExpressions() {
    return api('/api/expressions').then(function (d) {
      exprList = d.expressions || [];
      renderExpressions();
    }).catch(function () {
      setText('exprGrid', 'Expression list unavailable.');
    });
  }

  function renderExpressions() {
    var grid = $('exprGrid');
    while (grid.firstChild) grid.removeChild(grid.firstChild);
    if (!exprList.length) {
      var p = document.createElement('p'); p.className = 'hint'; p.textContent = 'No expressions reported.';
      grid.appendChild(p); return;
    }
    exprList.forEach(function (it) {
      var b = document.createElement('button');
      b.type = 'button'; b.className = 'expr';
      b.dataset.index = String(it.index); b.dataset.name = it.name;
      var num = document.createElement('span'); num.className = 'num'; num.textContent = String(it.index);
      var nm = document.createElement('span'); nm.className = 'nm'; nm.textContent = it.name;
      b.appendChild(num); b.appendChild(nm);
      b.addEventListener('click', function () {
        act(function () { return post('/api/expression', { index: it.index }); }, 'Face: ' + it.name);
      });
      grid.appendChild(b);
    });
    markActiveExpression();
  }

  // ---------- status rendering ----------
  function applyStatus(d) {
    statusData = d;
    setText('fwBadge', 'v' + d.fw);
    var wifiPill = $('wifiPill');
    if (d.wifi.connected) {
      wifiPill.textContent = 'WiFi ' + (d.wifi.ssid || 'connected');
      wifiPill.className = 'pill ok';
    } else {
      wifiPill.textContent = 'WiFi off';
      wifiPill.className = 'pill off';
    }

    drawOled(d);
    var o = d.oled;
    setText('chipScreen', o.sleeping ? 'sleep' : o.screen);
    setText('chipPose', o.pose);
    setText('chipHold', o.hold);
    setText('chipIdle', o.idleSec + ' s');

    setText('stPose', o.pose);
    setText('stTarget', o.target);
    setText('stMood', String(d.mood));
    setText('stBond', String(d.bond));
    $('barMood').style.width = Math.max(0, Math.min(100, d.mood)) + '%';
    $('barBond').style.width = Math.max(0, Math.min(100, d.bond)) + '%';
    setText('stClock', d.timeValid ? (d.time + '  ' + d.date) : 'waiting for NTP');
    setText('stEvent', d.event + (d.eventForced ? ' (forced)' : ' (auto)'));
    setText('stTouches', String(d.touches));
    setText('stGesture', d.touch.lastGesture + (d.touch.lastGestureAgeMs > 0 ? (' - ' + fmtAge(d.touch.lastGestureAgeMs)) : ''));
    if (d.weather.available) {
      setText('stWeather', Math.round(d.weather.tempC * 10) / 10 + ' C ' + d.weather.text + (d.weather.busy ? ' (fetching)' : ''));
    } else {
      setText('stWeather', d.weather.busy ? 'fetching...' : 'no data yet');
    }
    setText('stWeatherAge', d.weather.available ? fmtAge(d.weather.updatedAgeMs) : 'never');
    setText('stUptime', fmtUptime(d.uptimeMs));
    setText('stHeap', fmtKb(d.diag.freeHeap) + ' (min ' + fmtKb(d.diag.minFreeHeap) + ')');
    setText('stLoop', d.diag.loopMaxGapMs + ' ms');
    var live = d.touch.live !== 'none' ? ('live ' + d.touch.live + ' x' + d.touch.liveTaps + ' L' + d.touch.liveLevel) : 'live none';
    setText('stTouchDbg', 'irq ' + d.touch.irq + ' | dropped ' + d.touch.dropped + ' | taps ' + d.touch.tapCount +
      ' | ' + live + ' | sleepArmed ' + (d.touch.sleepArmed ? 'yes' : 'no') + ' | soothe ' + d.touch.sootheLevel);

    if (!moodDirty) {
      $('moodRange').value = d.mood; setText('moodVal', String(d.mood));
    }
    if (!bondDirty) {
      $('bondRange').value = d.bond; setText('bondVal', String(d.bond));
    }
    if (!eventDirty && document.activeElement !== $('eventSel')) {
      var sel = 'auto';
      if (d.eventForced) {
        var map = { none: 'off', Christmas: 'christmas', NewYear: 'newyear', Friday: 'friday', Monday: 'monday' };
        sel = map[d.event] || 'off';
      }
      $('eventSel').value = sel;
    }

    // WiFi + portal card
    var p = d.portal;
    var banner = $('portalBanner');
    if (p.active) {
      var bt = 'Setup portal is open. Join WiFi "' + p.ssid + '" and open http://' + p.ip + '/ on the setup page.';
      if (p.trying) bt += ' Trying to join "' + p.trySsid + '" (' + p.trySecLeft + ' s left)...';
      banner.textContent = bt;
      banner.className = 'banner show';
    } else {
      banner.className = 'banner';
    }

    setText('wifiSsid', d.wifi.connected ? (d.wifi.ssid + ' (connected)') : 'not connected');
    setText('wifiIp', d.wifi.connected ? d.wifi.ip : '-');
    setText('wifiRssi', d.wifi.connected ? (d.wifi.rssi + ' dBm') : '-');
    setText('wifiMdns', (d.wifi.mdns ? 'http://' + d.wifi.hostname + '.local/ (active)' : 'http://' + d.wifi.hostname + '.local/ (waiting for WiFi)'));
    setText('wifiCreds', d.wifi.credsFromNvs ? 'saved in NVS' : 'compile-time secrets.h');
    setText('wifiSaved', d.wifi.configuredSsid || '-');

    var ps = $('portalStatus');
    if (p.active && p.trying) {
      ps.textContent = 'Portal open - joining "' + p.trySsid + '" (' + p.trySecLeft + ' s left)...';
      ps.className = 'statusline warn';
    } else if (p.active) {
      ps.textContent = 'Portal open - AP "' + p.ssid + '" at http://' + p.ip + '/ - ' + p.clients + ' client(s) connected. ' + p.message;
      ps.className = 'statusline warn';
    } else {
      ps.textContent = 'Portal off - ' + p.message;
      ps.className = 'statusline' + (p.suppressed ? '' : ' ok');
    }
    if (portalWasTrying && !p.trying) {
      var good = d.wifi.connected && !p.active;
      showToast(p.message || (good ? 'Connected' : 'Connection failed'), good ? 'ok' : 'err');
    }
    portalWasTrying = !!p.trying;

    $('portalOnBtn').textContent = p.active ? 'Portal is open' : 'Open setup portal';
    $('portalOnBtn').disabled = p.active;
    $('portalOffBtn').disabled = !p.active;

    var canConnect = p.active && !p.trying;
    $('connectBtn').disabled = !canConnect;
    $('connectHint').textContent = !p.active
      ? 'Open the setup portal to enable connecting to a new network.'
      : (p.trying ? ('Joining "' + p.trySsid + '"... waiting for the device to connect.') : 'Pick a scanned network or type the SSID, enter the password and press Save & connect.');

    markActiveExpression();
  }

  function refreshStatus() {
    var conn = $('connPill');
    return api('/api/status').then(function (d) {
      applyStatus(d);
      conn.textContent = 'Online';
      conn.className = 'pill ok';
    }).catch(function () {
      conn.textContent = 'Offline';
      conn.className = 'pill err';
    });
  }

  // ---------- WiFi scan ----------
  function renderNetworks(list, err) {
    var box = $('netList');
    while (box.firstChild) box.removeChild(box.firstChild);
    if (!list || !list.length) {
      var e = document.createElement('div'); e.className = 'empty';
      e.textContent = err ? ('Scan failed: ' + err) : 'No networks found yet. Click Scan networks.';
      box.appendChild(e); return;
    }
    list.forEach(function (n) {
      var b = document.createElement('button');
      b.type = 'button'; b.className = 'net';
      var s = document.createElement('span'); s.className = 'ssid'; s.textContent = n.ssid;
      var r = document.createElement('span'); r.className = 'rssi'; r.textContent = n.rssi + ' dBm';
      var sec = document.createElement('span'); sec.className = 'sec' + (n.secure ? '' : ' open'); sec.textContent = n.secure ? 'LOCK' : 'OPEN';
      b.appendChild(s); b.appendChild(r); b.appendChild(sec);
      b.addEventListener('click', function () {
        $('ssidInput').value = n.ssid;
        if (!n.secure) $('passInput').value = '';
        $('passInput').focus();
        showToast('Selected "' + n.ssid + '" - enter its password and connect.', 'info');
      });
      box.appendChild(b);
    });
  }

  function pollScan() {
    if (scanPolling) return;
    scanPolling = true;
    $('scanBtn').disabled = true;
    $('scanBtn').textContent = 'Scanning...';
    (function tick() {
      api('/api/wifi/scan').then(function (d) {
        renderNetworks(d.networks || [], d.error || '');
        if (d.scanning) { setTimeout(tick, 800); return; }
        scanPolling = false;
        $('scanBtn').disabled = false;
        $('scanBtn').textContent = 'Scan networks';
      }).catch(function (e) {
        scanPolling = false;
        $('scanBtn').disabled = false;
        $('scanBtn').textContent = 'Scan networks';
        showToast(e.message || 'Scan failed', 'err');
      });
    })();
  }

  // ---------- event wiring ----------
  $('nextBtn').addEventListener('click', function () { act(function () { return post('/api/next', {}); }, function (r) { return 'Face: ' + r.expression; }); });
  $('autoBtn').addEventListener('click', function () { act(function () { return post('/api/auto', {}); }, 'Auto idle faces on'); });

  $('moodRange').addEventListener('input', function () { moodDirty = true; setText('moodVal', this.value); });
  $('bondRange').addEventListener('input', function () { bondDirty = true; setText('bondVal', this.value); });
  $('moodSet').addEventListener('click', function () {
    var v = parseInt($('moodRange').value, 10);
    moodDirty = false;
    act(function () { return post('/api/mood', { value: v }); }, function (r) { return 'Mood set to ' + r.mood; });
  });
  $('bondSet').addEventListener('click', function () {
    var v = parseInt($('bondRange').value, 10);
    bondDirty = false;
    act(function () { return post('/api/bond', { value: v }); }, function (r) { return 'Bond set to ' + r.bond; });
  });

  $('nightOnBtn').addEventListener('click', function () { act(function () { return post('/api/night', { on: true }); }, 'Night mode on'); });
  $('nightOffBtn').addEventListener('click', function () { act(function () { return post('/api/night', { on: false }); }, 'Night mode off'); });
  $('sleepBtn').addEventListener('click', function () { act(function () { return post('/api/sleep', {}); }, 'Sleeping - press Wake to wake up'); });
  $('wakeBtn').addEventListener('click', function () { act(function () { return post('/api/wake', {}); }, 'Woke up'); });
  $('weatherBtn').addEventListener('click', function () {
    act(function () { return post('/api/weather/refresh', { reaction: true }); }, 'Weather refresh started (runs in the background)');
  });

  $('eventSel').addEventListener('change', function () { eventDirty = true; });
  $('eventApply').addEventListener('click', function () {
    var ev = $('eventSel').value;
    eventDirty = false;
    act(function () { return post('/api/event', { event: ev }); }, function (r) { return 'Event: ' + r.event + (r.forced ? ' (forced)' : ' (auto)'); });
  });

  $('resetBtn').addEventListener('click', function () {
    if (!window.confirm('Reset mood to 70, bond to 5 and touches to 0?')) return;
    act(function () { return post('/api/reset', {}); }, 'Progress reset');
  });

  $('simCard').addEventListener('click', function (ev) {
    var b = ev.target.closest ? ev.target.closest('button[data-sim]') : null;
    if (!b) return;
    var g = b.dataset.sim;
    act(function () { return post('/api/sim', { gesture: g }); }, function (r) { return r.message || ('Touch sim: ' + g); });
  });

  $('portalOnBtn').addEventListener('click', function () {
    act(function () { return post('/api/wifi/portal', { on: true }); }, function (r) { return r.message || 'Setup portal opened'; });
  });
  $('portalOffBtn').addEventListener('click', function () {
    act(function () { return post('/api/wifi/portal', { on: false }); }, function (r) { return r.message || 'Setup portal closed'; });
  });
  $('scanBtn').addEventListener('click', function () {
    if (scanPolling) return;
    $('scanBtn').disabled = true;
    $('scanBtn').textContent = 'Scanning...';
    post('/api/wifi/scan', {}).then(function () {
      scanPolling = false;
      pollScan();
    }).catch(function (e) {
      if (e.status === 409) { showToast(e.message, 'info'); scanPolling = false; pollScan(); return; }
      $('scanBtn').disabled = false;
      $('scanBtn').textContent = 'Scan networks';
      showToast(e.message || 'Scan failed', 'err');
    });
  });
  $('connectForm').addEventListener('submit', function (ev) {
    ev.preventDefault();
    var ssid = $('ssidInput').value.trim();
    var pass = $('passInput').value;
    if (!ssid) { showToast('Enter or pick a WiFi name first.', 'err'); return; }
    $('connectBtn').disabled = true;
    post('/api/wifi/connect', { ssid: ssid, password: pass }).then(function () {
      $('passInput').value = '';
      showToast('Joining "' + ssid + '"... this can take up to 15 s.', 'info');
      portalWasTrying = true;
      refreshStatus();
    }).catch(function (e) {
      showToast(e.message || 'Could not start connection', 'err');
      refreshStatus();
    });
  });

  // ---------- boot ----------
  loadExpressions();
  refreshStatus();
  pollScanTimer();
  function pollScanTimer() {
    // refresh network list once on load if results already exist
    api('/api/wifi/scan').then(function (d) {
      if ((d.networks && d.networks.length) || d.scanning) { renderNetworks(d.networks || [], ''); if (d.scanning) pollScan(); }
    }).catch(function () {});
  }
  setInterval(function () { if (!document.hidden) refreshStatus(); }, 2000);
  // repaint the preview between polls so twinkles / bob stay smooth
  setInterval(function () { if (!document.hidden && statusData) drawOled(statusData); }, 120);
})();
</script>
</body>
</html>
)HTML";
