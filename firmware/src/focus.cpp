// =====================================================
// Pocket Sensei - FocusEngine
// Pomodoro cycle + single countdown timer + daily alarms
// =====================================================
#include "focus.h"

#include <ArduinoJson.h>
#include <Preferences.h>
#include <stdio.h>

#include "face.h"
#include "serial_out.h"

// ----- tunables -----
static const unsigned long FOCUS_RING_MS   = 60000UL;   // ring screen duration
static const unsigned long FOCUS_SNOOZE_MS = 300000UL;  // alarm snooze: 5 min
static const int8_t FOCUS_ALARM_NONE   = -1;
static const int8_t FOCUS_ALARM_SNOOZE = -2;

static const int FOCUS_WORK_LO = 1, FOCUS_WORK_HI = 180;
static const int FOCUS_SHORT_LO = 1, FOCUS_SHORT_HI = 60;
static const int FOCUS_LONG_LO = 1, FOCUS_LONG_HI = 120;
static const int FOCUS_ROUNDS_LO = 1, FOCUS_ROUNDS_HI = 12;
static const int FOCUS_TIMER_LO = 1, FOCUS_TIMER_HI = 180;
static const size_t FOCUS_LABEL_MAX = 16;

struct FocusRuntime {
  FocusKind kind = FOCUS_KIND_POMODORO;
  FocusPhase phase = FOCUS_PHASE_WORK;
  FocusStatus status = FOCUS_IDLE;
  uint32_t totalMs = 25UL * 60000UL;
  uint32_t remainingMs = 25UL * 60000UL;
  uint32_t endAt = 0;
  uint32_t ringUntil = 0;
  uint8_t completedWork = 0;
};

static Preferences focusPrefs;
static bool prefReady = false;
static FocusSettings cfg;
static FocusRuntime st;
static FocusAlarm alarms[FOCUS_MAX_ALARMS];
static FocusKind lastKind = FOCUS_KIND_POMODORO;

// active alarm ring (id 0..3 = real alarm, FOCUS_ALARM_SNOOZE = snoozed ring)
static int8_t alarmRingId = FOCUS_ALARM_NONE;
static bool alarmRingSnoozed = false;
static uint32_t alarmRingUntil = 0;
static char alarmRingLabel[24] = "";
static char alarmRingTime[8] = "";

// pending snooze (fires FOCUS_SNOOZE_MS after long-press on the alarm ring)
static bool snoozeActive = false;
static uint32_t snoozeUntil = 0;
static char snoozeLabel[24] = "";
static char snoozeTime[8] = "";

// =====================================================
// Small helpers
// =====================================================
static int clampIntF(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }

static void copyText(char* dst, size_t n, const char* src) {
  if (!n) return;
  size_t i = 0;
  if (src) {
    for (; src[i] && i + 1 < n; i++) {
      unsigned char c = (unsigned char)src[i];
      dst[i] = (c >= 32 && c < 127) ? (char)c : '?';
    }
  }
  dst[i] = 0;
}

static void msStr(uint32_t ms, char* out, size_t n) {
  uint32_t sec = (ms + 999UL) / 1000UL;
  snprintf(out, n, "%02lu:%02lu", (unsigned long)(sec / 60UL), (unsigned long)(sec % 60UL));
}

void focusFormatMs(uint32_t ms, char* out, size_t n) { msStr(ms, out, n); }

static void phaseLabel(FocusPhase p, char* out, size_t n) {
  const char* s = "Timer";
  if (p == FOCUS_PHASE_WORK) s = "Focus";
  else if (p == FOCUS_PHASE_SHORT_BREAK) s = "Short break";
  else if (p == FOCUS_PHASE_LONG_BREAK) s = "Long break";
  snprintf(out, n, "%s", s);
}

const char* focusStatusName(FocusStatus s) {
  switch (s) {
    case FOCUS_RUNNING: return "running";
    case FOCUS_PAUSED: return "paused";
    case FOCUS_RINGING: return "ringing";
    default: return "idle";
  }
}

const char* focusKindName(FocusKind k) {
  return k == FOCUS_KIND_TIMER ? "timer" : "pomodoro";
}

const char* focusPhaseName(FocusPhase p) {
  switch (p) {
    case FOCUS_PHASE_WORK: return "work";
    case FOCUS_PHASE_SHORT_BREAK: return "short_break";
    case FOCUS_PHASE_LONG_BREAK: return "long_break";
    default: return "timer";
  }
}

static uint16_t phaseMinutes(FocusPhase p) {
  switch (p) {
    case FOCUS_PHASE_WORK: return cfg.workMin;
    case FOCUS_PHASE_SHORT_BREAK: return cfg.shortBreakMin;
    case FOCUS_PHASE_LONG_BREAK: return cfg.longBreakMin;
    default: return cfg.timerMin;
  }
}

static uint32_t phaseDurationMs(FocusPhase p) {
  return (uint32_t)phaseMinutes(p) * 60000UL;
}

static uint32_t currentRemaining(unsigned long now) {
  if (st.status == FOCUS_RUNNING) {
    int32_t left = (int32_t)(st.endAt - (uint32_t)now);
    return left > 0 ? (uint32_t)left : 0;
  }
  return st.remainingMs;
}

static uint8_t currentRound() {
  if (st.kind != FOCUS_KIND_POMODORO) return 1;
  int r = (int)st.completedWork + 1;
  if (r > (int)cfg.roundsBeforeLong) r = cfg.roundsBeforeLong;
  if (r < 1) r = 1;
  return (uint8_t)r;
}

// =====================================================
// Persistence
// =====================================================
static void saveSettings() {
  if (!prefReady) return;
  focusPrefs.putUInt("foWork", cfg.workMin);
  focusPrefs.putUInt("foShort", cfg.shortBreakMin);
  focusPrefs.putUInt("foLong", cfg.longBreakMin);
  focusPrefs.putUInt("foRounds", cfg.roundsBeforeLong);
  focusPrefs.putUInt("foTimer", cfg.timerMin);
}

static void loadSettings() {
  cfg.workMin = (uint16_t)clampIntF((int)focusPrefs.getUInt("foWork", 25), FOCUS_WORK_LO, FOCUS_WORK_HI);
  cfg.shortBreakMin = (uint16_t)clampIntF((int)focusPrefs.getUInt("foShort", 5), FOCUS_SHORT_LO, FOCUS_SHORT_HI);
  cfg.longBreakMin = (uint16_t)clampIntF((int)focusPrefs.getUInt("foLong", 15), FOCUS_LONG_LO, FOCUS_LONG_HI);
  cfg.roundsBeforeLong = (uint8_t)clampIntF((int)focusPrefs.getUInt("foRounds", 4), FOCUS_ROUNDS_LO, FOCUS_ROUNDS_HI);
  cfg.timerMin = (uint16_t)clampIntF((int)focusPrefs.getUInt("foTimer", 10), FOCUS_TIMER_LO, FOCUS_TIMER_HI);
}

static void saveAlarms() {
  if (!prefReady) return;
  JsonDocument doc;
  JsonArray arr = doc.to<JsonArray>();
  for (uint8_t i = 0; i < FOCUS_MAX_ALARMS; i++) {
    JsonObject o = arr.add<JsonObject>();
    o["u"] = alarms[i].used ? 1 : 0;
    if (alarms[i].used) {
      o["h"] = alarms[i].hour;
      o["m"] = alarms[i].minute;
      o["d"] = alarms[i].daysMask;
      o["e"] = alarms[i].enabled ? 1 : 0;
      o["l"] = alarms[i].label;
    }
  }
  String out;
  serializeJson(doc, out);
  focusPrefs.putString("foAlarms", out);
}

static void loadAlarms() {
  for (uint8_t i = 0; i < FOCUS_MAX_ALARMS; i++) alarms[i] = FocusAlarm();
  String raw = focusPrefs.getString("foAlarms", "");
  if (raw.length() == 0) return;
  JsonDocument doc;
  DeserializationError err = deserializeJson(doc, raw);
  if (err || !doc.is<JsonArray>()) {
    Log.println("Focus: alarm store unreadable, starting with no alarms");
    return;
  }
  JsonArray arr = doc.as<JsonArray>();
  for (uint8_t i = 0; i < FOCUS_MAX_ALARMS && i < arr.size(); i++) {
    if (!arr[i].is<JsonObject>()) continue;
    JsonObject o = arr[i].as<JsonObject>();
    int used = o["u"] | 0;
    if (!used) continue;
    alarms[i].used = true;
    alarms[i].hour = (uint8_t)clampIntF(o["h"] | 0, 0, 23);
    alarms[i].minute = (uint8_t)clampIntF(o["m"] | 0, 0, 59);
    alarms[i].daysMask = (uint8_t)clampIntF(o["d"] | 0x7F, 1, 127);
    alarms[i].enabled = (o["e"] | 0) != 0;
    copyText(alarms[i].label, sizeof(alarms[i].label), o["l"] | "");
    alarms[i].lastFiredKey = 0;
  }
}

void focusBegin() {
  prefReady = focusPrefs.begin("pocket-sensei", false);
  if (prefReady) {
    loadSettings();
    loadAlarms();
  } else {
    Log.println("Focus: NVS open failed; using default settings");
  }
  st = FocusRuntime();
  st.kind = FOCUS_KIND_POMODORO;
  st.phase = FOCUS_PHASE_WORK;
  st.status = FOCUS_IDLE;
  st.completedWork = 0;
  st.totalMs = phaseDurationMs(FOCUS_PHASE_WORK);
  st.remainingMs = st.totalMs;
  st.endAt = 0;
  st.ringUntil = 0;
  lastKind = FOCUS_KIND_POMODORO;
  alarmRingId = FOCUS_ALARM_NONE;
  alarmRingSnoozed = false;
  alarmRingUntil = 0;
  alarmRingLabel[0] = 0;
  alarmRingTime[0] = 0;
  snoozeActive = false;
  snoozeUntil = 0;
  snoozeLabel[0] = 0;
  snoozeTime[0] = 0;
  Log.printf("Focus: settings work=%u short=%u long=%u rounds=%u timer=%u, alarms=%d\n",
                (unsigned)cfg.workMin, (unsigned)cfg.shortBreakMin,
                (unsigned)cfg.longBreakMin, (unsigned)cfg.roundsBeforeLong,
                (unsigned)cfg.timerMin, focusAlarmCount());
}

const FocusSettings& focusSettings() { return cfg; }

// =====================================================
// Timer state machine
// =====================================================
bool focusStart(FocusKind kind, uint16_t timerMinutes, unsigned long now) {
  if (kind == FOCUS_KIND_TIMER && timerMinutes > 0) {
    if ((int)timerMinutes < FOCUS_TIMER_LO || (int)timerMinutes > FOCUS_TIMER_HI) return false;
    if (cfg.timerMin != timerMinutes) {
      cfg.timerMin = timerMinutes;
      saveSettings();
    }
  }
  st.kind = kind;
  lastKind = kind;
  st.completedWork = 0;
  st.phase = (kind == FOCUS_KIND_POMODORO) ? FOCUS_PHASE_WORK : FOCUS_PHASE_TIMER;
  st.totalMs = phaseDurationMs(st.phase);
  st.remainingMs = st.totalMs;
  st.status = FOCUS_RUNNING;
  st.endAt = (uint32_t)now + st.totalMs;
  st.ringUntil = 0;

  char m[12];
  msStr(st.totalMs, m, sizeof(m));
  if (kind == FOCUS_KIND_POMODORO) {
    Log.printf("Focus: started Pomodoro focus %s (round 1/%u)\n", m, (unsigned)cfg.roundsBeforeLong);
  } else {
    Log.printf("Focus: started timer %s\n", m);
  }
  return true;
}

bool focusPause(unsigned long now) {
  if (st.status != FOCUS_RUNNING) return false;
  st.remainingMs = currentRemaining(now);
  st.status = FOCUS_PAUSED;
  st.endAt = 0;
  char m[12];
  msStr(st.remainingMs, m, sizeof(m));
  Log.printf("Focus: paused with %s left\n", m);
  return true;
}

bool focusResume(unsigned long now) {
  if (st.status != FOCUS_PAUSED) return false;
  if (st.remainingMs == 0) st.remainingMs = st.totalMs;
  st.endAt = (uint32_t)now + st.remainingMs;
  st.status = FOCUS_RUNNING;
  char m[12];
  msStr(st.remainingMs, m, sizeof(m));
  Log.printf("Focus: resumed (%s left)\n", m);
  return true;
}

static void advancePausedAfterPhase() {
  st.endAt = 0;
  st.ringUntil = 0;
  if (st.kind == FOCUS_KIND_TIMER) {
    st.phase = FOCUS_PHASE_TIMER;
    st.completedWork = 0;
    st.status = FOCUS_IDLE;
  } else {
    if (st.phase == FOCUS_PHASE_WORK) {
      st.completedWork++;
      if ((int)st.completedWork >= (int)cfg.roundsBeforeLong) st.phase = FOCUS_PHASE_LONG_BREAK;
      else st.phase = FOCUS_PHASE_SHORT_BREAK;
    } else if (st.phase == FOCUS_PHASE_SHORT_BREAK) {
      st.phase = FOCUS_PHASE_WORK;
    } else {
      st.phase = FOCUS_PHASE_WORK;
      st.completedWork = 0;
    }
    st.status = FOCUS_PAUSED;
  }
  st.totalMs = phaseDurationMs(st.phase);
  st.remainingMs = st.totalMs;
}

static void finishFocusRing(unsigned long now, bool autoTimeout) {
  (void)now;
  if (st.status != FOCUS_RINGING) return;
  if (st.kind == FOCUS_KIND_TIMER) {
    char total[12];
    msStr(st.totalMs, total, sizeof(total));
    advancePausedAfterPhase();
    Log.printf("Focus: %s - timer idle (%s)\n", autoTimeout ? "ring timeout" : "dismissed", total);
    return;
  }
  advancePausedAfterPhase();
  char lab[16], m[12];
  phaseLabel(st.phase, lab, sizeof(lab));
  msStr(st.totalMs, m, sizeof(m));
  Log.printf("Focus: %s - next phase %s %s ready (tap to start)\n",
                autoTimeout ? "ring timeout" : "dismissed", lab, m);
}

bool focusToggle(unsigned long now) {
  if (st.status == FOCUS_RUNNING) return focusPause(now);
  if (st.status == FOCUS_PAUSED) return focusResume(now);
  if (st.status == FOCUS_RINGING) {
    finishFocusRing(now, false);
    return true;
  }
  return focusStart(st.kind, 0, now);
}

bool focusSkip(unsigned long now) {
  (void)now;
  if (st.kind != FOCUS_KIND_POMODORO) return false;
  if (st.status == FOCUS_IDLE) return false;
  char prev[16], nextLab[16], m[12];
  phaseLabel(st.phase, prev, sizeof(prev));
  advancePausedAfterPhase();
  phaseLabel(st.phase, nextLab, sizeof(nextLab));
  msStr(st.totalMs, m, sizeof(m));
  Log.printf("Focus: skipped %s -> %s %s (paused)\n", prev, nextLab, m);
  return true;
}

void focusReset(unsigned long now) {
  (void)now;
  lastKind = st.kind;
  st.phase = (st.kind == FOCUS_KIND_POMODORO) ? FOCUS_PHASE_WORK : FOCUS_PHASE_TIMER;
  st.completedWork = 0;
  st.status = FOCUS_IDLE;
  st.endAt = 0;
  st.ringUntil = 0;
  st.totalMs = phaseDurationMs(st.phase);
  st.remainingMs = st.totalMs;
  char m[12];
  msStr(st.totalMs, m, sizeof(m));
  if (st.kind == FOCUS_KIND_POMODORO) {
    Log.printf("Focus: reset - Pomodoro focus %s idle\n", m);
  } else {
    Log.printf("Focus: reset - timer %s idle\n", m);
  }
}

// =====================================================
// Rings / alarms
// =====================================================
bool focusAlarmRinging() { return alarmRingId != FOCUS_ALARM_NONE; }
bool focusRingActive() { return st.status == FOCUS_RINGING; }
bool focusIsActive() { return st.status != FOCUS_IDLE; }

static void startAlarmRing(int slot, unsigned long now, bool isTest) {
  alarmRingId = (int8_t)slot;
  alarmRingSnoozed = false;
  alarmRingUntil = (uint32_t)now + FOCUS_RING_MS;
  copyText(alarmRingLabel, sizeof(alarmRingLabel),
           alarms[slot].label[0] ? alarms[slot].label : "Alarm");
  focusFormatAlarmTime(alarms[slot], alarmRingTime, sizeof(alarmRingTime));
  char days[48];
  focusFormatDays(alarms[slot].daysMask, days, sizeof(days));
  if (isTest) {
    Log.printf("Alarm test #%d: %s %s \"%s\" -> RINGING\n",
                  slot + 1, alarmRingTime, days, alarmRingLabel);
  } else {
    Log.printf("Alarm #%d fired: %s %s \"%s\" -> RINGING\n",
                  slot + 1, alarmRingTime, days, alarmRingLabel);
  }
}

bool focusDismissAlarm(unsigned long now) {
  (void)now;
  if (alarmRingId == FOCUS_ALARM_NONE) return false;
  Log.printf("Alarm dismissed: %s \"%s\"\n", alarmRingTime, alarmRingLabel);
  alarmRingId = FOCUS_ALARM_NONE;
  alarmRingSnoozed = false;
  alarmRingUntil = 0;
  alarmRingLabel[0] = 0;
  alarmRingTime[0] = 0;
  return true;
}

bool focusSnoozeAlarm(unsigned long now) {
  if (alarmRingId == FOCUS_ALARM_NONE) return false;
  char wasTime[8], wasLabel[24];
  copyText(wasTime, sizeof(wasTime), alarmRingTime);
  copyText(wasLabel, sizeof(wasLabel), alarmRingLabel);
  copyText(snoozeTime, sizeof(snoozeTime), wasTime);
  copyText(snoozeLabel, sizeof(snoozeLabel), wasLabel);
  snoozeActive = true;
  snoozeUntil = (uint32_t)now + FOCUS_SNOOZE_MS;
  alarmRingId = FOCUS_ALARM_NONE;
  alarmRingSnoozed = false;
  alarmRingUntil = 0;
  alarmRingLabel[0] = 0;
  alarmRingTime[0] = 0;
  Log.printf("Alarm snoozed for 5 min: %s \"%s\"\n", wasTime, wasLabel);
  return true;
}

bool focusDismissFocusRing(unsigned long now) {
  if (st.status != FOCUS_RINGING) return false;
  finishFocusRing(now, false);
  return true;
}

bool focusDismissActiveRing(unsigned long now, bool* wasAlarm) {
  if (alarmRingId != FOCUS_ALARM_NONE) {
    if (wasAlarm) *wasAlarm = true;
    return focusDismissAlarm(now);
  }
  if (wasAlarm) *wasAlarm = false;
  return focusDismissFocusRing(now);
}

void focusTick(unsigned long now, bool timeValid, uint32_t epoch,
               int hour, int minute, int wday) {
  // --- running countdown reaches zero ---
  if (st.status == FOCUS_RUNNING && (int32_t)((uint32_t)now - st.endAt) >= 0) {
    st.remainingMs = 0;
    st.status = FOCUS_RINGING;
    st.ringUntil = (uint32_t)now + FOCUS_RING_MS;
    char m[12];
    if (st.kind == FOCUS_KIND_TIMER) {
      msStr(st.totalMs, m, sizeof(m));
      Log.printf("Focus: timer complete - TIME UP! (%s)\n", m);
    } else if (st.phase == FOCUS_PHASE_WORK) {
      bool nextLong = ((int)st.completedWork + 1 >= (int)cfg.roundsBeforeLong);
      msStr(phaseDurationMs(nextLong ? FOCUS_PHASE_LONG_BREAK : FOCUS_PHASE_SHORT_BREAK), m, sizeof(m));
      Log.printf("Focus: work complete - time for a %s! (%s)\n", nextLong ? "long break" : "short break", m);
    } else {
      msStr(phaseDurationMs(FOCUS_PHASE_WORK), m, sizeof(m));
      Log.printf("Focus: break complete - back to focus! (%s)\n", m);
    }
  }

  // --- focus ring timeout (auto-acknowledge) ---
  if (st.status == FOCUS_RINGING && (int32_t)((uint32_t)now - st.ringUntil) >= 0) {
    finishFocusRing(now, true);
  }

  // --- alarm ring timeout ---
  if (alarmRingId != FOCUS_ALARM_NONE && (int32_t)((uint32_t)now - alarmRingUntil) >= 0) {
    Log.printf("Alarm ring timeout -> off (%s \"%s\")\n", alarmRingTime, alarmRingLabel);
    alarmRingId = FOCUS_ALARM_NONE;
    alarmRingSnoozed = false;
    alarmRingUntil = 0;
    alarmRingLabel[0] = 0;
    alarmRingTime[0] = 0;
  }

  // --- snooze due ---
  if (snoozeActive && (int32_t)((uint32_t)now - snoozeUntil) >= 0) {
    if (alarmRingId == FOCUS_ALARM_NONE) {
      snoozeActive = false;
      alarmRingId = FOCUS_ALARM_SNOOZE;
      alarmRingSnoozed = true;
      alarmRingUntil = (uint32_t)now + FOCUS_RING_MS;
      copyText(alarmRingLabel, sizeof(alarmRingLabel), snoozeLabel[0] ? snoozeLabel : "Alarm");
      copyText(alarmRingTime, sizeof(alarmRingTime), snoozeTime);
      Log.printf("Alarm snooze fired: %s \"%s\" -> RINGING\n", alarmRingTime, alarmRingLabel);
    }
  }

  // --- daily alarms (need valid local time) ---
  if (!timeValid || epoch < 1700000000u) return;
  if (wday < 0 || wday > 6) return;
  if (alarmRingId != FOCUS_ALARM_NONE) return;   // one alarm ring at a time
  uint32_t minuteKey = epoch / 60u;
  for (uint8_t i = 0; i < FOCUS_MAX_ALARMS; i++) {
    FocusAlarm& a = alarms[i];
    if (!a.used || !a.enabled) continue;
    if (a.lastFiredKey == minuteKey) continue;
    if ((a.daysMask & (uint8_t)(1u << wday)) == 0) continue;
    if ((int)a.hour != hour || (int)a.minute != minute) continue;
    a.lastFiredKey = minuteKey;
    startAlarmRing(i, now, false);
    break;
  }
}

void focusSnapshot(unsigned long now, FocusSnapshot& out) {
  out = FocusSnapshot();
  out.kind = st.kind;
  out.phase = st.phase;
  out.status = st.status;
  out.totalMs = st.totalMs;
  out.remainingMs = currentRemaining(now);
  out.rounds = cfg.roundsBeforeLong;
  out.completedWork = st.completedWork;
  out.round = currentRound();
  phaseLabel(st.phase, out.phaseLabel, sizeof(out.phaseLabel));

  if (st.kind == FOCUS_KIND_POMODORO) {
    if (st.phase == FOCUS_PHASE_WORK) {
      bool nextLong = ((int)st.completedWork + 1 >= (int)cfg.roundsBeforeLong);
      FocusPhase np = nextLong ? FOCUS_PHASE_LONG_BREAK : FOCUS_PHASE_SHORT_BREAK;
      out.nextPhase = np;
      phaseLabel(np, out.nextPhaseLabel, sizeof(out.nextPhaseLabel));
      out.nextTotalMs = phaseDurationMs(np);
    } else {
      out.nextPhase = FOCUS_PHASE_WORK;
      phaseLabel(FOCUS_PHASE_WORK, out.nextPhaseLabel, sizeof(out.nextPhaseLabel));
      out.nextTotalMs = phaseDurationMs(FOCUS_PHASE_WORK);
    }
  } else {
    out.nextPhase = FOCUS_PHASE_TIMER;
    phaseLabel(FOCUS_PHASE_TIMER, out.nextPhaseLabel, sizeof(out.nextPhaseLabel));
    out.nextTotalMs = phaseDurationMs(FOCUS_PHASE_TIMER);
  }

  if (alarmRingId != FOCUS_ALARM_NONE) {
    out.alarmRinging = true;
    out.alarmSnoozed = alarmRingSnoozed || (alarmRingId == FOCUS_ALARM_SNOOZE);
    out.alarmId = alarmRingId >= 0 ? alarmRingId : -1;
    copyText(out.alarmLabel, sizeof(out.alarmLabel), alarmRingLabel);
    copyText(out.alarmTime, sizeof(out.alarmTime), alarmRingTime);
    int32_t left = (int32_t)(alarmRingUntil - (uint32_t)now);
    out.ringSecLeft = left > 0 ? (uint32_t)((left + 999) / 1000) : 0;
  } else if (st.status == FOCUS_RINGING) {
    int32_t left = (int32_t)(st.ringUntil - (uint32_t)now);
    out.ringSecLeft = left > 0 ? (uint32_t)((left + 999) / 1000) : 0;
  }
}

// =====================================================
// Settings / alarm CRUD
// =====================================================
bool focusUpdateConfig(int workMin, int shortBreakMin, int longBreakMin,
                       int rounds, int timerMin, char* err, size_t errN) {
  if (workMin < 0 && shortBreakMin < 0 && longBreakMin < 0 && rounds < 0 && timerMin < 0) {
    if (err) snprintf(err, errN, "No settings to update");
    return false;
  }
  if (workMin >= 0 && (workMin < FOCUS_WORK_LO || workMin > FOCUS_WORK_HI)) {
    if (err) snprintf(err, errN, "workMin must be an integer %d-%d", FOCUS_WORK_LO, FOCUS_WORK_HI);
    return false;
  }
  if (shortBreakMin >= 0 && (shortBreakMin < FOCUS_SHORT_LO || shortBreakMin > FOCUS_SHORT_HI)) {
    if (err) snprintf(err, errN, "shortBreakMin must be an integer %d-%d", FOCUS_SHORT_LO, FOCUS_SHORT_HI);
    return false;
  }
  if (longBreakMin >= 0 && (longBreakMin < FOCUS_LONG_LO || longBreakMin > FOCUS_LONG_HI)) {
    if (err) snprintf(err, errN, "longBreakMin must be an integer %d-%d", FOCUS_LONG_LO, FOCUS_LONG_HI);
    return false;
  }
  if (rounds >= 0 && (rounds < FOCUS_ROUNDS_LO || rounds > FOCUS_ROUNDS_HI)) {
    if (err) snprintf(err, errN, "rounds must be an integer %d-%d", FOCUS_ROUNDS_LO, FOCUS_ROUNDS_HI);
    return false;
  }
  if (timerMin >= 0 && (timerMin < FOCUS_TIMER_LO || timerMin > FOCUS_TIMER_HI)) {
    if (err) snprintf(err, errN, "timerMin must be an integer %d-%d", FOCUS_TIMER_LO, FOCUS_TIMER_HI);
    return false;
  }

  if (workMin >= 0) cfg.workMin = (uint16_t)workMin;
  if (shortBreakMin >= 0) cfg.shortBreakMin = (uint16_t)shortBreakMin;
  if (longBreakMin >= 0) cfg.longBreakMin = (uint16_t)longBreakMin;
  if (rounds >= 0) cfg.roundsBeforeLong = (uint8_t)rounds;
  if (timerMin >= 0) cfg.timerMin = (uint16_t)timerMin;
  saveSettings();

  if (st.status == FOCUS_IDLE) {
    if (st.kind == FOCUS_KIND_TIMER) st.phase = FOCUS_PHASE_TIMER;
    if (st.completedWork >= cfg.roundsBeforeLong) st.completedWork = 0;
    st.totalMs = phaseDurationMs(st.phase);
    st.remainingMs = st.totalMs;
  }
  Log.printf("Focus settings saved: work=%u short=%u long=%u rounds=%u timer=%u\n",
                (unsigned)cfg.workMin, (unsigned)cfg.shortBreakMin,
                (unsigned)cfg.longBreakMin, (unsigned)cfg.roundsBeforeLong,
                (unsigned)cfg.timerMin);
  return true;
}

const FocusAlarm* focusAlarms() { return alarms; }

int focusAlarmCount() {
  int n = 0;
  for (uint8_t i = 0; i < FOCUS_MAX_ALARMS; i++) if (alarms[i].used) n++;
  return n;
}

void focusFormatAlarmTime(const FocusAlarm& a, char* out, size_t n) {
  snprintf(out, n, "%02u:%02u", (unsigned)a.hour, (unsigned)a.minute);
}

static const char* const kDayShort[7] = { "sun", "mon", "tue", "wed", "thu", "fri", "sat" };
static const char* const kDayLong[7] = {
  "sunday", "monday", "tuesday", "wednesday", "thursday", "friday", "saturday"
};

void focusFormatDays(uint8_t mask, char* out, size_t n) {
  if (!n) return;
  out[0] = 0;
  mask &= 0x7F;
  if (mask == 0) { snprintf(out, n, "none"); return; }
  if (mask == 0x7F) { snprintf(out, n, "daily"); return; }
  if (mask == 0x3E) { snprintf(out, n, "weekdays"); return; }
  if (mask == 0x41) { snprintf(out, n, "weekends"); return; }
  size_t used = 0;
  for (int i = 0; i < 7; i++) {
    if (!(mask & (1u << i))) continue;
    size_t len = strlen(kDayShort[i]);
    if (used + (used ? 1 : 0) + len + 1 > n) break;
    if (used) out[used++] = ',';
    memcpy(out + used, kDayShort[i], len);
    used += len;
    out[used] = 0;
  }
}

bool focusParseDays(const char* text, uint8_t& mask) {
  if (!text) return false;
  String s(text);
  s.trim();
  s.toLowerCase();
  if (s.length() == 0) return false;
  if (s == "daily" || s == "everyday" || s == "all") { mask = 0x7F; return true; }
  if (s == "weekdays" || s == "workdays") { mask = 0x3E; return true; }
  if (s == "weekends") { mask = 0x41; return true; }

  uint8_t m = 0;
  int start = 0;
  while (start < (int)s.length()) {
    int comma = s.indexOf(',', start);
    String tok = (comma < 0) ? s.substring(start) : s.substring(start, comma);
    tok.trim();
    if (tok.length() == 0) { start = (comma < 0) ? (int)s.length() : comma + 1; continue; }
    int found = -1;
    for (int i = 0; i < 7; i++) {
      if (tok == kDayShort[i] || tok == kDayLong[i]) { found = i; break; }
    }
    if (found < 0) return false;
    m |= (uint8_t)(1u << found);
    if (comma < 0) break;
    start = comma + 1;
  }
  if (m == 0) return false;
  mask = m;
  return true;
}

int focusAlarmUpsert(int id, uint8_t hour, uint8_t minute, uint8_t daysMask,
                     const char* label, bool enabled, char* err, size_t errN) {
  if (hour > 23) { if (err) snprintf(err, errN, "hour must be an integer 0-23"); return -1; }
  if (minute > 59) { if (err) snprintf(err, errN, "minute must be an integer 0-59"); return -1; }
  if (daysMask == 0 || (daysMask & 0x80)) {
    if (err) snprintf(err, errN, "daysMask must be 1-127 (bit 0 Sunday .. bit 6 Saturday)");
    return -1;
  }
  String lbl(label ? label : "");
  lbl.trim();
  if (lbl.length() > FOCUS_LABEL_MAX) {
    if (err) snprintf(err, errN, "label must be up to %u printable ASCII characters", (unsigned)FOCUS_LABEL_MAX);
    return -1;
  }
  for (unsigned int i = 0; i < lbl.length(); i++) {
    unsigned char c = (unsigned char)lbl[i];
    if (c < 32 || c >= 127) {
      if (err) snprintf(err, errN, "label must be up to %u printable ASCII characters", (unsigned)FOCUS_LABEL_MAX);
      return -1;
    }
  }

  int slot = -1;
  if (id == 0) {
    for (int i = 0; i < FOCUS_MAX_ALARMS; i++) {
      if (!alarms[i].used) { slot = i; break; }
    }
    if (slot < 0) {
      if (err) snprintf(err, errN, "All %u alarm slots are in use", (unsigned)FOCUS_MAX_ALARMS);
      return -1;
    }
  } else {
    if (id < 1 || id > FOCUS_MAX_ALARMS || !alarms[id - 1].used) {
      if (err) snprintf(err, errN, "Alarm not found");
      return -1;
    }
    slot = id - 1;
  }

  alarms[slot].used = true;
  alarms[slot].enabled = enabled;
  alarms[slot].hour = hour;
  alarms[slot].minute = minute;
  alarms[slot].daysMask = daysMask;
  copyText(alarms[slot].label, sizeof(alarms[slot].label), lbl.c_str());
  alarms[slot].lastFiredKey = 0;
  saveAlarms();

  char days[48], tm[8];
  focusFormatDays(daysMask, days, sizeof(days));
  focusFormatAlarmTime(alarms[slot], tm, sizeof(tm));
  Log.printf("Alarm #%d saved: %s %s \"%s\" [%s]\n", slot + 1, tm, days,
                alarms[slot].label[0] ? alarms[slot].label : "-",
                enabled ? "on" : "off");
  return slot + 1;
}

bool focusAlarmDelete(int id) {
  if (id < 1 || id > FOCUS_MAX_ALARMS || !alarms[id - 1].used) return false;
  if (alarmRingId == id - 1) {
    alarmRingId = FOCUS_ALARM_NONE;
    alarmRingSnoozed = false;
    alarmRingUntil = 0;
    alarmRingLabel[0] = 0;
    alarmRingTime[0] = 0;
  }
  alarms[id - 1] = FocusAlarm();
  saveAlarms();
  Log.printf("Alarm #%d deleted\n", id);
  return true;
}

bool focusAlarmSetEnabled(int id, bool enabled) {
  if (id < 1 || id > FOCUS_MAX_ALARMS || !alarms[id - 1].used) return false;
  alarms[id - 1].enabled = enabled;
  alarms[id - 1].lastFiredKey = 0;
  if (!enabled && alarmRingId == id - 1) {
    alarmRingId = FOCUS_ALARM_NONE;
    alarmRingSnoozed = false;
    alarmRingUntil = 0;
    alarmRingLabel[0] = 0;
    alarmRingTime[0] = 0;
  }
  saveAlarms();
  char tm[8];
  focusFormatAlarmTime(alarms[id - 1], tm, sizeof(tm));
  Log.printf("Alarm #%d %s: %s \"%s\"\n", id, enabled ? "enabled" : "disabled", tm,
                alarms[id - 1].label[0] ? alarms[id - 1].label : "-");
  return true;
}

bool focusAlarmTest(int id, unsigned long now) {
  if (id < 1 || id > FOCUS_MAX_ALARMS || !alarms[id - 1].used) return false;
  startAlarmRing(id - 1, now, true);
  return true;
}

// =====================================================
// OLED drawing
// =====================================================
static void centerStr(int y, const char* s, const uint8_t* font) {
  oled.setFont(font);
  int w = oled.getStrWidth(s);
  int x = (128 - w) / 2;
  if (x < 0) x = 0;
  oled.drawStr(x, y, s);
}

static void invertFrameBuffer() {
  uint8_t* buf = oled.getBufferPtr();
  uint16_t sz = (uint16_t)oled.getBufferTileWidth() * (uint16_t)oled.getBufferTileHeight() * 8U;
  for (uint16_t i = 0; i < sz; i++) buf[i] = (uint8_t)~buf[i];
}

static void drawTimerNormal(unsigned long now, const FocusSnapshot& s, const char* clockText, unsigned long menuHoldMs) {
  oled.clearBuffer();

  // top bar: phase/round on the left, wall clock on the right
  char top[24];
  if (s.kind == FOCUS_KIND_TIMER) {
    snprintf(top, sizeof(top), "TIMER");
  } else if (s.phase == FOCUS_PHASE_WORK) {
    snprintf(top, sizeof(top), "FOCUS %u/%u", (unsigned)s.round, (unsigned)s.rounds);
  } else if (s.phase == FOCUS_PHASE_SHORT_BREAK) {
    snprintf(top, sizeof(top), "SHORT BREAK");
  } else {
    snprintf(top, sizeof(top), "LONG BREAK");
  }
  oled.setFont(u8g2_font_5x8_tf);
  oled.drawStr(2, 8, top);
  if (clockText && clockText[0]) {
    oled.setFont(u8g2_font_4x6_tf);
    int cw = oled.getStrWidth(clockText);
    oled.drawStr(126 - cw, 8, clockText);
  }

  // big countdown
  char timeBuf[12];
  msStr(s.remainingMs, timeBuf, sizeof(timeBuf));
  centerStr(35, timeBuf, u8g2_font_10x20_tf);

  // progress bar
  const int bx = 8, by = 42, bw = 112, bh = 8;
  oled.drawRFrame(bx, by, bw, bh, 3);
  uint32_t elapsed = (s.totalMs > s.remainingMs) ? (s.totalMs - s.remainingMs) : 0;
  int fw = 0;
  if (s.totalMs > 0) fw = (int)(((uint64_t)elapsed * (uint64_t)(bw - 4)) / (uint64_t)s.totalMs);
  if (fw > bw - 4) fw = bw - 4;
  if (fw > 0) oled.drawBox(bx + 2, by + 2, fw, bh - 4);

  // bottom hint
  const char* hint;
  if (s.status == FOCUS_RUNNING) {
    hint = "Tap: pause  Hold: menu";
  } else if (s.status == FOCUS_PAUSED && s.remainingMs < s.totalMs) {
    hint = "Paused  Hold: menu";
  } else {
    hint = "Ready  Hold: menu";
  }
  if ((now / 4000UL) % 2UL) hint = "2: skip  3: face";
  if (s.kind == FOCUS_KIND_TIMER && (now / 4000UL) % 2UL) hint = "3 taps: face";
  if (menuHoldMs > 0) {
    oled.drawFrame(8, 53, 112, 5);
    unsigned long fill = menuHoldMs >= 1000 ? 110 : menuHoldMs * 110 / 1000;
    if (fill) oled.drawBox(9, 54, fill, 3);
    centerStr(64, "Opening menu", u8g2_font_5x8_tf);
  } else centerStr(61, hint, u8g2_font_4x6_tf);
  oled.sendBuffer();
}

static void drawRingScreen(unsigned long now, const FocusSnapshot& s, const char* clockText) {
  oled.clearBuffer();

  if (s.alarmRinging) {
    // alarm / snooze ring
    oled.setFont(u8g2_font_5x8_tf);
    oled.drawStr(2, 8, s.alarmSnoozed ? "SNOOZE" : "ALARM");
    oled.setFont(u8g2_font_4x6_tf);
    const char* right = "RINGING";
    int rw = oled.getStrWidth(right);
    oled.drawStr(126 - rw, 8, right);

    centerStr(34, s.alarmTime[0] ? s.alarmTime : "--:--", u8g2_font_10x20_tf);
    centerStr(48, s.alarmLabel[0] ? s.alarmLabel : "Time's up!", u8g2_font_6x12_tf);
    centerStr(61, "Tap: dismiss  Hold: snooze", u8g2_font_4x6_tf);
  } else {
    // focus phase finished ring
    char top[24], big[16], sub[48];
    if (s.kind == FOCUS_KIND_TIMER) {
      snprintf(top, sizeof(top), "TIMER DONE");
      snprintf(big, sizeof(big), "TIME UP!");
      char m[12];
      msStr(s.totalMs, m, sizeof(m));
      snprintf(sub, sizeof(sub), "Duration %s complete", m);
    } else if (s.phase == FOCUS_PHASE_WORK) {
      snprintf(top, sizeof(top), "WORK DONE");
      snprintf(big, sizeof(big), "BREAK!");
      char m[12];
      msStr(s.nextTotalMs, m, sizeof(m));
      snprintf(sub, sizeof(sub), "%s %s ready", s.nextPhaseLabel, m);
    } else {
      snprintf(top, sizeof(top), "BREAK DONE");
      snprintf(big, sizeof(big), "FOCUS!");
      char m[12];
      msStr(s.nextTotalMs, m, sizeof(m));
      snprintf(sub, sizeof(sub), "Focus %s ready", m);
    }
    oled.setFont(u8g2_font_5x8_tf);
    oled.drawStr(2, 8, top);
    if (clockText && clockText[0]) {
      oled.setFont(u8g2_font_4x6_tf);
      int cw = oled.getStrWidth(clockText);
      oled.drawStr(126 - cw, 8, clockText);
    }
    centerStr(34, big, u8g2_font_10x20_tf);
    centerStr(48, sub, u8g2_font_5x8_tf);
    centerStr(61, "Tap: dismiss  Hold: reset", u8g2_font_4x6_tf);
  }

  // pulse the whole screen while ringing (about 1.1 Hz)
  if (((now / 450UL) % 2UL) == 1UL) invertFrameBuffer();
  oled.sendBuffer();
}

void focusRenderScreen(unsigned long now, const char* clockText, unsigned long menuHoldMs) {
  FocusSnapshot s;
  focusSnapshot(now, s);
  if (s.alarmRinging || s.status == FOCUS_RINGING) drawRingScreen(now, s, clockText);
  else drawTimerNormal(now, s, clockText, menuHoldMs);
}
