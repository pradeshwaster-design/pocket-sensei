#pragma once
#include <Arduino.h>

constexpr int CANVAS_SIDE = 16;
constexpr int CANVAS_BYTES = 32;
constexpr int CANVAS_PHOTO_BYTES = 1024;  // 128 x 64, row-major, MSB first
constexpr int CANVAS_SLOTS = 128;         // logical slots, shared NVS space limits actual use
constexpr int CANVAS_NAME_MAX = 16;

struct CanvasArt {
  bool used = false;
  bool photo = false;
  char name[CANVAS_NAME_MAX + 1] = "";
};

void canvasBegin();
bool canvasDecode(const char* hex, uint8_t* pixels); // legacy 16 x 16
void canvasEncode(const uint8_t* pixels, char* hex);
void canvasEncodeImage(const uint8_t* pixels, int bytes, char* hex);
const CanvasArt* canvasSlot(int id);
int canvasNextSlot(int id, int direction);
int canvasImageBytes();
int canvasFreeEntries();
const uint8_t* canvasPixels();
int canvasSource();
bool canvasPreview(const char* hex);
bool canvasReadHex(int id, char* hex, size_t size);
bool canvasLoad(int id);
bool canvasSave(int id, const char* name, const char* hex);
bool canvasDelete(int id);
void canvasRender();
void canvasDraw();
