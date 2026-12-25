# u8g2 (vendored subset) for the EspHub build

Source: [olikraus/u8g2](https://github.com/olikraus/u8g2) 2.36.18, as shipped in
PlatformIO's `U8g2` library (`src/`). Licensed under BSD-2-Clause (see `LICENSE`);
the bundled fonts keep their upstream public-domain / permissive licences.

Why vendored: U8g2 is not published in the ESP-IDF component registry, and the
Arduino/PlatformIO build in `../../firmware/` gets it from PlatformIO instead.

What was changed:

- Copied the upstream `src/` layout (`U8g2lib.h/.cpp`, `U8x8lib.h/.cpp`,
  `MUIU8g2.h`, `clib/`); the wrappers include `clib/u8g2.h` / `clib/u8x8.h`
  exactly as in the upstream Arduino library.
- `clib/u8g2_fonts.c` is trimmed from ~40 MB (2000+ fonts) to the four fonts the
  firmware actually draws with: `u8g2_font_4x6_tf`, `u8g2_font_5x8_tf`,
  `u8g2_font_6x12_tf`, `u8g2_font_10x20_tf`. Font data is byte-identical.

To add a font, copy its block from the upstream `clib/u8g2_fonts.c`.
