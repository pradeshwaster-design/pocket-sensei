# U8g2 2.36.18 (olikraus/u8g2, BSD-2-Clause) as an ESP-IDF component.
# Vendored from PlatformIO's U8g2 library; clib/u8g2_fonts.c is trimmed to the
# four fonts Pocket Sensei uses (see README.md in this directory).
file(GLOB U8G2_CLIB_SRCS "${CMAKE_CURRENT_LIST_DIR}/clib/*.c")

idf_component_register(
  SRCS "U8g2lib.cpp" "U8x8lib.cpp" ${U8G2_CLIB_SRCS}
  INCLUDE_DIRS "."
  REQUIRES espressif__arduino-esp32
)
