# Pocket Tools

Open the tools from the face with a double-tap, followed immediately by a third touch held for two seconds. Release when the OLED says to open the menu. Continue holding for ten seconds to use the existing sleep gesture. Ordinary single, double and triple taps, repeated petting or anger taps, and a plain hold retain their face behavior.

## Navigation

Tap once to move to the next item. Double-tap to select. Hold and release to go back. Lists wrap around. Games use a single tap to roll or flip again. Hold to return to the previous menu.

- Timer opens a menu for setting a countdown, pausing or resuming, resetting, starting Pomodoro and viewing the timer. Set timer offers presets and Custom minutes. On the custom screen, tap to add a minute, double-tap to start and hold to go back. Starting a timer replaces the current timer.
- Canvas & photos lists saved images. Select an image and tap to advance to the next saved image. Hold to return to the list.
- Coin flip shows heads or tails. Tap to flip again.
- Dice lets you select D4, D6, D8, D10, D12, D20 or D100. Tap to roll again. Hold to return to the dice choices.

Alarm and timer rings take priority over tools. The normal OLED inactivity sleep still applies. The existing timer screen retains its tap, double-tap, triple-tap and hold controls.

The dashboard has direct tools, game and navigation buttons, along with the existing timer and alarm controls. The canvas card handles photo import, slot management and OLED preview.

## API

GET /api/desk reports the tools page, selection, dice size, result and visibility.

POST /api/desk accepts open with a page of home, timer, canvas, coin or dice. Dice also accepts sides. When tools are open, next, select, back, roll and close operate the current screen. A ringing alarm or timer returns 409.

## Verification

Run the dashboard tests from the repository root.

    node --test tools/test_pixel_dashboard.cjs tools/test_focus_dashboard.cjs

The EspHub device reported 0.6.0 online after installation. Check the entry gesture and sleep hold on the physical touch pad. Try the original face gestures, set a timer, flip a coin, roll several dice and browse a drawing and photo. Save and reboot to verify persistence, then check alarm priority.
