# Pocket Tools and navigation

## Open and move around

Tap the face once and wait for the clock screen. Hold the touch pad for one
second to open tools. The clock screen shows the shortcut and a progress bar
while holding. Release to use the menu. Normal face taps, petting, anger and
soothing remain available when the face is active.

The double-tap and hold shortcut also works. Release after the two-second
menu prompt, or keep holding for ten seconds to put the device to sleep.

The first menu visit opens a short touch guide. Double-tap or hold to close
it. The guide can be opened again from Settings or the dashboard.

Inside tools, tap to move to the next option, double-tap to select and hold
to go back. Lists wrap around. The home carousel remembers the last tool
selected. Choose Face or hold from the home carousel to return to the face.
Menu hints can be switched off in Settings.

## Tools

- **Timer** offers 5, 10, 15, 25, 45, 60, 90, 120 and 180 minute presets.
  The last countdown duration is selected when available. Custom minutes
  increases by one per tap. Double-tap to start. Replacing an active timer
  or resetting it asks for confirmation, with Cancel selected first.
- **Gallery** lists saved images, favorites and a slideshow. Select an image
  to open it. Tap to see the next image, double-tap to toggle its favorite
  and hold to return. Slideshow advances automatically at the selected speed.
  Images remain full-screen after the brief name label disappears.
- **Coin flip** starts with a flip. Tap to flip again and hold to go back.
- **Dice** lets you select D4, D6, D8, D10, D12, D20 or D100. Tap to roll
  again and hold to return to the dice sizes.
- **Rock paper scissors** lets you select your move. Sensei chooses a move
  randomly and shows both moves and the result. Tap to play again and hold
  to return to the menu. The dashboard has direct move buttons.
- **Reminders** lists Water, Break and Study. Select one to turn it on or off
  and set its interval. Choose a preset or custom 1–180 minutes. For custom
  minutes, tap to increase and double-tap to save.
- **Settings** opens the touch guide and setup portal, toggles hints and sets
  slideshow speed. Brightness offers 25%, 50%, 75% and 100% levels. Setup
  portal shows the WiFi name and browser address.
  Tap for the close option, double-tap to close, or hold to return to Settings.

## Setup portal

On the device, select Settings, then Setup portal. Join the displayed WiFi
from your phone and open the displayed address in its browser. The usual
address is `http://192.168.4.1/`. Choose your home WiFi in the form.
The dashboard Settings tab also has an Open setup portal button and shows
the current WiFi name and address.

Alarms and timer rings take priority. The slideshow keeps the display awake
while it is playing. Other screens follow the normal inactivity sleep policy.
The existing timer screen keeps its own touch controls.

## Quick reminders

Reminders repeat at the selected interval while the device is powered.
They can wake the display from sleep or night mode. A reminder waits while
a tool screen or timer ring is active. Tap to dismiss, or hold to snooze for
five minutes. An unattended reminder closes after 30 seconds. After a reboot,
each enabled reminder starts a fresh interval. These reminders use elapsed
time and do not require a clock or WiFi connection.

## Dashboard

Home contains the live preview and quick actions. Tools contains timers,
alarms and games. Gallery contains saved thumbnails, favorites, slideshow,
the drawing editor and photo upload. Companion contains expressions and
touch simulation. Settings contains the companion name, hints, slideshow
speed and Wi-Fi controls. Return to face is available from every tab.
Settings also saves OLED brightness. Tools includes direct game moves and
independent reminder controls.

The name, hints, slideshow speed, favorites, last home selection and guide
completion are saved on the device. Favorite markers belong to slot numbers
and are cleared when a slot is deleted. Replacing a slot keeps its marker.

## API

GET /api/desk returns the active tools page and preferences. POST /api/desk
supports the existing open, next, select, back, roll and close actions.
Open also accepts settings and help. The new actions are face, slideshow, stop,
favorite with an id and boolean favorite, and settings with any combination
of name, slideSeconds and hints. Names use 1–16 printable ASCII characters.
Slide speed is 3, 5, 10 or 30 seconds. Canvas slot responses include favorite.

POST /api/desk also accepts `{"action":"brightness","value":75}` and
`{"action":"play","choice":0}`. Brightness accepts 25, 50, 75 or 100.
Game choices 0, 1 and 2 represent rock, paper and scissors. Open pages
include `rps` and `reminders`.

GET /api/reminders returns the saved reminder settings. POST a JSON object
such as `{"id":"water","enabled":true,"minutes":45}` to update one reminder.
IDs are `water`, `break` and `study`, and intervals are 1–180 minutes.

## Verification

Run the dashboard tests from the repository root.

    node --test tools/test_pixel_dashboard.cjs tools/test_focus_dashboard.cjs

Both v0.9.0 firmware builds and 20 dashboard tests passed. Physical checks
for the new controls remain outstanding.

On hardware, check the first-use guide, menu entry and sleep hold, then try
each tool and return to the face. Save a favorite, reboot and check it again.
Test slideshow timing and timer confirmation with a running countdown.
Physical touch timing depends on the pad and should be checked on the device.
Check brightness after a reboot, play each game move, and set a short reminder
to verify wake, dismiss, snooze and dashboard synchronization.
