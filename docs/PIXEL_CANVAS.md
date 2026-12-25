# Pixel Canvas and photos

The dashboard has a 16×16 drawing editor and a photo importer. Photos are center-cropped to 128×64, converted to monochrome in the browser and optionally dithered. Adjust the threshold and inspect the preview before saving. Only the converted pixels are sent to the device.

Choose a slot and a 1–16 character printable ASCII name. Save, load, show or delete the selected slot from the dashboard. The device stores the converted image in NVS, so it remains after reboot. Existing v0.5.0 drawings retain their slot numbers and format.

There are 128 logical slots shared by drawings and photos. Actual capacity depends on free NVS space. Photos use 1,024 bytes of pixel data each and drawings use 32 bytes, plus NVS overhead. The device reserves space for other settings and rejects a save when storage is low. The dashboard reports used slots and free NVS entries.

## On the device

From the face, tap once to show the clock, then double-tap to open tools.
On the timer screen, hold for one second to open tools. Double-tap the face
and hold the third touch for 6.5 seconds to sleep. If the OLED is asleep or
showing the night screen, touch once to wake it first.

In Pocket Tools, tap to move, double-tap to select and hold to go back. Choose Canvas & photos to browse saved slots. Open one with a double-tap, tap to see the next saved image and hold to return to the list. Hold again to return to tools and then to the face. An empty list can be filled from the dashboard.

See [POCKET_TOOLS.md](POCKET_TOOLS.md) for timer and game controls.

## API

GET /api/canvas returns the current preview, capacity, free entries and slot metadata. GET /api/canvas?id=3 returns the selected slot and its data.

POST /api/canvas accepts the actions preview, show, hide, save and delete. Save takes id, name and data. Show accepts an optional id. Data is 64 hexadecimal characters for a 16×16 drawing or 2,048 for a 128×64 photo. Bits run left to right, most significant bit first, then top to bottom.

Invalid input returns 400, missing slots return 404, a ring blocking display returns 409 and a failed storage write returns 507.
