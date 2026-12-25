#include "reminders.h"
#include "face.h"
#include <Preferences.h>

namespace {
Preferences storage;
bool ready = false;
ReminderState states[REMINDER_COUNT] = {};
const char* names[] = { "Water", "Break", "Study" };
const char* keys[] = { "water", "break", "study" };
const uint16_t defaults[] = { 45, 60, 25 };
uint8_t pending = 0;
bool valid(int id) { return id >= 0 && id < REMINDER_COUNT; }
uint32_t period(int minutes) { return (uint32_t)minutes * 60000UL; }
}

void reminderBegin(uint32_t now) {
  ready = storage.begin("sensei-remind", false);
  pending = 0;
  for (int i = 0; i < REMINDER_COUNT; ++i) {
    char key[12];
    snprintf(key, sizeof(key), "%sMin", keys[i]);
    int minutes = ready ? storage.getUShort(key, defaults[i]) : defaults[i];
    if (minutes < 1 || minutes > REMINDER_MAX_MIN) minutes = defaults[i];
    snprintf(key, sizeof(key), "%sOn", keys[i]);
    bool enabled = ready && storage.getBool(key, false);
    states[i] = { enabled, (uint16_t)minutes, now + period(minutes) };
  }
}
const char* reminderName(int id) { return valid(id) ? names[id] : ""; }
const char* reminderKey(int id) { return valid(id) ? keys[id] : ""; }
bool reminderGet(int id, ReminderState& out) {
  if (!valid(id)) return false;
  out = states[id]; return true;
}
bool reminderSet(int id, bool enabled, int minutes, uint32_t now) {
  if (!ready || !valid(id) || minutes < 1 || minutes > REMINDER_MAX_MIN) return false;
  if (states[id].enabled == enabled && states[id].minutes == minutes) return true;
  char key[12];
  snprintf(key, sizeof(key), "%sMin", keys[id]);
  if (storage.putUShort(key, minutes) != sizeof(uint16_t)) return false;
  snprintf(key, sizeof(key), "%sOn", keys[id]);
  if (storage.putBool(key, enabled) != sizeof(bool)) return false;
  states[id] = { enabled, (uint16_t)minutes, now + period(minutes) };
  pending &= ~(1u << id);
  return true;
}
int reminderTakeDue(uint32_t now) {
  for (int i = 0; i < REMINDER_COUNT; ++i) {
    if (states[i].enabled && (int32_t)(now - states[i].due) >= 0) {
      pending |= 1u << i;
      states[i].due = now + period(states[i].minutes);
    }
  }
  for (int i = 0; i < REMINDER_COUNT; ++i) if (pending & (1u << i)) {
    pending &= ~(1u << i); return i;
  }
  return -1;
}
void reminderSnooze(int id, uint32_t now) {
  if (valid(id) && states[id].enabled) states[id].due = now + period(5);
}
void reminderRender(int id) {
  oled.clearBuffer();
  oled.setFont(u8g2_font_5x8_tf);
  oled.drawHLine(0, 11, 128);
  oled.drawStr(3, 8, "QUICK REMINDER");
  const char* text = id == 0 ? "Drink water" : id == 1 ? "Take a break" : "Study time";
  oled.setFont(u8g2_font_10x20_tf);
  oled.drawStr((128 - oled.getStrWidth(text)) / 2, 36, text);
  oled.setFont(u8g2_font_5x8_tf);
  oled.drawStr(8, 51, "Tap: done  Hold: snooze");
  oled.drawStr(34, 62, "5 min snooze");
  oled.sendBuffer();
}
