#include "camera_stream.h"
#include "face.h"
#include <esp_random.h>
#include <string.h>

namespace {
uint8_t nativeFrame[1024];
uint32_t owner = 0, lastFrameAt = 0;
int nibble(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  return -1;
}
}
bool cameraActive() { return owner != 0; }
uint32_t cameraStart(uint32_t now) {
  if (owner) return 0;
  do { owner = esp_random() & 0x7fffffff; } while (!owner);
  memset(nativeFrame, 0, sizeof(nativeFrame));
  lastFrameAt = now;
  return owner;
}
bool cameraFrame(uint32_t session, const char* hex, size_t length, uint32_t now) {
  if (!owner || session != owner || !hex || length != sizeof(nativeFrame) * 2) return false;
  for (size_t i = 0; i < length; ++i) if (nibble(hex[i]) < 0) return false;
  memset(nativeFrame, 0, sizeof(nativeFrame));
  for (int row = 0; row < 64; ++row) for (int block = 0; block < 16; ++block) {
    int pos = (row * 16 + block) * 2;
    int bits = (nibble(hex[pos]) << 4) | nibble(hex[pos + 1]);
    for (int bit = 0; bit < 8; ++bit) if (bits & (0x80 >> bit))
      nativeFrame[(row / 8) * 128 + block * 8 + bit] |= 1u << (row % 8);
  }
  lastFrameAt = now;
  return true;
}
bool cameraStop(uint32_t session) {
  if (!owner || session != owner) return false;
  cameraClear(); return true;
}
bool cameraExpired(uint32_t now) { return owner && (uint32_t)(now - lastFrameAt) >= 8000UL; }
void cameraClear() { owner = 0; }
void cameraRender() {
  memcpy(oled.getBufferPtr(), nativeFrame, sizeof(nativeFrame));
  oled.sendBuffer();
}
