# Focus timer and daily alarms

Pocket Sensei includes a Pomodoro cycle, a countdown timer and up to four daily or weekly alarms. The same code runs in the PlatformIO and EspHub builds.

## Using the device

Start a timer from the dashboard, Pocket Tools or serial CLI. While the timer
screen is visible, tap once to start, pause or resume. Double-tap to advance
a Pomodoro phase. Triple-tap to return to the face without stopping the timer.
Hold for one second to open tools. Reset the timer from Tools or the dashboard.

When a phase ends, the OLED pulses for up to 60 seconds. Tap to dismiss it and start the next phase with another tap. Daily alarms require valid local time from NTP. Tap to dismiss an alarm or hold to snooze for five minutes. The current implementation provides visual alerts on the OLED and dashboard.

Settings and alarms are stored in NVS. Active countdowns and snoozes are held in memory and end on reboot. The OLED still follows the normal inactivity sleep policy. Touch wakes it before further gestures are processed.

## Serial commands

```text
timer status
timer start pomodoro
timer start timer 10
timer pause
timer resume
timer skip
timer show
timer hide
timer reset
timer set 25 5 15 4 10
alarm list
```

Use `help` for the alarm creation, editing and testing commands.

## Dashboard and API

The dashboard has controls for starting, pausing, skipping, resetting and showing or hiding the timer screen. It also provides duration settings and alarm editing.

- `GET /api/timer` returns the timer snapshot and settings.
- `POST /api/timer` accepts an `action` of `start`, `pause`, `resume`, `toggle`, `reset`, `skip`, `dismiss`, `snooze`, `show`, `hide` or `config`.
- Start accepts `mode` of `pomodoro` or `timer`. Countdown mode also accepts `minutes` from 1 to 180.
- Config accepts any combination of `workMin` (1–180), `shortBreakMin` (1–60), `longBreakMin` (1–120), `rounds` (1–12) and `timerMin` (1–180).
- `GET /api/alarms` lists alarms. `POST /api/alarms` creates or updates one using `hour`, `minute`, `daysMask`, optional `label`, `enabled` and an optional existing `id`. Bit 0 is Sunday and bit 6 is Saturday. The API also accepts `days` as `daily`, `weekdays`, `weekends` or comma-separated day names.
- `POST /api/alarms/toggle`, `/api/alarms/delete` and `/api/alarms/test` use an `id`. Toggle also takes `enabled`.

## Verification

Run the dashboard tests from the repository root with `node --test tools/test_focus_dashboard.cjs`. Build the PlatformIO and EspHub projects as described in the README.

For a read-only device check, run `python tools/test_focus_device.py http://pocket-sensei.local`. On a 0.4.0 device, add `--run` to exercise timer controls and a temporary disabled alarm. This changes the visible screen and briefly rings the test alarm. The script refuses to start while a timer or alarm is active and removes its own test alarm afterward.

On a device running this version, verify pause/resume, skip through a full cycle, hide/show while running, and a short countdown reaching its ring screen. Create a weekday alarm, test dismiss and snooze, then reboot and confirm that the alarm and duration settings remain saved. Check that the clock is valid before testing a scheduled alarm.
