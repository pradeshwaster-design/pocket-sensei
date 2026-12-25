#pragma once
#include <Arduino.h>

enum DeskResult : uint8_t { DESK_STAY, DESK_EXIT, DESK_SHOW_TIMER };
void deskOpen(const char* page = "home");
void deskNext();
DeskResult deskSelect();
DeskResult deskBack();
void deskRoll();
bool deskSetSides(int sides);
const char* deskPage();
int deskIndex();
int deskCount();
const char* deskItem(int index);
int deskSides();
int deskValue();
int deskCanvasId();
int deskMinutes();
void deskRender(unsigned long now);
