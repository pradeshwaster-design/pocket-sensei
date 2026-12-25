cmake_minimum_required(VERSION 3.16)

include($ENV{IDF_PATH}/tools/cmake/project.cmake)

# Match the PlatformIO Arduino build: the Arduino `Serial` symbol is the native
# USB Serial/JTAG CDC port (HWCDC) and no TinyUSB stack is used.
idf_build_set_property(COMPILE_OPTIONS "-DARDUINO_USB_MODE=1;-DARDUINO_USB_CDC_ON_BOOT=1" APPEND)

project(pocket-sensei-esphub)
