// =====================================================
// Pocket Sensei - FocusEngine
// Pomodoro cycle + single countdown timer + daily alarms
//
// State machine and OLED drawing for the focus/timer feature. All timing is
// based on millis() (safe across the 49-day wrap) and local wall-clock hours
// for alarms. Settings and alarms are persisted in NVS; an in-progress timer
// restarts idle after reboot.
// =====================================================
#pragma once

#include <Arduino.h>
#include <string.h>

const uint8_t FOCUS_MAX_ALARMS = 4;

enum FocusKind : uint8_t {
  FOCUS_KIND_POMODORO = 0,
  FOCUS_KIND_TIMER = 1
};

enum FocusPhase : uint8_t {
  FOCUS_PHASE_WORK = 0,
  FOCUS_PHASE_SHORT_BREAK = 1,
  FOCUS_PHASE_LONG_BREAK = 2,
  FOCUS_PHASE_TIMER = 3
};

enum FocusStatus : uint8_t {
  FOCUS_IDLE = 0,
  FOCUS_RUNNING = 1,
  FOCUS_PAUSED = 2,
  FOCUS_RINGING = 3
};

struct FocusSettings {
  uint16_t workMin = 25;
  uint16_t shortBreakMin = 5;
  uint16_t longBreakMin = 15;
  uint8_t roundsBeforeLong = 4;
  uint16_t timerMin = 10;
};

struct FocusAlarm {
  bool used = false;
  bool enabled = false;
  uint8_t hour = 0;
  uint8_t minute = 0;
  uint8_t daysMask = 0x7F;   // bit 0 = Sunday ... bit 6 = Saturday
  char label[20] = "";
  uint32_t lastFiredKey = 0; // runtime only: epoch minute already fired
};

// Snapshot for /api/status, logs and OLED drawing.
struct FocusSnapshot {
  FocusKind kind = FOCUS_KIND_POMODORO;
  FocusPhase phase = FOCUS_PHASE_WORK;
  FocusStatus status = FOCUS_IDLE;
  uint32_t totalMs = 0;
  uint32_t remainingMs = 0;
  uint8_t round = 1;           // current/next work round (1-based)
  uint8_t rounds = 4;          // rounds before a long break
  uint8_t completedWork = 0;   // completed focus sessions in this cycle
  char phaseLabel[16] = "";
  FocusPhase nextPhase = FOCUS_PHASE_SHORT_BREAK;
  char nextPhaseLabel[16] = "";
  uint32_t nextTotalMs = 0;
  uint32_t ringSecLeft = 0;    // seconds left on the active ring (focus/alarm)
  bool alarmRinging = false;
  bool alarmSnoozed = false;
  int8_t alarmId = -1;         // 0..FOCUS_MAX_ALARMS-1, or -1
  char alarmLabel[24] = "";
  char alarmTime[8] = "";
};

// ----- lifecycle -----
void focusBegin();
const FocusSettings& focusSettings();

// ----- timer control (all return false only for an invalid state change) -----
bool focusStart(FocusKind kind, uint16_t timerMinutes, unsigned long now);
bool focusPause(unsigned long now);
bool focusResume(unsigned long now);
bool focusToggle(unsigned long now);       // running <-> paused; idle -> start
bool focusSkip(unsigned long now);         // Pomodoro only: jump to next phase (paused)
void focusReset(unsigned long now);        // stop + idle, full current duration

// ----- rings -----
bool focusAlarmRinging();
bool focusRingActive();                    // focus phase finished, waiting for dismiss
bool focusDismissAlarm(unsigned long now);
bool focusSnoozeAlarm(unsigned long now);  // 5-minute snooze; false when no alarm rings
bool focusDismissFocusRing(unsigned long now);
bool focusDismissActiveRing(unsigned long now, bool* wasAlarm = nullptr);
bool focusIsActive();                      // running, paused or focus-ringing

// ----- clock tick: run phases, ring timeouts, snooze and daily alarms -----
void focusTick(unsigned long now, bool timeValid, uint32_t epoch,
               int hour, int minute, int wday);

// ----- snapshot / helpers -----
void focusSnapshot(unsigned long now, FocusSnapshot& out);
const char* focusStatusName(FocusStatus s);
const char* focusKindName(FocusKind k);
const char* focusPhaseName(FocusPhase p);
void focusFormatMs(uint32_t ms, char* out, size_t n);
void focusFormatAlarmTime(const FocusAlarm& a, char* out, size_t n);
void focusFormatDays(uint8_t mask, char* out, size_t n);
bool focusParseDays(const char* text, uint8_t& mask);

// ----- settings / alarms -----
// Any value < 0 means "leave unchanged"; returns false with err set on bad range.
bool focusUpdateConfig(int workMin, int shortBreakMin, int longBreakMin,
                       int rounds, int timerMin, char* err, size_t errN);

const FocusAlarm* focusAlarms();
int focusAlarmCount();
int focusAlarmUpsert(int id, uint8_t hour, uint8_t minute, uint8_t daysMask,
                     const char* label, bool enabled, char* err, size_t errN);
bool focusAlarmDelete(int id);
bool focusAlarmSetEnabled(int id, bool enabled);
bool focusAlarmTest(int id, unsigned long now);

// ----- OLED drawing -----
// Draws the alarm ring if one is active, otherwise the timer/focus screen.
void focusRenderScreen(unsigned long now, const char* clockText, unsigned long menuHoldMs = 0);
