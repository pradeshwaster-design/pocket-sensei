// =====================================================
// Pocket Sensei - non-blocking serial output
//
// USB CDC writes (HWCDC) can block for up to ~2 s per call when the host
// stops draining the port (e.g. the serial monitor was closed while the
// firmware keeps logging). Log output is therefore queued in a ring buffer
// and fed to the USB port by a separate task, so the main loop (face,
// touch, web server) never waits on the serial port. If the host is gone
// the ring fills up and new output is dropped instead of stalling.
// =====================================================
#pragma once

#include <Arduino.h>

// Start the background writer task. Call once after Serial.begin().
void serialOutBegin();

class SerialOut {
 public:
  void print(const char* s);
  void println(const char* s = "");
  void println(const String& s);
  void printf(const char* fmt, ...) __attribute__((format(printf, 2, 3)));
  // Bounded wait until queued output has been handed to the USB port
  // (used right before a reboot). Never blocks for long.
  void flush();
};

extern SerialOut Log;
