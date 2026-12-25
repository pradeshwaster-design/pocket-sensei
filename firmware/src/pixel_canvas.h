#pragma once
#include <Arduino.h>
constexpr int CANVAS_SIDE = 16, CANVAS_BYTES = 32, CANVAS_SLOTS = 6, CANVAS_NAME_MAX = 16;
struct CanvasArt { bool used = false; char name[CANVAS_NAME_MAX + 1] = ""; };
void canvasBegin();
bool canvasDecode(const char* hex, uint8_t* pixels);
void canvasEncode(const uint8_t* pixels, char* hex);
const CanvasArt* canvasSlot(int id);
const uint8_t* canvasPixels();
int canvasSource();
bool canvasPreview(const char* hex);
bool canvasReadHex(int id, char* hex, size_t size);
bool canvasLoad(int id);
bool canvasSave(int id, const char* name, const char* hex);
bool canvasDelete(int id);
void canvasRender();
