#pragma once
#include <Arduino.h>

constexpr int REMINDER_COUNT = 3;
constexpr int REMINDER_MAX_MIN = 180;
struct ReminderState { bool enabled; uint16_t minutes; uint32_t due; };
void reminderBegin(uint32_t now);
const char* reminderName(int id);
const char* reminderKey(int id);
bool reminderGet(int id, ReminderState& out);
bool reminderSet(int id, bool enabled, int minutes, uint32_t now);
int reminderTakeDue(uint32_t now);
void reminderSnooze(int id, uint32_t now);
void reminderRender(int id);
