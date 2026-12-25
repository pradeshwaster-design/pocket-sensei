# Release history

The main branch preserves the original project commits followed by the
numbered releases below. Each release is tagged for easy checkout.

## v0.10.0 — Timer menu and camera display

- Hold the timer screen for one second to open tools. A progress bar appears
  while holding. Double-tap the clock screen to open tools from the face.
- Removed the double-tap and two-second hold menu shortcut. The 6.5-second
  sleep gesture remains available.
- Added a Camera dashboard tab with live monochrome OLED streaming, three
  image modes, mirror, invert and frame-rate controls. See [Camera](docs/CAMERA.md)
  for the localhost bridge used by browsers on HTTP device dashboards.
- Camera streaming is inspired by [QBIT](https://github.com/SeanChangX/QBIT).
- Both firmware targets built, 22 dashboard tests and two local bridge tests
  passed. Camera streaming and the timer hold still need a physical device check.

## v0.9.1 — Sleep timing and weather readability

- Sleep now starts after a 6.5-second third-touch hold following a double tap.
- Removed the one-second tools shortcut from the clock screen and restored
  the full-size weather row. Double-tap, hold for two seconds and release
  to open tools.
- The sleep countdown shows tenths of a second.
- Both firmware targets and 20 dashboard tests passed. Physical touch timing
  and weather readability still need a device check.

## v0.9.0 — Brightness, rock paper scissors and reminders

- Added four saved OLED brightness levels in device Settings and dashboard Settings.
- Added a rock-paper-scissors game with a player move, Sensei's move and a result.
- Added independent water, break and study reminders with saved intervals,
  touch controls and dashboard controls. Tap to dismiss or hold to snooze for five minutes.
- Reminders restart their interval after a reboot and wait for active tool
  screens and timer rings to finish. They can wake the sleeping display.
- Both firmware targets built and 20 dashboard tests passed. This release
  awaits a device installation and physical touch verification. v0.8.0 was
  installed and reported online for the owner's preceding test.

## v0.8.0 — Easier menu entry and setup guide

- Tap the face to open the clock, then hold for one second to open tools.
  The clock shows a hint and hold progress.
- Added Setup portal to device Settings with the WiFi name, browser address
  and a close option. Dashboard Settings shows the live address and steps.
- The original double-tap and hold shortcut and ten-second sleep remain.
- Both firmware builds and 18 dashboard tests passed. Physical touch and
  portal behavior remain to be checked after installation.

## v0.7.0 — Navigation and dashboard

- Added an icon carousel, a first-use touch guide and remembered tool selection.
- Added timer confirmation, gallery favorites, slideshow and saved preferences.
- Organized the dashboard into Home, Tools, Gallery, Companion and Settings.
- Added thumbnail browsing and quick actions. See [Pocket Tools](docs/POCKET_TOOLS.md).
- Built both firmware targets and passed 16 dashboard tests. EspHub reported
  a successful install and the device came online as 0.7.0. Physical touch
  timing, favorites persistence and slideshow behavior still need a hands-on check.

## v0.6.0 — Pocket Tools and photos

- Added touch navigation for timers, saved images, coin flips and dice.
- Added dashboard controls for the same tools and photo conversion.
- Expanded canvas addressing to 128 logical slots. Actual storage capacity
  depends on free NVS space, especially for full-screen photos.
- Kept existing face gestures and the ten-second sleep hold.
- Built both firmware targets, ran dashboard tests and installed the EspHub
  build. The device reported 0.6.0 online with 128 logical slots. Physical
  touch navigation and photo persistence still need a hands-on check.

See [Pocket Tools](docs/POCKET_TOOLS.md) and
[Pixel Canvas](docs/PIXEL_CANVAS.md).

## v0.5.0 — Pixel Canvas

- Added a 16×16 drawing editor, six saved device slots and dashboard controls
  to load, show and delete drawings.
- This release snapshot was reconstructed from the available shared source
  because the original working changes had not been committed. Its commit
  date reflects reconstruction and publication.

See [Pixel Canvas](docs/PIXEL_CANVAS.md).

## v0.4.0 — Focus timer and alarms

- Added Pomodoro and countdown timers, daily or weekly alarms, OLED controls,
  dashboard controls and serial commands.
- This release snapshot was reconstructed from the available shared source
  because the original working changes had not been committed. Its commit
  date reflects reconstruction and publication.

See [Focus timer and alarms](docs/FOCUS.md).

## v0.3.0 — EspHub

- Added the ESP-IDF EspHub build and Wi-Fi OTA workflow. The original release
  is preserved in commit `ada4d38`.

## Earlier development

The original commits retain the step-by-step history.

| Commit | Milestone |
|---|---|
| `ad8bb21` | Initial firmware, hardware models, documentation and tools |
| `34623c0`, `be3acf5` | OLED sleep verification and roadmap |
| `20ad97a` | Face engine, expressions, gestures, mood and weather |
| `a15f862`, `f8fdfe0` | Touch counting and sleep gesture fixes |
| `5aa14eb`, `51f3ef2` | Live touch reactions and sleep countdown |
| `1de62d4` | Animated boot splash |
| `35a3f1c` | Dashboard, REST API, Wi-Fi setup and background work |

## Ongoing updates

Small fixes and documentation changes are committed and pushed to the main
branch as they are completed. Numbered releases receive a tag when ready.
