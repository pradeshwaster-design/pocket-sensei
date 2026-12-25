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
button, select, input[type="text"], input[type="password"], input[type="number"], input[type="time"] { font: inherit; color: var(--ink); }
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
select, input[type="text"], input[type="password"], input[type="number"], input[type="time"] { width: 100%; background: #0b1422; border: 1px solid #23384f; border-radius: 10px; padding: 8px 10px; outline: none; }
select:focus, input[type="text"]:focus, input[type="password"]:focus, input[type="number"]:focus, input[type="time"]:focus { border-color: var(--accent); box-shadow: 0 0 0 2px rgba(94, 234, 212, 0.12); }
/* focus timer & alarms */
.timer-layout { display: grid; grid-template-columns: minmax(0, 1.05fr) minmax(0, 0.95fr); gap: 18px; margin-top: 8px; }
.timer-display { display: flex; align-items: baseline; gap: 14px; flex-wrap: wrap; margin: 4px 0 2px; }
.timer-big { font-family: var(--mono); font-size: 46px; font-weight: 700; letter-spacing: 2px; line-height: 1.05; color: #eafffb; }
.timer-sub { color: var(--muted); font-size: 12.5px; }
.timer-progress { height: 10px; border-radius: 999px; background: #16233a; overflow: hidden; margin: 8px 0 4px; }
.timer-progress > i { display: block; height: 100%; width: 0; border-radius: 999px; background: linear-gradient(90deg, var(--accent2), var(--accent)); transition: width 0.3s linear; }
.timer-progress.break > i { background: linear-gradient(90deg, #f472b6, #fbbf24); }
.timer-progress.ring > i { background: linear-gradient(90deg, var(--danger), var(--warm)); }
.ring-banner { display: none; align-items: center; gap: 10px; flex-wrap: wrap; margin: 0 0 10px; padding: 10px 12px; border-radius: 12px; border: 1px solid #7a2a3c; background: linear-gradient(90deg, rgba(251, 113, 133, 0.2), rgba(251, 191, 36, 0.08)); color: #ffe1e6; font-size: 13px; }
.ring-banner.show { display: flex; }
.ring-banner .ring-text { flex: 1 1 180px; font-family: var(--mono); font-size: 12.5px; }
.dur-grid { display: grid; grid-template-columns: repeat(5, minmax(0, 1fr)); gap: 6px; margin: 10px 0 8px; }
.dur-grid label { display: flex; flex-direction: column; gap: 3px; font-size: 10px; letter-spacing: 0.5px; text-transform: uppercase; color: var(--muted); }
.dur-grid input { width: 100%; padding: 6px 4px; text-align: center; font-family: var(--mono); font-size: 12.5px; }
.alarm-list { display: flex; flex-direction: column; gap: 6px; }
.alarm-list .empty { color: var(--muted); font-size: 12.5px; padding: 6px 2px; }
.alarm-item { display: flex; align-items: center; gap: 8px; flex-wrap: wrap; padding: 8px 10px; border-radius: 12px; border: 1px solid #1d3048; background: var(--panel2); }
.alarm-item.off { opacity: 0.62; }
.alarm-item.ringing { border-color: var(--danger); box-shadow: 0 0 0 1px rgba(251, 113, 133, 0.3), 0 0 16px rgba(251, 113, 133, 0.18); }
.alarm-item .al-time { font-family: var(--mono); font-size: 19px; font-weight: 700; color: #eafffb; min-width: 64px; }
.alarm-item .al-meta { flex: 1 1 110px; min-width: 0; }
.alarm-item .al-label { font-size: 13px; color: var(--ink); overflow: hidden; text-overflow: ellipsis; white-space: nowrap; }
.alarm-item .al-days { font-size: 11px; color: var(--muted); font-family: var(--mono); }
.alarm-item .al-btns { display: flex; flex-wrap: wrap; gap: 5px; }
.alarm-item .al-btns button { padding: 5px 8px; font-size: 11.5px; border-radius: 8px; }
.alarm-form { margin-top: 10px; padding: 10px; border-radius: 12px; border: 1px solid #24405e; background: #0b1524; }
.alarm-form-title { font-size: 11px; letter-spacing: 0.8px; text-transform: uppercase; color: var(--accent); margin-bottom: 8px; }
.pixel-layout { display: grid; grid-template-columns: minmax(180px, 340px) minmax(0, 1fr); gap: 18px; align-items: start; }
.pixel-editor { display: block; width: 100%; height: auto; aspect-ratio: 1; border: 1px solid #42617c; border-radius: 5px; touch-action: none; cursor: crosshair; }
.pixel-editor:focus { outline: 2px solid var(--accent); outline-offset: 2px; }
.pixel-fields { display: flex; flex-direction: column; gap: 10px; }
.pixel-fields label { display: flex; flex-direction: column; gap: 4px; color: var(--muted); font-size: 12px; }
.photo-preview { width: 100%; max-width: 340px; aspect-ratio: 2; background: #101925; image-rendering: pixelated; border: 1px solid #42617c; }
@media (max-width: 650px) { .pixel-layout { grid-template-columns: 1fr; } }
.day-row { display: flex; flex-wrap: wrap; gap: 5px 8px; align-items: center; }
.day-row label { display: inline-flex; align-items: center; gap: 4px; font-size: 12px; color: #c7dcee; padding: 3px 7px; border-radius: 999px; border: 1px solid #22384f; background: #0d1828; cursor: pointer; }
.day-row input { accent-color: var(--accent); margin: 0; }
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
.view-nav { display:flex; flex-wrap:wrap; gap:6px; margin:0 0 14px; padding:7px; border:1px solid var(--line); border-radius:14px; background:var(--panel2); }
.view-nav button { flex:1 1 auto; min-height:42px; }
.view-nav button[aria-current="page"] { background:#16433f; border-color:var(--accent); color:#eafffb; }
[hidden] { display:none !important; }
.quick-actions { display:grid; grid-template-columns:repeat(auto-fit,minmax(105px,1fr)); gap:8px; }
.quick-actions button { min-height:46px; }
.gallery-grid { display:grid; grid-template-columns:repeat(auto-fill,minmax(135px,1fr)); gap:10px; margin:12px 0; }
.gallery-tile { background:var(--panel2); border:1px solid var(--line); border-radius:12px; padding:8px; min-width:0; }
.gallery-tile canvas { width:100%; aspect-ratio:2; background:#04070d; border-radius:6px; image-rendering:pixelated; }
.gallery-tile strong { display:block; overflow-wrap:anywhere; margin:5px 0; }
.gallery-tile button { padding:6px 8px; }
.pref-form { display:grid; gap:10px; max-width:480px; }
.pref-form label { display:grid; gap:4px; color:var(--muted); }
@media (prefers-reduced-motion: reduce) { *, *::before, *::after { transition:none !important; animation:none !important; } }
@media (max-width: 980px) {
  .col-5, .col-7, .col-6 { grid-column: span 12; }
  .wifi-layout, .timer-layout { grid-template-columns: minmax(0, 1fr); }
}
@media (max-width: 560px) {
  .wrap { padding: 12px 10px 28px; }
  .tiles { grid-template-columns: repeat(2, minmax(0, 1fr)); }
  .tile.wide { grid-column: span 2; }
  h1 { font-size: 19px; }
  .card { padding: 12px; }
  .timer-big { font-size: 38px; }
  .dur-grid { grid-template-columns: repeat(3, minmax(0, 1fr)); }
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
      <button type="button" id="returnFace" class="primary">Return to face</button>
      <span id="wifiPill" class="pill off">WiFi -</span>
      <span id="connPill" class="pill off">Connecting...</span>
      <a id="mdnsLink" class="pill link" href="http://pocket-sensei.local/" target="_blank" rel="noopener">pocket-sensei.local</a>
    </div>
  </header>

  <div id="portalBanner" class="banner" role="status"></div>

  <nav class="view-nav" aria-label="Dashboard sections">
    <button type="button" id="tabHome" aria-current="page">Home</button>
    <button type="button" id="tabTools">Tools</button>
    <button type="button" id="tabGallery">Gallery</button>
    <button type="button" id="tabCamera">Camera</button>
    <button type="button" id="tabCompanion">Companion</button>
    <button type="button" id="tabSettings">Settings</button>
  </nav>

  <main class="grid">
    <section class="card col-7" data-view="home">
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

    <section class="card col-5" data-view="home">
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
          <div class="k">Focus timer</div>
          <div class="v small" id="stTimer">-</div>
          <div class="meter"><i id="barTimer"></i></div>
        </div>
        <div class="tile wide">
          <div class="k">Touch engine</div>
          <div class="v small" id="stTouchDbg">-</div>
        </div>
      </div>
    </section>

    <section class="card col-12" data-view="home">
      <h2>Quick actions</h2>
      <p class="hint">Open a tool here, or tap the face to show the clock and double-tap the clock to open tools.</p>
      <div class="quick-actions">
        <button type="button" id="quickTimer">Timer</button>
        <button type="button" id="quickGallery">Gallery</button>
        <button type="button" id="quickCoin">Flip coin</button>
        <button type="button" id="quickDice">Roll D6</button>
        <button type="button" id="quickGuide">Touch guide</button>
      </div>
    </section>

    <section class="card col-12" data-view="tools" id="timerCard">
      <div class="row between" style="margin-bottom:4px">
        <div>
          <h2>Focus timer &amp; alarms</h2>
          <p class="hint" style="margin-bottom:0">On the timer screen, tap to start or pause, double-tap to skip a Pomodoro phase, triple-tap for the face, or hold for one second to open tools. On a ring screen, tap to dismiss or hold to snooze an alarm.</p>
        </div>
        <div class="chips" style="margin-top:0">
          <span class="chip">phase <b id="tmPhase">-</b></span>
          <span class="chip">status <b id="tmStatus">-</b></span>
        </div>
      </div>
      <div class="timer-layout">
        <div>
          <div id="tmRingBanner" class="ring-banner" role="status">
            <span id="tmRingText" class="ring-text">RINGING</span>
            <button type="button" id="tmRingDismiss" class="small primary">Dismiss</button>
            <button type="button" id="tmRingSnooze" class="small warm">Snooze 5 min</button>
          </div>
          <div class="timer-display">
            <div class="timer-big" id="tmBig">--:--</div>
            <div class="timer-sub" id="tmSub">loading timer...</div>
          </div>
          <div class="timer-progress" id="tmProgressWrap"><i id="tmProgress"></i></div>
          <div class="row" style="margin:10px 0 6px">
            <button type="button" id="tmStartPomo" class="primary">Start Pomodoro</button>
            <button type="button" id="tmStartTimer" class="warm">Start timer</button>
            <button type="button" id="tmToggle">Pause</button>
            <button type="button" id="tmSkip">Skip phase</button>
            <button type="button" id="tmReset">Reset</button>
            <button type="button" id="tmShow">Show on OLED</button>
            <button type="button" id="tmHide">Show face</button>
          </div>
          <div class="dur-grid">
            <label>Focus min <input type="number" id="cfgWork" min="1" max="180" step="1" inputmode="numeric"></label>
            <label>Short min <input type="number" id="cfgShort" min="1" max="60" step="1" inputmode="numeric"></label>
            <label>Long min <input type="number" id="cfgLong" min="1" max="120" step="1" inputmode="numeric"></label>
            <label>Rounds <input type="number" id="cfgRounds" min="1" max="12" step="1" inputmode="numeric"></label>
            <label>Timer min <input type="number" id="cfgTimer" min="1" max="180" step="1" inputmode="numeric"></label>
          </div>
          <div class="row">
            <button type="button" id="cfgSave" class="small primary">Save durations</button>
            <span class="form-note" style="margin:0">Focus 1-180, short break 1-60, long break 1-120, rounds 1-12, timer 1-180 minutes.</span>
          </div>
        </div>
        <div>
          <div class="row between" style="margin-bottom:8px">
            <div class="subhead" style="margin:0">Daily alarms (up to 4)</div>
            <button type="button" id="alarmNewBtn" class="small">New alarm</button>
          </div>
          <div id="alarmList" class="alarm-list"><div class="empty">Loading alarms...</div></div>
          <form id="alarmForm" class="alarm-form" autocomplete="off" style="display:none">
            <div class="alarm-form-title" id="alarmFormTitle">New alarm</div>
            <input type="hidden" id="alarmId" value="0">
            <div class="row" style="margin-bottom:8px">
              <input type="time" id="alarmTime" required aria-label="Alarm time" style="flex:0 1 130px;width:auto">
              <input type="text" id="alarmLabel" maxlength="16" placeholder="Label (optional, 16 chars)" aria-label="Alarm label" style="flex:1 1 150px;width:auto">
            </div>
            <div class="day-row" id="alarmDays">
              <label><input type="checkbox" data-day="0"> Sun</label>
              <label><input type="checkbox" data-day="1"> Mon</label>
              <label><input type="checkbox" data-day="2"> Tue</label>
              <label><input type="checkbox" data-day="3"> Wed</label>
              <label><input type="checkbox" data-day="4"> Thu</label>
              <label><input type="checkbox" data-day="5"> Fri</label>
              <label><input type="checkbox" data-day="6"> Sat</label>
            </div>
            <div class="row" style="margin-top:8px">
              <button type="button" class="small" data-alarm-days="daily">Every day</button>
              <button type="button" class="small" data-alarm-days="weekdays">Weekdays</button>
              <button type="button" class="small" data-alarm-days="weekends">Weekends</button>
            </div>
            <div class="row" style="margin-top:8px">
              <button type="submit" class="small primary">Save alarm</button>
              <button type="button" id="alarmCancel" class="small">Cancel</button>
              <span class="form-note" style="margin:0">Alarms need valid NTP time; each fires once per day at its local time.</span>
            </div>
          </form>
          <p class="form-note">Rings for 60 s. Tap the device to dismiss, hold to snooze an alarm for 5 minutes, or use the buttons here. Alarms are checked once per minute and fire on the matching weekday.</p>
        </div>
      </div>
    </section>

    <section class="card col-12" data-view="gallery">
      <h2>Device gallery</h2>
      <p class="hint">Saved images live on the device. Show one, mark a favorite or play the slideshow.</p>
      <div class="row">
        <button type="button" id="galleryAll" class="primary">All images</button>
        <button type="button" id="galleryFavorites">Favorites</button>
        <button type="button" id="galleryPlay">Play slideshow</button>
        <button type="button" id="galleryStop">Stop slideshow</button>
      </div>
      <div id="galleryGrid" class="gallery-grid" aria-live="polite"></div>
      <div class="row">
        <button type="button" id="galleryPrev">Previous</button>
        <span id="galleryPage" class="form-note"></span>
        <button type="button" id="galleryNext">Next</button>
      </div>
    </section>

    <section class="card col-12" data-view="gallery" id="pixelCard">
      <h2>Pixel Canvas</h2>
      <p class="hint">Draw 16x16 art or convert a photo to the 128x64 monochrome OLED. Saved slots live on the device.</p>
      <div class="pixel-layout">
        <div>
          <canvas id="pixelEditor" class="pixel-editor" width="320" height="320" tabindex="0" aria-label="16 by 16 pixel editor. Use arrow keys to move and space to paint."></canvas>
          <div class="row" style="margin-top:8px">
            <button type="button" id="pixelOn" aria-pressed="true">Light</button>
            <button type="button" id="pixelOff" aria-pressed="false">Dark</button>
            <button type="button" id="pixelUndo">Undo</button>
            <button type="button" id="pixelClear">Clear</button>
            <button type="button" id="pixelInvert">Invert</button>
          </div>
          <p class="form-note">Draw with a mouse or touch. With the editor focused, use arrow keys and space to paint.</p>
          <h3>Photo</h3>
          <label>Choose an image <input id="photoFile" type="file" accept="image/*"></label>
          <label>Brightness threshold <input id="photoThreshold" type="range" min="0" max="255" value="128"></label>
          <label><input id="photoDither" type="checkbox" checked> Dither photo</label>
          <canvas id="photoPreview" class="photo-preview" width="128" height="64" aria-label="Monochrome photo preview"></canvas>
          <div class="row">
            <button type="button" id="photoSave">Save photo to slot</button>
            <button type="button" id="photoShow">Show photo on OLED</button>
          </div>
          <p class="form-note" id="photoStatus">Choose a photo to convert. The original stays in your browser.</p>
        </div>
        <div class="pixel-fields">
          <label>Saved slot <select id="pixelSlot" aria-label="Saved canvas slot"></select></label>
          <label>Drawing name <input id="pixelName" type="text" maxlength="16" placeholder="e.g. Little star"></label>
          <div class="row">
            <button type="button" id="pixelLoad">Load slot</button>
            <button type="button" id="pixelShowSlot">Show saved slot</button>
            <button type="button" id="pixelSave" class="primary">Save to slot</button>
            <button type="button" id="pixelDelete">Delete slot</button>
          </div>
          <div class="row">
            <button type="button" id="pixelShow" class="warm">Show drawing on OLED</button>
            <button type="button" id="pixelHide">Return to face</button>
          </div>
          <p class="form-note" id="pixelStatus">Loading saved drawings...</p>
        </div>
      </div>
    </section>

    <section class="card col-12" data-view="tools" id="deskCard">
      <h2>Pocket Tools</h2>
      <p class="hint">Double-tap the clock or hold the timer screen for one second to open tools. Tap to move, double-tap to select, and hold to go back.</p>
      <div class="row">
        <button type="button" id="deskHome">Open tools</button>
        <button type="button" id="deskTimer">Timer menu</button>
        <button type="button" id="deskCanvas">Saved canvas menu</button>
        <button type="button" id="deskCoin">Flip coin</button>
        <label>Dice <select id="deskSides">
          <option value="4">D4</option><option value="6" selected>D6</option><option value="8">D8</option>
          <option value="10">D10</option><option value="12">D12</option><option value="20">D20</option><option value="100">D100</option>
        </select></label>
        <button type="button" id="deskDice">Roll dice</button>
        <button type="button" id="deskRps">Rock paper scissors</button>
        <button type="button" id="deskReminders">Reminder menu</button>
      </div>
      <div class="row">
        <span>Play rock paper scissors</span>
        <button type="button" id="playRock">Rock</button>
        <button type="button" id="playPaper">Paper</button>
        <button type="button" id="playScissors">Scissors</button>
      </div>
      <div class="row">
        <button type="button" id="deskNext">Next</button>
        <button type="button" id="deskSelect">Select</button>
        <button type="button" id="deskBack">Back</button>
        <button type="button" id="deskRoll">Roll again</button>
        <button type="button" id="deskClose">Return to face</button>
      </div>
      <p class="form-note" id="deskStatus">Tools closed.</p>
    </section>

    <section class="card col-12" data-view="tools" id="reminderCard">
      <h2>Quick reminders</h2>
      <p class="hint">Set repeating intervals on the device. Reminders appear on the OLED and can wake it from sleep.</p>
      <div class="pref-form">
        <div class="row">
          <label><input type="checkbox" id="remWaterOn"> Water</label>
          <label>Minutes <input type="number" id="remWaterMin" min="1" max="180" value="45"></label>
          <button type="button" id="remWaterSave">Save water</button>
        </div>
        <div class="row">
          <label><input type="checkbox" id="remBreakOn"> Break</label>
          <label>Minutes <input type="number" id="remBreakMin" min="1" max="180" value="60"></label>
          <button type="button" id="remBreakSave">Save break</button>
        </div>
        <div class="row">
          <label><input type="checkbox" id="remStudyOn"> Study</label>
          <label>Minutes <input type="number" id="remStudyMin" min="1" max="180" value="25"></label>
          <button type="button" id="remStudySave">Save study</button>
        </div>
      </div>
      <p class="form-note">Tap the reminder to dismiss it. Hold to snooze for 5 minutes.</p>
    </section>

    <section class="card col-12" data-view="camera">
      <h2>Camera to OLED</h2>
      <p class="hint">Stream a live monochrome preview from this browser to Pocket Sensei. Tap the device to stop.</p>
      <div class="preview-frame"><canvas id="cameraPreview" width="128" height="64" aria-label="Monochrome camera preview"></canvas></div>
      <div class="pref-form">
        <label>Image mode
          <select id="cameraMode"><option value="threshold">Threshold</option><option value="bayer">Ordered dots</option><option value="floyd">Error diffusion</option></select>
        </label>
        <label>Brightness cutoff <input id="cameraThreshold" type="range" min="20" max="235" value="128"></label>
        <label>Frame rate
          <select id="cameraFps"><option value="2">2 fps</option><option value="5" selected>5 fps</option><option value="8">8 fps</option></select>
        </label>
        <label><span><input id="cameraMirror" type="checkbox" checked> Mirror image</span></label>
        <label><span><input id="cameraInvert" type="checkbox"> Invert black and white</span></label>
        <div class="row">
          <button type="button" id="cameraStart" class="primary">Start camera</button>
          <button type="button" id="cameraStop">Stop camera</button>
        </div>
      </div>
      <p class="form-note" id="cameraStatus" role="status">Camera off. Camera access requires HTTPS or localhost. See the camera setup guide for the local bridge.</p>
    </section>

    <section class="card col-12" data-view="companion">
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

    <section class="card col-6" data-view="companion">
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

    <section class="card col-6" data-view="companion" id="simCard">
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

    <section class="card col-12" data-view="settings">
      <h2>Personalize</h2>
      <p class="hint">These preferences are saved on the device.</p>
      <div class="pref-form">
        <label>OLED brightness
          <select id="prefBrightness"><option value="25">25% · Low</option><option value="50">50% · Medium</option><option value="75" selected>75% · High</option><option value="100">100% · Maximum</option></select>
        </label>
        <button type="button" id="saveBrightness">Save brightness</button>
        <label>Companion name <input id="prefName" type="text" maxlength="16" value="Sensei"></label>
        <label>Slideshow speed
          <select id="prefSpeed"><option value="3">3 seconds</option><option value="5">5 seconds</option><option value="10">10 seconds</option><option value="30">30 seconds</option></select>
        </label>
        <label><span><input type="checkbox" id="prefHints" checked> Show menu gesture hints</span></label>
        <div class="row">
          <button type="button" id="savePrefs" class="primary">Save preferences</button>
          <button type="button" id="showGuide">Show touch guide</button>
        </div>
      </div>
    </section>

    <section class="card col-12" data-view="settings">
      <h2>WiFi &amp; setup portal</h2>
      <p class="hint">Open the setup portal to connect the device to WiFi.</p>
      <ol class="form-note" style="font-size:13px">
        <li>Press Open setup portal.</li>
        <li>On your phone, join <b id="portalNetwork">Pocket-Sensei-Setup</b>.</li>
        <li>Open <a id="portalAddress" href="http://192.168.4.1/" target="_blank" rel="noopener">http://192.168.4.1/</a> in your phone browser.</li>
        <li>Choose your home WiFi and save the connection.</li>
      </ol>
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
  var alarms = [];
  var alarmsLoaded = false;
  var alarmFormOpen = false;
  var cfgDirty = false;
  var lastAlarmUiKey = '';
  var activeView = 'home', galleryFavorites = false, galleryPage = 0;
  var galleryGeneration = 0, galleryCache = {}, prefsLoaded = false;
  var viewNames = ['home', 'tools', 'gallery', 'camera', 'companion', 'settings'];
  function switchView(view) {
    if (viewNames.indexOf(view) < 0) return;
    if (activeView === 'camera' && view !== 'camera') stopCamera(true);
    activeView = view;
    document.querySelectorAll('[data-view]').forEach(function (el) {
      el.hidden = el.getAttribute('data-view') !== view;
    });
    viewNames.forEach(function (v) {
      var button = $('tab' + v.charAt(0).toUpperCase() + v.slice(1));
      if (v === view) button.setAttribute('aria-current', 'page');
      else button.removeAttribute('aria-current');
    });
    if (view === 'gallery') { galleryPage = 0; loadPixelSlots(); renderGallery(); }
  }
  viewNames.forEach(function (view) {
    $('tab' + view.charAt(0).toUpperCase() + view.slice(1)).addEventListener('click', function () { switchView(view); });
  });
  $('returnFace').addEventListener('click', function () { deskAction({ action: 'face' }); });
  [['quickTimer','timer'],['quickGallery','canvas'],['quickCoin','coin'],['quickDice','dice'],['quickGuide','help'],['showGuide','help']]
    .forEach(function (pair) {
      $(pair[0]).addEventListener('click', function () { deskAction({ action: 'open', page: pair[1] }); });
    });
  $('savePrefs').addEventListener('click', function () {
    var name = $('prefName').value.trim(), seconds = Number($('prefSpeed').value);
    if (!/^[\x20-\x7e]{1,16}$/.test(name)) { showToast('Use 1-16 printable characters for the name', 'err'); return; }
    deskAction({ action: 'settings', name: name, slideSeconds: seconds, hints: $('prefHints').checked });
  });
  var brightnessDirty = false, reminderDirty = {}, reminderFields = ['Water', 'Break', 'Study'];
  $('prefBrightness').addEventListener('change', function () { brightnessDirty = true; });
  $('saveBrightness').addEventListener('click', function () {
    var value = Number($('prefBrightness').value);
    if ([25, 50, 75, 100].indexOf(value) < 0) { showToast('Choose a brightness level', 'err'); return; }
    deskAction({ action: 'brightness', value: value }).then(function (r) {
      if (r && r.desk) { brightnessDirty = false; updateDeskCard(r.desk); }
    });
  });
  function updateRemindersCard(data) {
    if (!data || !data.items) return;
    data.items.forEach(function (item) {
      var name = reminderFields.find(function (n) { return n.toLowerCase() === item.id; });
      if (!name || reminderDirty[name]) return;
      $('rem' + name + 'On').checked = !!item.enabled;
      $('rem' + name + 'Min').value = String(item.minutes);
    });
  }
  reminderFields.forEach(function (name) {
    ['On', 'Min'].forEach(function (field) {
      $('rem' + name + field).addEventListener('change', function () { reminderDirty[name] = true; });
      $('rem' + name + field).addEventListener('input', function () { reminderDirty[name] = true; });
    });
    $('rem' + name + 'Save').addEventListener('click', function () {
      var minutes = Number($('rem' + name + 'Min').value);
      if (!Number.isInteger(minutes) || minutes < 1 || minutes > 180) {
        showToast('Use an integer from 1 to 180 minutes', 'err'); return;
      }
      act(function () { return post('/api/reminders', {
        id: name.toLowerCase(), enabled: $('rem' + name + 'On').checked, minutes: minutes
      }); }, 'Reminder saved').then(function (r) {
        if (r) { reminderDirty[name] = false; updateRemindersCard(r.reminders); }
      });
    });
  });
  $('galleryAll').addEventListener('click', function () { galleryFavorites = false; galleryPage = 0; renderGallery(); });
  $('galleryFavorites').addEventListener('click', function () { galleryFavorites = true; galleryPage = 0; renderGallery(); });
  $('galleryPlay').addEventListener('click', function () { deskAction({ action: 'slideshow' }); });
  $('galleryStop').addEventListener('click', function () { deskAction({ action: 'stop' }); });
  $('galleryPrev').addEventListener('click', function () { if (galleryPage) { --galleryPage; renderGallery(); } });
  $('galleryNext').addEventListener('click', function () { ++galleryPage; renderGallery(); });

  function renderGallery() {
    if (activeView !== 'gallery') return;
    var generation = ++galleryGeneration, grid = $('galleryGrid');
    var list = pixelSlots.filter(function (s) { return !galleryFavorites || s.favorite; });
    var pages = Math.max(1, Math.ceil(list.length / 12));
    galleryPage = Math.min(galleryPage, pages - 1);
    $('galleryAll').className = galleryFavorites ? '' : 'primary';
    $('galleryFavorites').className = galleryFavorites ? 'primary' : '';
    $('galleryPrev').disabled = galleryPage === 0;
    $('galleryNext').disabled = galleryPage >= pages - 1;
    setText('galleryPage', 'Page ' + (galleryPage + 1) + ' of ' + pages);
    grid.textContent = '';
    if (!list.length) {
      grid.textContent = galleryFavorites ? 'No favorites yet. Star an image in All images.' : 'No saved images yet. Draw or upload below.';
      return;
    }
    var chain = Promise.resolve();
    list.slice(galleryPage * 12, galleryPage * 12 + 12).forEach(function (slot) {
      var tile = document.createElement('div'); tile.className = 'gallery-tile';
      var thumb = document.createElement('canvas'); thumb.width = 256; thumb.height = 128;
      thumb.setAttribute('aria-label', slot.name + ' thumbnail'); tile.appendChild(thumb);
      var title = document.createElement('strong'); title.textContent = slot.id + ' · ' + slot.name; tile.appendChild(title);
      var row = document.createElement('div'); row.className = 'row'; tile.appendChild(row);
      function button(text, fn) {
        var b = document.createElement('button'); b.type = 'button'; b.textContent = text;
        b.addEventListener('click', fn); row.appendChild(b); return b;
      }
      button('Show', function () { pixelAction({ action: 'show', id: slot.id }); });
      var star = button(slot.favorite ? 'Unstar' : 'Star', function () {
        deskAction({ action: 'favorite', id: slot.id, favorite: !slot.favorite }).then(function (r) { if (r) loadPixelSlots(); });
      });
      star.setAttribute('aria-pressed', slot.favorite ? 'true' : 'false');
      button('Edit', function () { $('pixelSlot').value = String(slot.id); $('pixelLoad').click(); $('pixelCard').scrollIntoView(); });
      grid.appendChild(tile);
      function paint(data) {
        if (generation !== galleryGeneration) return;
        var c = thumb.getContext('2d'); c.fillStyle = '#04070d'; c.fillRect(0, 0, 256, 128);
        drawCanvasPreview(c, data);
      }
      if (galleryCache[slot.id]) paint(galleryCache[slot.id]);
      else chain = chain.then(function () {
        if (generation !== galleryGeneration) return;
        return api('/api/canvas?id=' + slot.id).then(function (r) {
          galleryCache[slot.id] = r.item.data; paint(r.item.data);
        }).catch(function () {});
      });
    });
  }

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
  // Camera frames use the same 128x64, row-major, MSB-first format as photos.
  function cameraPack(rgba, mode, cutoff, invert) {
    var w = 128, h = 64, count = w * h, light = new Float32Array(count);
    var bytes = new Uint8Array(count / 8);
    var bayer = [0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5];
    for (var i = 0; i < count; i++)
      light[i] = (rgba[i*4] * 77 + rgba[i*4+1] * 150 + rgba[i*4+2] * 29) / 256;
    for (var y = 0; y < h; y++) for (var x = 0; x < w; x++) {
      var p = y*w+x, limit = cutoff;
      if (mode === 'bayer') limit += (bayer[(y%4)*4+x%4] - 7.5) * 8;
      var on = light[p] >= limit;
      if (mode === 'floyd') {
        var error = light[p] - (on ? 255 : 0);
        if (x+1 < w) light[p+1] += error * 7/16;
        if (y+1 < h) {
          if (x > 0) light[p+w-1] += error * 3/16;
          light[p+w] += error * 5/16;
          if (x+1 < w) light[p+w+1] += error / 16;
        }
      }
      if (on !== !!invert) bytes[p >> 3] |= 0x80 >> (p & 7);
    }
    return bytes;
  }
  function cameraHex(bytes) {
    var hex = '';
    for (var i = 0; i < bytes.length; i++) hex += bytes[i].toString(16).padStart(2, '0');
    return hex;
  }
  var cameraState = { generation: 0, stream: null, session: 0, timer: null, video: null, hex: '' };
  function stopCamera(notify, message) {
    cameraState.generation++;
    if (cameraState.timer !== null) clearTimeout(cameraState.timer);
    cameraState.timer = null;
    if (cameraState.stream) cameraState.stream.getTracks().forEach(function (t) { t.stop(); });
    cameraState.stream = null;
    var session = cameraState.session; cameraState.session = 0;
    cameraState.video = null; cameraState.hex = '';
    if (notify && session) post('/api/camera', { action: 'stop', session: session }).catch(function () {});
    setText('cameraStatus', message || 'Camera off.');
  }
  function cameraPaint(bytes) {
    var c = $('cameraPreview').getContext('2d'), img = c.createImageData(128, 64);
    for (var i = 0; i < 8192; i++) {
      var v = (bytes[i >> 3] & (0x80 >> (i & 7))) ? 255 : 0;
      img.data[i*4] = img.data[i*4+1] = img.data[i*4+2] = v; img.data[i*4+3] = 255;
    }
    c.putImageData(img, 0, 0);
  }
  function cameraPump(generation, context) {
    if (generation !== cameraState.generation || !cameraState.session) return;
    var video = cameraState.video, vw = video.videoWidth, vh = video.videoHeight;
    if (!vw || !vh) { cameraState.timer = setTimeout(function () { cameraPump(generation, context); }, 200); return; }
    var sw = Math.min(vw, vh * 2), sh = sw / 2;
    context.save();
    if ($('cameraMirror').checked) { context.translate(128, 0); context.scale(-1, 1); }
    context.drawImage(video, (vw-sw)/2, (vh-sh)/2, sw, sh, 0, 0, 128, 64);
    context.restore();
    var bytes = cameraPack(context.getImageData(0, 0, 128, 64).data, $('cameraMode').value,
      Number($('cameraThreshold').value), $('cameraInvert').checked);
    cameraState.hex = cameraHex(bytes); cameraPaint(bytes);
    post('/api/camera', { action: 'frame', session: cameraState.session, data: cameraState.hex })
      .then(function () {
        if (generation !== cameraState.generation) return;
        cameraState.timer = setTimeout(function () { cameraPump(generation, context); },
          1000 / (Number($('cameraFps').value) || 5));
      }).catch(function (e) {
        if (generation === cameraState.generation) stopCamera(true, 'Stream stopped. ' + e.message);
      });
  }
  async function startCamera() {
    if (cameraState.stream || cameraState.session) return;
    if (!window.isSecureContext || !navigator.mediaDevices || !navigator.mediaDevices.getUserMedia) {
      setText('cameraStatus', 'Camera needs HTTPS or localhost. See the camera setup guide.'); return;
    }
    var generation = ++cameraState.generation;
    setText('cameraStatus', 'Requesting camera access...');
    try {
      var stream = await navigator.mediaDevices.getUserMedia({ video: { facingMode: 'user' }, audio: false });
      if (generation !== cameraState.generation) { stream.getTracks().forEach(function (t) { t.stop(); }); return; }
      cameraState.stream = stream;
      var video = document.createElement('video');
      video.muted = true; video.playsInline = true; video.srcObject = stream;
      cameraState.video = video;
      await video.play();
      if (generation !== cameraState.generation) return;
      var result = await post('/api/camera', { action: 'start' });
      if (generation !== cameraState.generation) {
        post('/api/camera', { action: 'stop', session: result.session }).catch(function () {}); return;
      }
      cameraState.session = result.session;
      var scratch = document.createElement('canvas'); scratch.width = 128; scratch.height = 64;
      setText('cameraStatus', 'Streaming to the OLED. Tap the device or Stop camera to end.');
      cameraPump(generation, scratch.getContext('2d', { willReadFrequently: true }));
    } catch (e) {
      if (generation === cameraState.generation) stopCamera(true, 'Camera could not start. ' + (e.message || e));
    }
  }
  $('cameraStart').addEventListener('click', startCamera);
  $('cameraStop').addEventListener('click', function () { stopCamera(true); });
  if (window.addEventListener) window.addEventListener('pagehide', function () { stopCamera(true); });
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
  function updatePortalGuide(p) {
    if (!p) return;
    setText('portalNetwork', p.ssid || 'Pocket-Sensei-Setup');
    var address = 'http://' + (p.ip || '192.168.4.1') + '/';
    $('portalAddress').textContent = address;
    $('portalAddress').href = address;
  }
  function setClass(id, cls) { var el = $(id); if (el) el.className = cls; }
  function pad2(n) { n = Math.floor(n); return (n < 10 ? '0' : '') + n; }
  function fmtMs(ms) {
    var s = Math.max(0, Math.ceil((ms || 0) / 1000));
    return pad2(Math.floor(s / 60)) + ':' + pad2(s % 60);
  }
  // countdown extrapolated between 2 s status polls while the timer runs
  function timerRemainingMs(d) {
    var tm = d && d.timer ? d.timer : null;
    if (!tm) return 0;
    var rem = tm.remainingMs || 0;
    if (tm.status === 'running' && d.__recvAt) rem = Math.max(0, rem - (Date.now() - d.__recvAt));
    return rem;
  }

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

  function roundRectPath(c, x, y, w, h, r) {
    if (w < 0) w = 0;
    if (h < 0) h = 0;
    r = Math.min(r, w / 2, h / 2);
    c.beginPath();
    c.moveTo(x + r, y);
    c.lineTo(x + w - r, y); c.quadraticCurveTo(x + w, y, x + w, y + r);
    c.lineTo(x + w, y + h - r); c.quadraticCurveTo(x + w, y + h, x + w - r, y + h);
    c.lineTo(x + r, y + h); c.quadraticCurveTo(x, y + h, x, y + h - r);
    c.lineTo(x, y + r); c.quadraticCurveTo(x, y, x + r, y);
    c.closePath();
  }

  // Mirrors focus.cpp drawTimerNormal(): top bar, big MM:SS, progress bar, hint
  function drawTimerPreview(c, d) {
    var tm = d.timer || {};
    var ink = '#dcf5ff', dim = '#8fb3c7';
    c.save();
    c.fillStyle = ink; c.strokeStyle = ink;
    c.font = 'bold 12px ui-monospace, Consolas, monospace';
    c.textAlign = 'left';
    var top = 'TIMER';
    if (tm.kind === 'pomodoro') {
      if (tm.phase === 'work') top = 'FOCUS ' + tm.round + '/' + tm.rounds;
      else if (tm.phase === 'short_break') top = 'SHORT BREAK';
      else top = 'LONG BREAK';
    }
    c.fillText(top, 5, 18);
    if (d.timeValid && d.time) {
      c.fillStyle = dim; c.font = '10px ui-monospace, Consolas, monospace'; c.textAlign = 'right';
      c.fillText(d.time, 251, 18);
    }
    c.fillStyle = ink; c.textAlign = 'center';
    c.font = 'bold 40px ui-monospace, Consolas, monospace';
    c.fillText(fmtMs(timerRemainingMs(d)), 128, 72);
    var total = tm.totalMs || 0, rem = timerRemainingMs(d);
    var frac = total > 0 ? Math.max(0, Math.min(1, (total - rem) / total)) : 0;
    c.lineWidth = 2.5; c.strokeStyle = ink;
    roundRectPath(c, 16, 84, 224, 16, 6); c.stroke();
    if (frac > 0) { c.fillStyle = ink; roundRectPath(c, 20, 88, 216 * frac, 8, 3); c.fill(); }
    c.fillStyle = dim; c.font = '9px ui-monospace, Consolas, monospace'; c.textAlign = 'center';
    var hint = 'READY - Tap: start  Hold: menu';
    if (tm.status === 'running') hint = 'Tap: pause  Hold: menu';
    else if (tm.status === 'paused' && rem < total) hint = 'PAUSED - Tap: start  Hold: menu';
    c.fillText(hint, 128, 122);
    c.restore();
  }

  // Mirrors focus.cpp drawRingScreen(): alarm overlay or phase-done ring,
  // pulsing by full-screen inversion every 450 ms like the OLED.
  function drawRingPreview(c, d) {
    var tm = d.timer || {};
    var inv = (Math.floor(Date.now() / 450) % 2) === 1;
    var ink = inv ? '#04070d' : '#e6f6ff';
    var dim = inv ? '#1c2a38' : '#8fb3c7';
    c.save();
    if (inv) { c.fillStyle = '#e6f6ff'; c.fillRect(0, 0, OLED_W, OLED_H); }
    var top, big, sub, hint, right = 'RINGING';
    if (tm.alarmRinging) {
      top = tm.alarmSnoozed ? 'SNOOZE' : 'ALARM';
      big = tm.alarmTime || '--:--';
      sub = tm.alarmLabel || "Time's up!";
      hint = 'Tap: dismiss  Hold: snooze';
    } else {
      if (tm.kind === 'timer') { top = 'TIMER DONE'; big = 'TIME UP!'; sub = 'Duration ' + fmtMs(tm.totalMs) + ' complete'; }
      else if (tm.phase === 'work') { top = 'WORK DONE'; big = 'BREAK!'; sub = (tm.nextPhaseLabel || 'Break') + ' ' + fmtMs(tm.nextMs) + ' ready'; }
      else { top = 'BREAK DONE'; big = 'FOCUS!'; sub = 'Focus ' + fmtMs(tm.nextMs) + ' ready'; }
      hint = 'Tap: dismiss  Hold: reset';
      right = d.timeValid && d.time ? d.time : '';
    }
    c.fillStyle = ink; c.font = 'bold 12px ui-monospace, Consolas, monospace'; c.textAlign = 'left';
    c.fillText(top, 5, 18);
    if (right) { c.fillStyle = dim; c.font = '10px ui-monospace, Consolas, monospace'; c.textAlign = 'right'; c.fillText(right, 251, 18); }
    c.fillStyle = ink; c.textAlign = 'center';
    c.font = 'bold 40px ui-monospace, Consolas, monospace';
    c.fillText(big, 128, 72);
    c.font = 'bold 15px ui-monospace, Consolas, monospace';
    c.fillText(sub, 128, 98);
    c.fillStyle = dim; c.font = '9px ui-monospace, Consolas, monospace';
    c.fillText(hint, 128, 122);
    c.restore();
  }

  // Canvas wire format: row-major, most significant bit at the left.
  function decodePixels(hex) {
    if (typeof hex !== 'string' || !/^[0-9a-f]{64}$/i.test(hex)) return null;
    var pixels = [];
    for (var i = 0; i < hex.length; i++) {
      var n = parseInt(hex.charAt(i), 16);
      for (var bit = 3; bit >= 0; bit--) pixels.push((n >> bit) & 1);
    }
    return pixels;
  }
  function encodePixels(pixels) {
    var hex = '';
    for (var i = 0; i < 256; i += 4)
      hex += ((pixels[i] << 3) | (pixels[i + 1] << 2) | (pixels[i + 2] << 1) | pixels[i + 3]).toString(16);
    return hex;
  }
  function drawCanvasPreview(c, hex) {
    if (typeof hex === 'string' && /^[0-9a-f]{2048}$/i.test(hex)) {
      c.fillStyle = '#e6f6ff';
      for (var py = 0; py < 64; py++) for (var px = 0; px < 128; px++) {
        var byte = parseInt(hex.substr(py * 32 + Math.floor(px / 8) * 2, 2), 16);
        if (byte & (128 >> (px % 8))) c.fillRect(px * 2, py * 2, 2, 2);
      }
      return;
    }
    var pixels = decodePixels(hex);
    if (!pixels) return;
    c.fillStyle = '#e6f6ff';
    for (var y = 0; y < 16; y++)
      for (var x = 0; x < 16; x++)
        if (pixels[y * 16 + x]) c.fillRect(64 + x * 8, y * 8, 8, 8);
  }
  function drawDeskPreview(c, desk) {
    c.fillStyle = '#e6f6ff'; c.font = '12px monospace';
    c.fillText('POCKET TOOLS / ' + desk.page.toUpperCase(), 5, 16);
    c.fillRect(0, 21, 256, 1);
    if (desk.page === 'rps-result') {
      var moves = ['Rock', 'Paper', 'Scissors'];
      c.font = '16px monospace';
      c.fillText('You: ' + moves[desk.rpsPlayer], 12, 48);
      c.fillText('Sensei: ' + moves[desk.rps], 12, 72);
      c.fillText(['Draw', 'You win!', 'Sensei wins'][desk.rpsOutcome] || '', 12, 96);
    } else if (desk.page === 'coin' || desk.page === 'dice') {
      c.font = 'bold 28px monospace';
      var result = desk.page === 'coin' ? (desk.value === 1 ? 'HEADS' : 'TAILS') : 'D' + desk.sides + '  ' + desk.value;
      c.fillText(result, 28, 72);
    } else if (desk.page === 'custom') {
      c.font = 'bold 28px monospace'; c.fillText(desk.minutes + ' min', 45, 72);
    } else {
      c.fillRect(0, 32, 256, 23); c.fillStyle = '#04070d';
      c.fillText(desk.item || 'No saved drawings', 8, 48);
    }
    c.fillStyle = '#e6f6ff'; c.font = '11px monospace';
    c.fillText('Tap: next  2x: select  Hold: back', 4, 122);
  }

  function drawOled(d) {
    var c = octx;
    c.setTransform(1, 0, 0, 1, 0, 0);
    c.clearRect(0, 0, OLED_W, OLED_H);
    c.fillStyle = '#04070d';
    c.fillRect(0, 0, OLED_W, OLED_H);
    if (!d || !d.oled) return;
    if (d.oled.sleeping) { drawSleep(c, d); return; }
    if (d.timer && d.timer.alarmRinging) { drawRingPreview(c, d); return; }
    if (d.oled.screen === 'alarm') { drawRingPreview(c, d); return; }
    if (d.oled.screen === 'timer') {
      if (d.timer && d.timer.focusRinging) { drawRingPreview(c, d); return; }
      drawTimerPreview(c, d); return;
    }
    if (d.oled.screen === 'canvas' || (d.oled.screen === 'desk' && d.desk && d.desk.page === 'art')) {
      drawCanvasPreview(c, d.canvas && d.canvas.data); return;
    }
    if (d.oled.screen === 'camera') {
      if (cameraState.hex) drawCanvasPreview(c, cameraState.hex);
      else { c.fillStyle = '#e6f6ff'; c.font = '14px monospace'; c.fillText('Camera streaming', 45, 65); }
      return;
    }
    if (d.oled.screen === 'desk' && d.desk) { drawDeskPreview(c, d.desk); return; }
    if (d.oled.screen === 'reminder') {
      c.fillStyle = '#e6f6ff'; c.font = '14px monospace';
      c.fillText('QUICK REMINDER', 8, 20);
      c.fillText(d.oled.reminder || '', 8, 65);
      c.fillText('Tap: done  Hold: snooze', 4, 120); return;
    }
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
    d.__recvAt = Date.now();
    statusData = d;
    updateDeskCard(d.desk);
    updateRemindersCard(d.reminders);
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
    updatePortalGuide(p);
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

    updateTimerCard();
    markActiveExpression();
  }

  // ---------- pixel canvas ----------
  var pixelData = Array(256).fill(0);
  var pixelHistory = [];
  var pixelBrush = 1;
  var pixelCursor = { x: 0, y: 0 };
  var pixelDragging = false;
  var pixelLast = null;
  var pixelSlots = [];
  var pixelCapacity = 128, photoData = null, photoImage = null;
  var pixelEditor = $('pixelEditor');
  var pixelContext = pixelEditor.getContext('2d');

  function drawPixelEditor() {
    var c = pixelContext;
    c.fillStyle = '#101925'; c.fillRect(0, 0, 320, 320);
    c.fillStyle = '#e6f6ff';
    for (var y = 0; y < 16; y++)
      for (var x = 0; x < 16; x++)
        if (pixelData[y * 16 + x]) c.fillRect(x * 20, y * 20, 20, 20);
    c.strokeStyle = '#41546a'; c.lineWidth = 1; c.beginPath();
    for (var i = 1; i < 16; i++) {
      c.moveTo(i * 20 + 0.5, 0); c.lineTo(i * 20 + 0.5, 320);
      c.moveTo(0, i * 20 + 0.5); c.lineTo(320, i * 20 + 0.5);
    }
    c.stroke();
    if (document.activeElement === pixelEditor) {
      c.strokeStyle = '#34d399'; c.lineWidth = 3;
      c.strokeRect(pixelCursor.x * 20 + 2, pixelCursor.y * 20 + 2, 16, 16);
    }
    $('pixelUndo').disabled = !pixelHistory.length;
  }
  function rememberPixels() {
    pixelHistory.push(pixelData.slice());
    if (pixelHistory.length > 30) pixelHistory.shift();
  }
  function pixelPoint(e) {
    var r = pixelEditor.getBoundingClientRect();
    var x = Math.floor((e.clientX - r.left) * 16 / r.width);
    var y = Math.floor((e.clientY - r.top) * 16 / r.height);
    return x >= 0 && x < 16 && y >= 0 && y < 16 ? { x: x, y: y } : null;
  }
  function paintLine(a, b) {
    var x = a.x, y = a.y, dx = Math.abs(b.x - x), dy = -Math.abs(b.y - y);
    var sx = x < b.x ? 1 : -1, sy = y < b.y ? 1 : -1, err = dx + dy;
    for (;;) {
      pixelData[y * 16 + x] = pixelBrush;
      if (x === b.x && y === b.y) break;
      var e = 2 * err;
      if (e >= dy) { err += dy; x += sx; }
      if (e <= dx) { err += dx; y += sy; }
    }
    pixelCursor = b;
  }
  function updateBrush(value) {
    pixelBrush = value;
    $('pixelOn').setAttribute('aria-pressed', value === 1 ? 'true' : 'false');
    $('pixelOff').setAttribute('aria-pressed', value === 0 ? 'true' : 'false');
  }
  pixelEditor.addEventListener('pointerdown', function (e) {
    var p = pixelPoint(e); if (!p || pixelDragging) return;
    e.preventDefault(); rememberPixels(); pixelDragging = true; pixelLast = p;
    pixelEditor.setPointerCapture(e.pointerId); paintLine(p, p); drawPixelEditor();
  });
  pixelEditor.addEventListener('pointermove', function (e) {
    if (!pixelDragging) return;
    var p = pixelPoint(e);
    if (!p) { pixelLast = null; return; }
    paintLine(pixelLast || p, p); pixelLast = p; drawPixelEditor();
  });
  function endPixelStroke() { pixelDragging = false; pixelLast = null; }
  pixelEditor.addEventListener('pointerup', endPixelStroke);
  pixelEditor.addEventListener('pointercancel', endPixelStroke);
  pixelEditor.addEventListener('lostpointercapture', endPixelStroke);
  pixelEditor.addEventListener('focus', drawPixelEditor);
  pixelEditor.addEventListener('blur', drawPixelEditor);
  pixelEditor.addEventListener('keydown', function (e) {
    var x = pixelCursor.x, y = pixelCursor.y;
    if (e.key === 'ArrowLeft') x--;
    else if (e.key === 'ArrowRight') x++;
    else if (e.key === 'ArrowUp') y--;
    else if (e.key === 'ArrowDown') y++;
    else if (e.key === ' ') { rememberPixels(); pixelData[y * 16 + x] = pixelBrush; }
    else return;
    e.preventDefault();
    pixelCursor = { x: Math.max(0, Math.min(15, x)), y: Math.max(0, Math.min(15, y)) };
    drawPixelEditor();
  });
  $('pixelOn').addEventListener('click', function () { updateBrush(1); });
  $('pixelOff').addEventListener('click', function () { updateBrush(0); });
  $('pixelUndo').addEventListener('click', function () {
    if (pixelHistory.length) { pixelData = pixelHistory.pop(); drawPixelEditor(); }
  });
  $('pixelClear').addEventListener('click', function () {
    rememberPixels(); pixelData.fill(0); drawPixelEditor();
  });
  $('pixelInvert').addEventListener('click', function () {
    rememberPixels(); pixelData = pixelData.map(function (p) { return 1 - p; }); drawPixelEditor();
  });
  function updatePixelSlots(canvas) {
    pixelSlots = canvas.slots || [];
    pixelCapacity = canvas.capacity || 128;
    var select = $('pixelSlot'), selected = Number(select.value) || 0;
    select.textContent = '';
    for (var id = 1; id <= pixelCapacity; id++) {
      var art = pixelSlots.find(function (s) { return s.id === id; });
      var option = document.createElement('option');
      option.value = String(id); option.textContent = id + ' - ' + (art ? art.name + ' (' + (art.type || 'pixel') + ')' : 'Empty');
      select.appendChild(option);
    }
    select.value = String(selected || 1);
    setText('pixelStatus', pixelSlots.length + ' / ' + pixelCapacity + ' slots used' +
      (canvas.freeEntries === undefined ? '' : ' - ' + canvas.freeEntries + ' NVS entries free'));
    renderGallery();
  }
  function loadPixelSlots() {
    return api('/api/canvas').then(function (r) { updatePixelSlots(r.canvas); })
      .catch(function () { setText('pixelStatus', 'Canvas storage unavailable.'); });
  }
  function pixelAction(body) {
    if (body.action === 'save' || body.action === 'delete') {
      delete galleryCache[body.id]; ++galleryGeneration;
    }
    return act(function () { return post('/api/canvas', body); }, function (r) { return 'Canvas: ' + r.action; })
      .then(function (r) { if (r) updatePixelSlots(r.canvas); return r; });
  }
  function selectedPixelSlot() {
    var id = Number($('pixelSlot').value);
    return pixelSlots.find(function (s) { return s.id === id; });
  }
  $('pixelLoad').addEventListener('click', function () {
    var art = selectedPixelSlot();
    if (!art) { showToast('This slot is empty', 'err'); return; }
    api('/api/canvas?id=' + art.id).then(function (r) {
      var item = r.item;
      $('pixelName').value = item.name;
      if (item.type === 'photo') {
        photoImage = null; photoData = item.data; drawPhotoPreview();
        setText('photoStatus', 'Loaded saved photo.');
      } else {
        var decoded = decodePixels(item.data);
        if (!decoded) throw new Error('Invalid saved drawing');
        rememberPixels(); pixelData = decoded; drawPixelEditor();
      }
    }).catch(function (e) { showToast(e.message, 'err'); });
  });
  function saveCanvas(data) {
    var id = Number($('pixelSlot').value), name = $('pixelName').value.trim();
    if (!data) { showToast('Choose a photo first', 'err'); return; }
    if (!/^[\x20-\x7e]{1,16}$/.test(name) || id < 1 || id > pixelCapacity || !id) {
      showToast('Enter a name of 1-16 printable ASCII characters and choose a slot', 'err'); return;
    }
    if (selectedPixelSlot() && !window.confirm('Replace this saved drawing?')) return;
    pixelAction({ action: 'save', id: id, name: name, data: data });
  }
  $('pixelSave').addEventListener('click', function () { saveCanvas(encodePixels(pixelData)); });
  $('pixelDelete').addEventListener('click', function () {
    var art = selectedPixelSlot();
    if (!art || !window.confirm('Delete the selected saved drawing?')) return;
    pixelAction({ action: 'delete', id: art.id });
  });
  $('pixelShowSlot').addEventListener('click', function () {
    var art = selectedPixelSlot();
    if (art) pixelAction({ action: 'show', id: art.id });
    else showToast('This slot is empty', 'err');
  });
  $('pixelShow').addEventListener('click', function () { pixelAction({ action: 'preview', data: encodePixels(pixelData) }); });
  $('pixelHide').addEventListener('click', function () { pixelAction({ action: 'hide' }); });

  // Convert a centered crop to the exact 128x64, one-bit OLED format.
  function photoToHex(rgba, threshold, dither) {
    var w = 128, h = 64, gray = new Float32Array(w * h), bytes = new Uint8Array(1024);
    for (var i = 0; i < gray.length; i++)
      gray[i] = 0.2126 * rgba[4*i] + 0.7152 * rgba[4*i+1] + 0.0722 * rgba[4*i+2];
    for (var y = 0; y < h; y++) for (var x = 0; x < w; x++) {
      var p = y*w+x, old = gray[p], on = old >= threshold ? 255 : 0;
      if (on) bytes[y*16 + (x >> 3)] |= 128 >> (x & 7);
      if (dither) {
        var e = old - on;
        if (x+1 < w) gray[p+1] += e*7/16;
        if (y+1 < h) {
          if (x) gray[p+w-1] += e*3/16;
          gray[p+w] += e*5/16;
          if (x+1 < w) gray[p+w+1] += e/16;
        }
      }
    }
    return Array.from(bytes, function (b) { return b.toString(16).padStart(2, '0'); }).join('');
  }
  function drawPhotoPreview() {
    var c = $('photoPreview').getContext('2d'), img = c.createImageData(128, 64);
    for (var i = 0; i < 8192; i++) {
      var byte = photoData ? parseInt(photoData.substr((i >> 3)*2, 2), 16) : 0;
      var v = byte & (128 >> (i & 7)) ? 255 : 0;
      img.data[4*i] = img.data[4*i+1] = img.data[4*i+2] = v; img.data[4*i+3] = 255;
    }
    c.putImageData(img, 0, 0);
  }
  function convertPhoto() {
    if (!photoImage) return;
    var tmp = document.createElement('canvas'); tmp.width = 128; tmp.height = 64;
    var c = tmp.getContext('2d'), scale = Math.max(128/photoImage.width, 64/photoImage.height);
    var w = photoImage.width*scale, h = photoImage.height*scale;
    c.fillStyle = '#000'; c.fillRect(0, 0, 128, 64);
    c.drawImage(photoImage, (128-w)/2, (64-h)/2, w, h);
    photoData = photoToHex(c.getImageData(0, 0, 128, 64).data,
      Number($('photoThreshold').value), $('photoDither').checked);
    drawPhotoPreview(); setText('photoStatus', 'Photo ready. Choose a slot and name to save.');
  }
  $('photoFile').addEventListener('change', function (e) {
    var file = e.target.files && e.target.files[0]; if (!file) return;
    var url = URL.createObjectURL(file), image = new Image();
    image.onload = function () { URL.revokeObjectURL(url); photoImage = image; convertPhoto(); };
    image.onerror = function () { URL.revokeObjectURL(url); showToast('Could not open image', 'err'); };
    image.src = url;
  });
  $('photoThreshold').addEventListener('input', convertPhoto);
  $('photoDither').addEventListener('change', convertPhoto);
  $('photoSave').addEventListener('click', function () { saveCanvas(photoData); });
  $('photoShow').addEventListener('click', function () {
    if (photoData) pixelAction({ action: 'preview', data: photoData });
    else showToast('Choose a photo first', 'err');
  });
  function updateDeskCard(d) {
    if (!d) return;
    if (!brightnessDirty && d.brightness) $('prefBrightness').value = String(d.brightness);
    if (!prefsLoaded && d.name) {
      $('prefName').value = d.name;
      $('prefSpeed').value = String(d.slideSeconds || 5);
      $('prefHints').checked = d.hints !== false;
      prefsLoaded = true;
    }
    var info = d.visible ? d.page + (d.item ? ' - ' + d.item : '') : 'Tools closed';
    if (d.visible && d.page === 'coin') info += d.value === 1 ? ' - Heads' : ' - Tails';
    if (d.visible && d.page === 'dice') info += ' - D' + d.sides + ': ' + d.value;
    if (d.visible && d.page === 'rps-result') info += ' - ' + (['Draw', 'You win', 'Sensei wins'][d.rpsOutcome] || '');
    if (d.visible && d.page === 'custom') info += ' - ' + d.minutes + ' min';
    setText('deskStatus', info);
  }
  function deskAction(body) {
    return act(function () { return post('/api/desk', body); }, 'Tools updated')
      .then(function (r) { if (r) updateDeskCard(r.desk); return r; });
  }
  $('deskHome').addEventListener('click', function () { deskAction({ action: 'open', page: 'home' }); });
  $('deskTimer').addEventListener('click', function () { deskAction({ action: 'open', page: 'timer' }); });
  $('deskCanvas').addEventListener('click', function () { deskAction({ action: 'open', page: 'canvas' }); });
  $('deskCoin').addEventListener('click', function () { deskAction({ action: 'open', page: 'coin' }); });
  $('deskRps').addEventListener('click', function () { deskAction({ action: 'open', page: 'rps' }); });
  $('deskReminders').addEventListener('click', function () { deskAction({ action: 'open', page: 'reminders' }); });
  ['Rock', 'Paper', 'Scissors'].forEach(function (move, choice) {
    $('play' + move).addEventListener('click', function () { deskAction({ action: 'play', choice: choice }); });
  });
  $('deskDice').addEventListener('click', function () {
    deskAction({ action: 'open', page: 'dice', sides: Number($('deskSides').value) });
  });
  ['Next', 'Select', 'Back', 'Roll', 'Close'].forEach(function (action) {
    $('desk' + action).addEventListener('click', function () { deskAction({ action: action.toLowerCase() }); });
  });

  // ---------- focus timer card ----------
  function updateTimerCard() {
    var d = statusData;
    if (!d || !d.timer) return;
    var tm = d.timer;
    var rem = timerRemainingMs(d);

    setText('tmBig', fmtMs(rem));
    var sub = (tm.kind === 'pomodoro' ? 'Pomodoro' : 'Countdown timer') + ' - ' + tm.phaseLabel;
    if (tm.kind === 'pomodoro') sub += ' - round ' + tm.round + '/' + tm.rounds + ' (completed ' + tm.completedWork + ')';
    sub += ' - next ' + tm.nextPhaseLabel + ' ' + fmtMs(tm.nextMs);
    if (tm.status === 'paused') sub += ' - PAUSED';
    else if (tm.status === 'idle') sub += ' - ready';
    setText('tmSub', sub);

    setText('tmPhase', tm.phaseLabel + (tm.kind === 'pomodoro' ? ' ' + tm.round + '/' + tm.rounds : ''));
    var stTxt = tm.status;
    if (tm.alarmRinging) stTxt = 'alarm ringing' + (tm.alarmSnoozed ? ' (snoozed)' : '');
    else if (tm.focusRinging) stTxt = 'ringing';
    setText('tmStatus', stTxt);

    var frac = tm.totalMs > 0 ? Math.max(0, Math.min(1, (tm.totalMs - rem) / tm.totalMs)) : 0;
    $('tmProgress').style.width = (frac * 100).toFixed(1) + '%';
    $('tmProgressWrap').className = 'timer-progress' + ((tm.alarmRinging || tm.focusRinging) ? ' ring'
      : ((tm.phase === 'short_break' || tm.phase === 'long_break') ? ' break' : ''));

    // ring banner
    var banner = $('tmRingBanner');
    if (tm.alarmRinging) {
      banner.className = 'ring-banner show';
      setText('tmRingText', (tm.alarmSnoozed ? 'SNOOZE ALARM ' : 'ALARM ') + (tm.alarmTime || '') +
        (tm.alarmLabel ? (' "' + tm.alarmLabel + '"') : '') + ' - ringing, ' + tm.ringSecLeft + ' s left');
      $('tmRingSnooze').style.display = '';
    } else if (tm.focusRinging) {
      banner.className = 'ring-banner show';
      var what = tm.phase === 'work' ? 'Focus session complete' : (tm.phase === 'timer' ? 'Timer complete' : 'Break complete');
      setText('tmRingText', what + ' - next ' + tm.nextPhaseLabel + ' ' + fmtMs(tm.nextMs) + ' ready (' + tm.ringSecLeft + ' s left)');
      $('tmRingSnooze').style.display = 'none';
    } else {
      banner.className = 'ring-banner';
    }

    // buttons
    var tog = 'Start ' + (tm.kind === 'timer' ? 'timer' : 'Pomodoro');
    if (tm.alarmRinging || tm.focusRinging) tog = 'Dismiss ring';
    else if (tm.status === 'running') tog = 'Pause';
    else if (tm.status === 'paused') tog = 'Resume';
    $('tmToggle').textContent = tog;
    $('tmSkip').disabled = !(tm.kind === 'pomodoro' && tm.status !== 'idle' && !tm.focusRinging && !tm.alarmRinging);
    $('tmReset').disabled = (tm.status === 'idle' && !tm.focusRinging && !tm.alarmRinging);
    $('tmHide').disabled = !!(tm.focusRinging || tm.alarmRinging);

    // config inputs: never overwrite a field the user is editing
    if (!cfgDirty) {
      var sync = function (id, v) { var el = $(id); if (el && document.activeElement !== el) el.value = v; };
      sync('cfgWork', tm.workMin);
      sync('cfgShort', tm.shortBreakMin);
      sync('cfgLong', tm.longBreakMin);
      sync('cfgRounds', tm.rounds);
      sync('cfgTimer', tm.timerMin);
    }

    // status tile
    var tile = fmtMs(rem) + ' ' + tm.phaseLabel + ' - ' + tm.status;
    if (tm.alarmRinging) tile = 'ALARM ' + (tm.alarmTime || '') + (tm.alarmLabel ? (' "' + tm.alarmLabel + '"') : '') + ' - ringing';
    else if (tm.focusRinging) tile = 'RINGING - ' + tm.phaseLabel + ' done, next ' + tm.nextPhaseLabel;
    setText('stTimer', tile);
    $('barTimer').style.width = (frac * 100).toFixed(1) + '%';

    // highlight the ringing alarm in the list
    var key = tm.alarmRinging ? ('ring:' + tm.alarmId + ':' + (tm.alarmSnoozed ? 1 : 0)) : 'idle';
    if (key !== lastAlarmUiKey) {
      lastAlarmUiKey = key;
      if (alarmsLoaded) renderAlarms();
    }
  }

  function timerAction(body) {
    return act(function () { return post('/api/timer', body); }, function (r) { return r.message || 'Timer updated'; });
  }

  // ---------- daily alarms ----------
  function renderAlarms() {
    var box = $('alarmList');
    while (box.firstChild) box.removeChild(box.firstChild);
    if (!alarms.length) {
      var e = document.createElement('div'); e.className = 'empty';
      e.textContent = 'No alarms yet. Press New alarm to add one (up to 4).';
      box.appendChild(e); return;
    }
    var tm = (statusData && statusData.timer) ? statusData.timer : {};
    alarms.forEach(function (a) {
      var item = document.createElement('div');
      item.className = 'alarm-item' + (a.enabled ? '' : ' off') +
        ((tm.alarmRinging && tm.alarmId === a.id) ? ' ringing' : '');
      var timeEl = document.createElement('div'); timeEl.className = 'al-time'; timeEl.textContent = a.time;
      var meta = document.createElement('div'); meta.className = 'al-meta';
      var lbl = document.createElement('div'); lbl.className = 'al-label'; lbl.textContent = a.label || 'Alarm';
      var days = document.createElement('div'); days.className = 'al-days';
      days.textContent = '#' + a.id + ' - ' + a.days + (a.enabled ? '' : ' - off');
      meta.appendChild(lbl); meta.appendChild(days);
      var btns = document.createElement('div'); btns.className = 'al-btns';
      function mkBtn(text, cls, fn) {
        var b = document.createElement('button'); b.type = 'button'; b.textContent = text; if (cls) b.className = cls;
        b.addEventListener('click', fn); btns.appendChild(b);
      }
      mkBtn(a.enabled ? 'On' : 'Off', a.enabled ? '' : 'warm', function () {
        act(function () { return post('/api/alarms/toggle', { id: a.id, enabled: !a.enabled }); },
          function (r) { return r.message; }).then(function (r) { if (r) loadAlarms(); });
      });
      mkBtn('Edit', '', function () { openAlarmForm(a); });
      mkBtn('Test', 'warm', function () {
        act(function () { return post('/api/alarms/test', { id: a.id }); }, function (r) { return r.message; });
      });
      mkBtn('Delete', 'danger', function () {
        if (!window.confirm('Delete alarm #' + a.id + ' (' + a.time + ')?')) return;
        act(function () { return post('/api/alarms/delete', { id: a.id }); }, function (r) { return r.message; }).then(function (r) {
          if (!r) return;
          if (alarmFormOpen && $('alarmId').value === String(a.id)) closeAlarmForm();
          loadAlarms();
        });
      });
      item.appendChild(timeEl); item.appendChild(meta); item.appendChild(btns);
      box.appendChild(item);
    });
  }

  function loadAlarms() {
    return api('/api/alarms').then(function (d) {
      alarms = d.alarms || [];
      alarmsLoaded = true;
      renderAlarms();
    }).catch(function () {
      alarmsLoaded = false;
      var box = $('alarmList');
      while (box.firstChild) box.removeChild(box.firstChild);
      var e = document.createElement('div'); e.className = 'empty'; e.textContent = 'Alarm list unavailable.';
      box.appendChild(e);
    });
  }

  function setAlarmDays(mask) {
    var boxes = document.querySelectorAll('#alarmDays input[type="checkbox"]');
    for (var i = 0; i < boxes.length; i++) {
      var day = parseInt(boxes[i].dataset.day, 10);
      boxes[i].checked = !!(mask & (1 << day));
    }
  }
  function getAlarmDays() {
    var boxes = document.querySelectorAll('#alarmDays input[type="checkbox"]');
    var mask = 0;
    for (var i = 0; i < boxes.length; i++) {
      if (boxes[i].checked) mask |= (1 << parseInt(boxes[i].dataset.day, 10));
    }
    return mask;
  }
  function openAlarmForm(a) {
    if (!a && alarms.length >= 4) {
      showToast('All 4 alarm slots are in use - delete one first.', 'err');
      return;
    }
    alarmFormOpen = true;
    $('alarmForm').style.display = '';
    $('alarmId').value = a ? String(a.id) : '0';
    $('alarmFormTitle').textContent = a ? ('Edit alarm #' + a.id) : 'New alarm';
    $('alarmTime').value = a ? a.time : '07:00';
    $('alarmLabel').value = a ? (a.label || '') : '';
    setAlarmDays(a ? a.daysMask : 0x7F);
    if ($('alarmForm').scrollIntoView) $('alarmForm').scrollIntoView({ block: 'nearest' });
    $('alarmTime').focus();
  }
  function closeAlarmForm() {
    alarmFormOpen = false;
    $('alarmForm').style.display = 'none';
    $('alarmId').value = '0';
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

  // ---------- focus timer & alarm wiring ----------
  $('tmStartPomo').addEventListener('click', function () { timerAction({ action: 'start', mode: 'pomodoro' }); });
  $('tmStartTimer').addEventListener('click', function () {
    var raw = $('cfgTimer').value.trim();
    var body = { action: 'start', mode: 'timer' };
    if (raw !== '') {
      var m = Number(raw);
      if (!isFinite(m) || Math.floor(m) !== m || m < 1 || m > 180) {
        showToast('Timer minutes must be an integer 1-180', 'err');
        return;
      }
      body.minutes = m;
    }
    timerAction(body);
  });
  $('tmToggle').addEventListener('click', function () {
    if (!statusData || !statusData.timer) return;
    if (statusData.timer.alarmRinging || statusData.timer.focusRinging) { timerAction({ action: 'dismiss' }); return; }
    timerAction({ action: 'toggle' });
  });
  $('tmSkip').addEventListener('click', function () { timerAction({ action: 'skip' }); });
  $('tmReset').addEventListener('click', function () { timerAction({ action: 'reset' }); });
  $('tmShow').addEventListener('click', function () { timerAction({ action: 'show' }); });
  $('tmHide').addEventListener('click', function () { timerAction({ action: 'hide' }); });
  $('tmRingDismiss').addEventListener('click', function () { timerAction({ action: 'dismiss' }); });
  $('tmRingSnooze').addEventListener('click', function () { timerAction({ action: 'snooze' }); });

  $('cfgWork').addEventListener('input', function () { cfgDirty = true; });
  $('cfgShort').addEventListener('input', function () { cfgDirty = true; });
  $('cfgLong').addEventListener('input', function () { cfgDirty = true; });
  $('cfgRounds').addEventListener('input', function () { cfgDirty = true; });
  $('cfgTimer').addEventListener('input', function () { cfgDirty = true; });
  $('cfgSave').addEventListener('click', function () {
    var body = { action: 'config' };
    var fields = [
      ['cfgWork', 'workMin', 1, 180],
      ['cfgShort', 'shortBreakMin', 1, 60],
      ['cfgLong', 'longBreakMin', 1, 120],
      ['cfgRounds', 'rounds', 1, 12],
      ['cfgTimer', 'timerMin', 1, 180]
    ];
    for (var i = 0; i < fields.length; i++) {
      var raw = $(fields[i][0]).value.trim();
      var v = Number(raw);
      if (raw === '' || !isFinite(v) || Math.floor(v) !== v || v < fields[i][2] || v > fields[i][3]) {
        showToast(fields[i][1] + ' must be an integer ' + fields[i][2] + '-' + fields[i][3], 'err');
        return;
      }
      body[fields[i][1]] = v;
    }
    cfgDirty = false;
    act(function () { return post('/api/timer', body); }, function (r) { return r.message || 'Settings saved'; })
      .then(function (r) { if (r) refreshStatus(); });
  });

  $('alarmNewBtn').addEventListener('click', function () { openAlarmForm(null); });
  $('alarmCancel').addEventListener('click', closeAlarmForm);
  $('alarmForm').addEventListener('click', function (ev) {
    var b = ev.target.closest ? ev.target.closest('button[data-alarm-days]') : null;
    if (!b) return;
    var preset = b.dataset.alarmDays;
    setAlarmDays(preset === 'weekdays' ? 0x3E : (preset === 'weekends' ? 0x41 : 0x7F));
  });
  $('alarmForm').addEventListener('submit', function (ev) {
    ev.preventDefault();
    var t = $('alarmTime').value.trim();
    var parts = t.split(':');
    var hh = parseInt(parts[0], 10), mm = parseInt(parts[1], 10);
    if (parts.length !== 2 || !isFinite(hh) || !isFinite(mm) || hh < 0 || hh > 23 || mm < 0 || mm > 59) {
      showToast('Enter a valid time (HH:MM)', 'err');
      return;
    }
    var mask = getAlarmDays();
    if (mask === 0) { showToast('Pick at least one day (or press Every day)', 'err'); return; }
    var id = parseInt($('alarmId').value, 10) || 0;
    var body = { hour: hh, minute: mm, daysMask: mask, label: $('alarmLabel').value, enabled: true };
    if (id > 0) {
      body.id = id;
      for (var i = 0; i < alarms.length; i++) if (alarms[i].id === id) body.enabled = alarms[i].enabled;
    }
    post('/api/alarms', body).then(function (r) {
      showToast(r.message || 'Alarm saved', 'ok');
      closeAlarmForm();
      loadAlarms();
      refreshStatus();
    }).catch(function (e) { showToast(e.message || 'Could not save alarm', 'err'); });
  });

  // ---------- boot ----------
  switchView('home');
  loadExpressions();
  loadAlarms();
  drawPixelEditor();
  loadPixelSlots();
  refreshStatus();
  pollScanTimer();
  function pollScanTimer() {
    // refresh network list once on load if results already exist
    api('/api/wifi/scan').then(function (d) {
      if ((d.networks && d.networks.length) || d.scanning) { renderNetworks(d.networks || [], ''); if (d.scanning) pollScan(); }
    }).catch(function () {});
  }
  setInterval(function () { if (!document.hidden) refreshStatus(); }, 2000);
  // repaint the preview and tick the countdown between polls
  setInterval(function () {
    if (document.hidden || !statusData) return;
    drawOled(statusData);
    updateTimerCard();
  }, 120);
})();
</script>
</body>
</html>
)HTML";
