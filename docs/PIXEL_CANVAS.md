# Pixel Canvas

Draw a 16x16 monochrome image in the dashboard. Use Light and Dark to paint,
and Undo, Clear or Invert to edit. Keyboard navigation is available in the editor.
Choose one of six slots and a printable ASCII name of 1–16 characters to save.
Saved drawings live in device NVS and survive reboot. Load, show or delete a
slot from the dashboard. Touch the OLED to return to the face.

## API

GET /api/canvas lists slots. GET /api/canvas?id=3 returns a drawing.
POST /api/canvas supports preview, show, hide, save and delete. Drawing data
is 64 hexadecimal characters in row-major, most-significant-bit-first order.

## Verification

Run node --test tools/test_pixel_dashboard.cjs from the repository root.
