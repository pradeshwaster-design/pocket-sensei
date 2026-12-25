#include "pixel_canvas.h"
#include <Preferences.h>
#include <nvs.h>
#include <string.h>
#include "face.h"

namespace {
Preferences prefs;
bool ready = false;
CanvasArt slots[CANVAS_SLOTS];
uint8_t preview[CANVAS_PHOTO_BYTES] = {};
int previewBytes = CANVAS_BYTES;
int sourceId = 0;
// Format 1 is the original 50-byte record. Format 2 uses the same header.
constexpr int HEADER_BYTES = 1 + CANVAS_NAME_MAX + 1;
uint8_t record[HEADER_BYTES + CANVAS_PHOTO_BYTES];
constexpr int NVS_RESERVE_ENTRIES = 64;

void keyFor(int id, char* key) { snprintf(key, 6, "a%d", id); }
int hexValue(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  return -1;
}
bool decodeImage(const char* hex, uint8_t* out, int& bytes) {
  if (!hex || !out) return false;
  size_t len = strlen(hex);
  if (len != CANVAS_BYTES * 2 && len != CANVAS_PHOTO_BYTES * 2) return false;
  for (size_t i = 0; i < len; ++i) if (hexValue(hex[i]) < 0) return false;
  bytes = len / 2;
  for (int i = 0; i < bytes; ++i) out[i] = (hexValue(hex[2*i]) << 4) | hexValue(hex[2*i+1]);
  return true;
}
bool readRecord(int id, int& bytes) {
  if (!ready || id < 1 || id > CANVAS_SLOTS) return false;
  char key[6]; keyFor(id, key);
  if (!prefs.isKey(key)) return false;
  size_t len = prefs.getBytesLength(key);
  if (len != HEADER_BYTES + CANVAS_BYTES && len != sizeof(record)) return false;
  if (prefs.getBytes(key, record, len) != len) return false;
  bytes = len - HEADER_BYTES;
  return (bytes == CANVAS_BYTES && record[0] == 1) ||
         (bytes == CANVAS_PHOTO_BYTES && record[0] == 2);
}
}

bool canvasDecode(const char* hex, uint8_t* pixels) {
  if (!hex || strlen(hex) != CANVAS_BYTES * 2) return false;
  int bytes = 0;
  return decodeImage(hex, pixels, bytes);
}
void canvasEncodeImage(const uint8_t* pixels, int bytes, char* hex) {
  static const char digits[] = "0123456789abcdef";
  for (int i = 0; i < bytes; ++i) {
    hex[2*i] = digits[pixels[i] >> 4]; hex[2*i+1] = digits[pixels[i] & 15];
  }
  hex[2*bytes] = 0;
}
void canvasEncode(const uint8_t* pixels, char* hex) { canvasEncodeImage(pixels, CANVAS_BYTES, hex); }
int canvasFreeEntries() {
  nvs_stats_t stats = {};
  return nvs_get_stats(nullptr, &stats) == ESP_OK ? (int)stats.free_entries : 0;
}
void canvasBegin() {
  ready = prefs.begin("sensei-canvas", false);
  for (int id = 1; id <= CANVAS_SLOTS; ++id) {
    CanvasArt& art = slots[id - 1]; art = CanvasArt();
    int bytes = 0;
    if (!readRecord(id, bytes)) continue;
    record[HEADER_BYTES - 1] = 0;
    const char* name = (const char*)record + 1;
    bool valid = *name != 0;
    for (int j = 0; name[j]; ++j) if ((unsigned char)name[j] < 32 || (unsigned char)name[j] >= 127) valid = false;
    if (!valid) continue;
    art.used = true; art.photo = bytes == CANVAS_PHOTO_BYTES;
    memcpy(art.name, name, sizeof(art.name));
  }
}
const CanvasArt* canvasSlot(int id) {
  return id >= 1 && id <= CANVAS_SLOTS && slots[id-1].used ? &slots[id-1] : nullptr;
}
int canvasNextSlot(int id, int direction) {
  int step = direction < 0 ? -1 : 1;
  for (int n = 0; n < CANVAS_SLOTS; ++n) {
    id += step;
    if (id < 1) id = CANVAS_SLOTS;
    if (id > CANVAS_SLOTS) id = 1;
    if (canvasSlot(id)) return id;
  }
  return 0;
}
int canvasImageBytes() { return previewBytes; }
const uint8_t* canvasPixels() { return preview; }
int canvasSource() { return sourceId; }
bool canvasPreview(const char* hex) {
  int bytes = 0;
  if (!decodeImage(hex, preview, bytes)) return false;
  previewBytes = bytes; sourceId = 0;
  return true;
}
bool canvasReadHex(int id, char* hex, size_t size) {
  int bytes = 0;
  if (!canvasSlot(id) || !readRecord(id, bytes) || size < (size_t)bytes * 2 + 1) return false;
  canvasEncodeImage(record + HEADER_BYTES, bytes, hex);
  return true;
}
bool canvasLoad(int id) {
  int bytes = 0;
  if (!canvasSlot(id) || !readRecord(id, bytes)) return false;
  memcpy(preview, record + HEADER_BYTES, bytes);
  previewBytes = bytes; sourceId = id;
  return true;
}
bool canvasSave(int id, const char* name, const char* hex) {
  if (!ready || id < 1 || id > CANVAS_SLOTS || !name) return false;
  size_t n = strlen(name);
  if (!n || n > CANVAS_NAME_MAX) return false;
  for (size_t i = 0; i < n; ++i) if ((unsigned char)name[i] < 32 || (unsigned char)name[i] >= 127) return false;
  int bytes = 0;
  if (!decodeImage(hex, record + HEADER_BYTES, bytes)) return false;
  // A blob update needs room for the new value before the old one is reclaimed.
  int entries = (HEADER_BYTES + bytes + 31) / 32 + 4;
  if (canvasFreeEntries() < entries + NVS_RESERVE_ENTRIES) return false;
  record[0] = bytes == CANVAS_BYTES ? 1 : 2;
  memset(record + 1, 0, CANVAS_NAME_MAX + 1);
  memcpy(record + 1, name, n);
  char key[6]; keyFor(id, key);
  if (prefs.putBytes(key, record, HEADER_BYTES + bytes) != (size_t)(HEADER_BYTES + bytes)) return false;
  CanvasArt& art = slots[id-1]; art.used = true; art.photo = bytes == CANVAS_PHOTO_BYTES;
  memcpy(art.name, record + 1, sizeof(art.name));
  if (sourceId == id) sourceId = 0;
  return true;
}
bool canvasDelete(int id) {
  if (!ready || !canvasSlot(id)) return false;
  char key[6]; keyFor(id, key);
  if (!prefs.remove(key)) return false;
  slots[id-1] = CanvasArt();
  if (sourceId == id) sourceId = 0;
  return true;
}
void canvasDraw() {
  oled.clearBuffer();
  if (previewBytes == CANVAS_PHOTO_BYTES) {
    for (int y = 0; y < 64; ++y) for (int x = 0; x < 128; ++x)
      if (preview[y * 16 + x / 8] & (0x80 >> (x % 8))) oled.drawPixel(x, y);
  } else {
    for (int y = 0; y < 16; ++y) for (int x = 0; x < 16; ++x)
      if (preview[y * 2 + x / 8] & (0x80 >> (x % 8))) oled.drawBox(32 + x*4, y*4, 4, 4);
  }
}
void canvasRender() { canvasDraw(); oled.sendBuffer(); }
