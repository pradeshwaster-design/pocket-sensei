#include "pixel_canvas.h"
#include <Preferences.h>
#include <string.h>
#include "face.h"
namespace {
Preferences prefs;
bool ready = false;
CanvasArt slots[CANVAS_SLOTS];
uint8_t preview[CANVAS_BYTES] = {};
int source = 0;
struct StoredArt { uint8_t format; char name[CANVAS_NAME_MAX + 1]; uint8_t pixels[CANVAS_BYTES]; };
void keyFor(int id, char* key) { snprintf(key, 6, "a%d", id); }
int nibble(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  return -1;
}
bool readArt(int id, StoredArt& art) {
  if (!ready || id < 1 || id > CANVAS_SLOTS) return false;
  char key[6]; keyFor(id, key);
  return prefs.getBytesLength(key) == sizeof(art) &&
    prefs.getBytes(key, &art, sizeof(art)) == sizeof(art) && art.format == 1;
}
}
bool canvasDecode(const char* hex, uint8_t* pixels) {
  if (!hex || !pixels || strlen(hex) != CANVAS_BYTES * 2) return false;
  for (int i = 0; i < CANVAS_BYTES * 2; ++i) if (nibble(hex[i]) < 0) return false;
  for (int i = 0; i < CANVAS_BYTES; ++i) pixels[i] = (nibble(hex[2*i]) << 4) | nibble(hex[2*i+1]);
  return true;
}
void canvasEncode(const uint8_t* pixels, char* hex) {
  const char digits[] = "0123456789abcdef";
  for (int i = 0; i < CANVAS_BYTES; ++i) {
    hex[2*i] = digits[pixels[i] >> 4]; hex[2*i+1] = digits[pixels[i] & 15];
  }
  hex[CANVAS_BYTES * 2] = 0;
}
void canvasBegin() {
  ready = prefs.begin("sensei-canvas", false);
  for (int id = 1; id <= CANVAS_SLOTS; ++id) {
    StoredArt art = {};
    if (!readArt(id, art)) continue;
    art.name[CANVAS_NAME_MAX] = 0;
    if (!art.name[0]) continue;
    slots[id-1].used = true; memcpy(slots[id-1].name, art.name, sizeof(art.name));
  }
}
const CanvasArt* canvasSlot(int id) {
  return id >= 1 && id <= CANVAS_SLOTS && slots[id-1].used ? &slots[id-1] : nullptr;
}
const uint8_t* canvasPixels() { return preview; }
int canvasSource() { return source; }
bool canvasPreview(const char* hex) {
  if (!canvasDecode(hex, preview)) return false;
  source = 0; return true;
}
bool canvasReadHex(int id, char* hex, size_t size) {
  StoredArt art = {};
  if (!hex || size < CANVAS_BYTES * 2 + 1 || !canvasSlot(id) || !readArt(id, art)) return false;
  canvasEncode(art.pixels, hex); return true;
}
bool canvasLoad(int id) {
  StoredArt art = {};
  if (!canvasSlot(id) || !readArt(id, art)) return false;
  memcpy(preview, art.pixels, CANVAS_BYTES); source = id; return true;
}
bool canvasSave(int id, const char* name, const char* hex) {
  if (!ready || id < 1 || id > CANVAS_SLOTS || !name) return false;
  size_t len = strlen(name);
  if (!len || len > CANVAS_NAME_MAX) return false;
  for (size_t i = 0; i < len; ++i) if ((unsigned char)name[i] < 32 || (unsigned char)name[i] >= 127) return false;
  StoredArt art = {}; art.format = 1; memcpy(art.name, name, len);
  if (!canvasDecode(hex, art.pixels)) return false;
  char key[6]; keyFor(id, key);
  if (prefs.putBytes(key, &art, sizeof(art)) != sizeof(art)) return false;
  slots[id-1].used = true; memcpy(slots[id-1].name, art.name, sizeof(art.name));
  if (source == id) source = 0;
  return true;
}
bool canvasDelete(int id) {
  if (!ready || !canvasSlot(id)) return false;
  char key[6]; keyFor(id, key);
  if (!prefs.remove(key)) return false;
  slots[id-1] = CanvasArt();
  if (source == id) source = 0;
  return true;
}
void canvasRender() {
  oled.clearBuffer();
  for (int y = 0; y < 16; ++y) for (int x = 0; x < 16; ++x)
    if (preview[y*2 + x/8] & (0x80 >> (x%8))) oled.drawBox(32+x*4, y*4, 4, 4);
  oled.sendBuffer();
}
