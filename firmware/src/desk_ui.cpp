#include "desk_ui.h"
#include "pixel_canvas.h"
#include "focus.h"
#include "face.h"
#include <esp_random.h>
#include <string.h>

namespace {
enum Page { HOME, TIMER, DURATION, CUSTOM, CANVASES, ART, COIN, DICE, SIDES };
Page page = HOME;
int indexNow = 0, sides = 6, value = 0, artId = 0, minutes = 10;
unsigned long rolledAt = 0;
const char* homeItems[] = { "Timer", "Canvas & photos", "Coin flip", "Dice", "Face" };
const char* timerItems[] = { "Set timer", "Pause / resume", "Reset timer", "Pomodoro", "View timer" };
const int durations[] = { 1, 5, 10, 15, 25, 30, 45, 60, 90, 120, 180, 0 };
const int dieSides[] = { 4, 6, 8, 10, 12, 20, 100 };
char label[32];
uint32_t rollBelow(uint32_t n) {
  uint32_t x, limit = UINT32_MAX - (UINT32_MAX % n);
  do { x = esp_random(); } while (x >= limit);
  return x % n;
}
void go(Page p) { page = p; indexNow = 0; }
int artAt(int index) {
  int id = 0;
  for (int i = 0; i <= index; ++i) { id = canvasNextSlot(id, 1); if (!id) break; }
  return id;
}
}

void deskOpen(const char* target) {
  if (!strcmp(target, "timer")) go(TIMER);
  else if (!strcmp(target, "canvas")) go(CANVASES);
  else if (!strcmp(target, "coin")) { go(COIN); deskRoll(); }
  else if (!strcmp(target, "dice")) { go(DICE); deskRoll(); }
  else go(HOME);
}
const char* deskPage() {
  const char* names[] = { "home", "timer", "duration", "custom", "canvases", "art", "coin", "dice", "sides" };
  return names[page];
}
int deskIndex() { return indexNow; }
int deskSides() { return sides; }
int deskValue() { return value; }
int deskCanvasId() { return artId; }
int deskMinutes() { return minutes; }
int deskCount() {
  switch (page) {
    case HOME: return 5;
    case TIMER: return 5;
    case DURATION: return sizeof(durations)/sizeof(durations[0]);
    case SIDES: return sizeof(dieSides)/sizeof(dieSides[0]);
    case CANVASES: {
      int n = 0; for (int i = 1; i <= CANVAS_SLOTS; ++i) if (canvasSlot(i)) ++n;
      return n;
    }
    default: return 0;
  }
}
const char* deskItem(int i) {
  if (i < 0 || i >= deskCount()) return "";
  switch (page) {
    case HOME: return homeItems[i];
    case TIMER: return timerItems[i];
    case DURATION:
      if (!durations[i]) return "Custom minutes";
      snprintf(label, sizeof(label), "%d min", durations[i]); return label;
    case SIDES: snprintf(label, sizeof(label), "D%d", dieSides[i]); return label;
    case CANVASES: {
      int id = artAt(i); const CanvasArt* a = canvasSlot(id);
      if (!a) return "";
      snprintf(label, sizeof(label), "%d %s", id, a->name); return label;
    }
    default: return "";
  }
}
void deskRoll() {
  if (page == COIN) value = 1 + rollBelow(2);
  else if (page == DICE) value = 1 + rollBelow(sides);
  else return;
  rolledAt = millis();
}
bool deskSetSides(int n) {
  for (int s : dieSides) if (s == n) { sides = n; return true; }
  return false;
}
void deskNext() {
  int count = deskCount();
  if (count) indexNow = (indexNow + 1) % count;
  else if (page == CUSTOM) minutes = minutes % 180 + 1;
  else if (page == COIN || page == DICE) deskRoll();
  else if (page == ART) {
    int next = canvasNextSlot(artId, 1);
    if (next && canvasLoad(next)) artId = next;
  }
}
DeskResult deskSelect() {
  unsigned long now = millis();
  switch (page) {
    case HOME:
      if (indexNow == 0) go(TIMER);
      else if (indexNow == 1) go(CANVASES);
      else if (indexNow == 2) { go(COIN); deskRoll(); }
      else if (indexNow == 3) go(SIDES);
      else return DESK_EXIT;
      break;
    case TIMER:
      if (indexNow == 0) go(DURATION);
      else if (indexNow == 1) { focusToggle(now); return DESK_SHOW_TIMER; }
      else if (indexNow == 2) { focusReset(now); go(TIMER); }
      else if (indexNow == 3) { if (focusStart(FOCUS_KIND_POMODORO, 0, now)) return DESK_SHOW_TIMER; }
      else return DESK_SHOW_TIMER;
      break;
    case DURATION:
      if (!durations[indexNow]) { minutes = focusSettings().timerMin; go(CUSTOM); }
      else if (focusStart(FOCUS_KIND_TIMER, durations[indexNow], now)) return DESK_SHOW_TIMER;
      break;
    case CUSTOM:
      if (focusStart(FOCUS_KIND_TIMER, minutes, now)) return DESK_SHOW_TIMER;
      break;
    case CANVASES:
      if (deskCount()) { int id = artAt(indexNow); if (canvasLoad(id)) { artId = id; go(ART); } }
      break;
    case ART: go(CANVASES); break;
    case SIDES: sides = dieSides[indexNow]; go(DICE); deskRoll(); break;
    case COIN: case DICE: deskRoll(); break;
  }
  return DESK_STAY;
}
DeskResult deskBack() {
  switch (page) {
    case HOME: return DESK_EXIT;
    case TIMER: case CANVASES: case COIN: case SIDES: go(HOME); break;
    case DURATION: go(TIMER); break;
    case CUSTOM: go(DURATION); break;
    case ART: go(CANVASES); break;
    case DICE: go(SIDES); break;
  }
  return DESK_STAY;
}
void deskRender(unsigned long now) {
  if (page == ART) { canvasRender(); return; }
  oled.clearBuffer();
  oled.setFont(u8g2_font_5x8_tf);
  if (page == COIN || page == DICE) {
    oled.drawStr(2, 8, page == COIN ? "COIN FLIP" : "DICE ROLL");
    bool rolling = (unsigned long)(now - rolledAt) < 650;
    int frame = rolling ? ((now - rolledAt) / 90) : 8;
    if (page == COIN) {
      int radius = rolling ? (5 + (frame % 4) * 5) : 21;
      oled.drawEllipse(64, 31, radius, 19);
      oled.drawEllipse(64, 31, radius > 3 ? radius - 3 : 1, 16);
      if (!rolling) oled.drawStr(52, 34, value == 1 ? "HEADS" : "TAILS");
    } else {
      oled.drawRFrame(43, 11, 42, 36, 5);
      char result[12]; snprintf(result, sizeof(result), "%d", rolling ? 1 + frame % sides : value);
      oled.setFont(u8g2_font_10x20_tf);
      oled.drawStr(64 - oled.getStrWidth(result)/2, 37, result);
      oled.setFont(u8g2_font_5x8_tf);
      char die[12]; snprintf(die, sizeof(die), "D%d", sides); oled.drawStr(94, 31, die);
    }
    oled.drawStr(2, 62, "Tap: roll  Hold: back");
  } else if (page == CUSTOM) {
    oled.drawStr(2, 8, "CUSTOM TIMER");
    char buf[24]; snprintf(buf, sizeof(buf), "%d min", minutes);
    oled.setFont(u8g2_font_10x20_tf); oled.drawStr(64 - oled.getStrWidth(buf)/2, 34, buf);
    oled.setFont(u8g2_font_5x8_tf);
    oled.drawStr(2, 52, "Tap +1  Double: start");
    oled.drawStr(2, 62, "Hold: back");
  } else {
    const char* title = page == HOME ? "POCKET TOOLS" : page == TIMER ? "TIMER" :
      page == DURATION ? "CHOOSE DURATION" : page == CANVASES ? "SAVED CANVASES" : "CHOOSE DICE";
    oled.drawStr(2, 8, title);
    oled.drawHLine(0, 10, 128);
    int n = deskCount();
    if (!n) oled.drawStr(8, 30, "No saved drawings yet");
    else {
      for (int row = 0; row < 3; ++row) {
        int item = (indexNow + row) % n;
        if (row >= n) break;
        int y = 13 + row * 12;
        if (!row) { oled.drawBox(0, y, 128, 11); oled.setDrawColor(0); }
        oled.drawStr(4, y + 9, deskItem(item));
        oled.setDrawColor(1);
      }
    }
    oled.drawStr(2, 62, "Tap:next  2x:OK  Hold:back");
  }
  oled.sendBuffer();
}
