# Pocket Tools and navigation

## Open and move around

From the face, double-tap and immediately hold the third touch for two
seconds. Release when the menu prompt appears. Holding for ten seconds still
puts the device to sleep. Normal face taps, petting, anger and soothing remain
available when the face is active.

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
- **Settings** opens the touch guide, toggles hints and sets slideshow speed.

Alarms and timer rings take priority. The slideshow keeps the display awake
while it is playing. Other screens follow the normal inactivity sleep policy.
The existing timer screen keeps its own touch controls.

## Dashboard

Home contains the live preview and quick actions. Tools contains timers,
alarms and games. Gallery contains saved thumbnails, favorites, slideshow,
the drawing editor and photo upload. Companion contains expressions and
touch simulation. Settings contains the companion name, hints, slideshow
speed and Wi-Fi controls. Return to face is available from every tab.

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

## Verification

Run the dashboard tests from the repository root.

    node --test tools/test_pixel_dashboard.cjs tools/test_focus_dashboard.cjs

EspHub reported a successful v0.7.0 installation and the device came online
with that version. Both firmware builds and 16 dashboard tests passed.

On hardware, check the first-use guide, menu entry and sleep hold, then try
each tool and return to the face. Save a favorite, reboot and check it again.
Test slideshow timing and timer confirmation with a running countdown.
Physical touch timing depends on the pad and should be checked on the device.
