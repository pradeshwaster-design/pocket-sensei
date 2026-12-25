#pragma once
#include <Arduino.h>

enum DeskResult : uint8_t { DESK_STAY, DESK_EXIT, DESK_SHOW_TIMER, DESK_OPEN_PORTAL, DESK_CLOSE_PORTAL };
void deskBegin();
void deskTick(unsigned long now);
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
bool deskFavorite(int id);
bool deskSetFavorite(int id, bool favorite);
void deskForgetFavorite(int id);
bool deskStartSlideshow();
void deskStopSlideshow();
bool deskSlideshow();
const char* deskName();
int deskSlideSeconds();
bool deskHints();
bool deskUpdateSettings(const char* name, int seconds, bool hints);
void deskShowHelp();
void deskPortalView(bool active, const char* ssid, const char* ip);
void deskRender(unsigned long now);
