// =====================================================
// Pocket Sensei - firmware 0.10.0
// ESP32-C3 desk companion
//
// Hardware:
//   OLED  : 0.96" SSD1306 128x64 I2C  SDA=GPIO5  SCL=GPIO6 (400 kHz)
//   Touch : TTP223 (momentary, active HIGH, A/B open) -> GPIO4
//
// Phase 1 features:
//   - FaceEngine with 37 vector expressions + blink-hide transitions
//   - Idle life: autoblinks, saccades, micro-bob, weighted mood picks,
//     circadian rhythm (sleepy nights, lively mornings, calm evenings)
//   - Touch gestures: interrupt-driven (no taps missed), single / double /
//     triple; live-escalating rapid taps (4 angry -> 8 furious -> 12 enraged
//     -> 16 livid) and calm petting (4 cute -> 6 love -> 10 bliss ->
//     15 euphoric); hold-duration soothing (0.7 s cute -> 2.5 s love ->
//     5 s bliss -> 8 s euphoric); double tap + 6.5 s third-press hold = sleep
//   - Mood + bond + touch counter persisted in NVS with offline decay
//   - Night mode (dim moon+stars+clock screen after 20 s idle, 22:00-06:00)
//   - Special-date overlays (Christmas, New Year, Friday, Monday)
//   - Weather reaction + corner weather icon/temp for 6 s
//   - Anti-burn-in drift, 400 kHz I2C, 25 fps face
//   - Serial test CLI (type 'help')
//
// Phase 2 (this version):
//   - Background network worker: HTTPS weather + WiFi scan run in their own
//     FreeRTOS task, so the face loop, touch handling and web server never
//     block on TLS or scans
//   - Built-in web dashboard (http://pocket-sensei.local/) + REST API
//   - WiFi setup portal (open AP "Pocket-Sensei-Setup", captive DNS) with
//     credentials stored in NVS; opens automatically after 60 s offline
//   - Non-blocking serial output (serial_out.h/.cpp): logs go through a ring
//     buffer + writer task, so a closed/unread USB console can never stall
//     the face, touch handling or web server
//
// Phase 2 Milestone 2 (0.4.0):
//   - FocusEngine (focus.cpp): Pomodoro work/short/long break cycles + single
//     countdown timer on the OLED, touch controls on the timer screen (tap
//     start/pause, double-tap skip, long-press reset), ring screen with
//     dismiss; up to 4 daily alarms (time, label, weekday mask, snooze)
//   - Custom durations + alarms saved in NVS; REST API and dashboard card
// =====================================================

#include <Arduino.h>
#include <Wire.h>
#include <U8g2lib.h>
#include <WiFi.h>
#include <WebServer.h>
#include <ESPmDNS.h>
#include <DNSServer.h>
#include <Preferences.h>
#include <ArduinoJson.h>
#include <time.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#ifdef ESPHUB_APP
// EspHub build: WiFi credentials come from NVS at runtime (the Pocket Sensei
// setup portal or the shared EspHub saved-network store), so no secrets.h is
// compiled in and the OTA image never contains WiFi credentials.
#include <eh_agent.h>
#else
#include "secrets.h"
#endif
#include "face.h"
#include "focus.h"
#include "pixel_canvas.h"
#include "desk_ui.h"
#include "reminders.h"
#include "camera_stream.h"
#include "net_worker.h"
#include "serial_out.h"
#include "web_ui.h"

// =====================================
// PINS / LOCATION
// =====================================
#define OLED_SDA  5
#define OLED_SCL  6
#define TOUCH_PIN 4

const float LATITUDE  = 9.9252;
const float LONGITUDE = 78.1198;

U8G2_SSD1306_128X64_NONAME_F_HW_I2C oled(
  U8G2_R0, U8X8_PIN_NONE, OLED_SCL, OLED_SDA
);

// =====================================
// TUNABLES
// =====================================
const unsigned long FRAME_MS_FACE      = 40;     // 25 fps
const unsigned long FRAME_MS_INFO      = 250;
const unsigned long FRAME_MS_TIMER     = 150;    // countdown + ring pulse
const unsigned long FRAME_MS_NIGHT     = 150;
const unsigned long LONG_PRESS_MS      = 700;    // hold this long -> begin hold soothing (cute)
const unsigned long HOLD_SLEEP_MS      = 6500;   // double tap + hold third press this long -> sleep
const unsigned long SLEEP_ARM_MS       = 350;    // third press after double tap held this long = sleep attempt
const unsigned long SOOTH_L2_MS        = 2500;   // held soothing escalates: love
const unsigned long SOOTH_L3_MS        = 5000;   // bliss
const unsigned long SOOTH_L4_MS        = 8000;   // euphoric
const unsigned long LIVE_END_MS        = 1500;   // pause that ends live tap escalation while tapping
const unsigned long SLEEP_TIME         = 120000; // 2 min inactivity -> OLED off
const unsigned long NIGHT_IDLE_MS      = 20000;  // 20 s idle at night -> night screen
const unsigned long WEATHER_INTERVAL   = 900000; // 15 min
const unsigned long WIFI_RETRY_INTERVAL = 30000;
const unsigned long TAP_FIRST_GAP_MS   = 320;    // silence after 1 tap -> resolves faster
const unsigned long TAP_GAP_MS         = 380;    // silence after 2+ taps (triple/sleep combo)
const unsigned long TAP_RAPID_MS       = 215;    // avg release gap below 215 ms (~5 taps/sec) = rapid tapping
const unsigned long TOUCH_DEBOUNCE_US  = 8000;   // 8 ms edge debounce in the ISR
const unsigned long SIM_TAP_LEN_MS     = 35;     // simulated finger-down duration
const unsigned long WEATHER_REACTION_MS = 6000;
const unsigned long BLINK_CLOSE_MS     = 70;
const unsigned long BLINK_OPEN_MS      = 130;
const unsigned long MOOD_DECAY_MS      = 300000; // 5 min
const int BRIGHT_NIGHT  = 90;

// Phase 2: web dashboard, mDNS and WiFi setup portal
#ifndef POCKET_SENSEI_VERSION
#define POCKET_SENSEI_VERSION "0.10.0"   // EspHub build passes its version.txt value
#endif
const char* const FW_VERSION = POCKET_SENSEI_VERSION;
const char* const MDNS_HOST = "pocket-sensei";              // http://pocket-sensei.local/
const char* const PORTAL_SSID = "Pocket-Sensei-Setup";      // open setup AP
const unsigned long WIFI_PORTAL_FALLBACK_MS = 60000;        // open setup AP after 60 s offline
const unsigned long PORTAL_TRY_TIMEOUT_MS = 15000;          // joining new WiFi from portal
const uint8_t SCAN_LIST_MAX = 12;

// =====================================
// STATE
// =====================================
enum ScreenMode : uint8_t { SCREEN_FACE = 0, SCREEN_INFO = 1, SCREEN_TIMER = 2, SCREEN_CANVAS = 3, SCREEN_DESK = 4, SCREEN_REMINDER = 5, SCREEN_CAMERA = 6 };

ScreenMode screenMode = SCREEN_FACE;
bool sleeping = false;
bool nightScreen = false;
bool nightForced = false;
int activeReminder = -1;
uint32_t reminderShownAt = 0;

// touch gestures: TTP223 edges are timestamped in an ISR ring buffer, so
// short taps and taps during OLED/network stalls are never lost.
struct TouchEvent {
  uint32_t ms;
  uint8_t pressed;
};
const uint8_t TOUCH_RING_SIZE = 64;
volatile TouchEvent touchRing[TOUCH_RING_SIZE];
volatile uint8_t touchHead = 0, touchTail = 0;
volatile uint32_t touchIrqCount = 0, touchEdgeSkips = 0, touchDrops = 0;
volatile uint32_t touchLastEdgeUs = 0;
portMUX_TYPE touchMux = portMUX_INITIALIZER_UNLOCKED;

bool touchDown = false;
uint32_t touchDownAt = 0;
uint32_t lastTapDurationMs = 0;
bool gestureConsumed = false;
bool longPressFired = false;
int tapCount = 0;
uint32_t firstTapAt = 0, lastTapAt = 0, tapResolveAt = 0;
bool tapPending = false;
const char* lastGesture = "none";
uint32_t lastGestureAt = 0;

// live tap escalation: reaction updates on every tap instead of waiting for silence
enum LiveKind : uint8_t { LIVE_NONE = 0, LIVE_RAPID = 1, LIVE_CALM = 2 };
LiveKind liveMode = LIVE_NONE;
int liveTaps = 0, liveLevel = 0;
uint32_t liveEndAt = 0;

// sleep combo: double tap, then hold the third press for 6.5 s
bool sleepCandidate = false;   // third press is down inside the double-tap window
bool sleepArmed = false;       // held past SLEEP_ARM_MS, showing SLEEPY + countdown
int sleepArmLoggedSec = -1;    // last whole second announced during the armed hold
const unsigned long TIMER_MENU_HOLD_MS = 1000;
bool deskTapPending = false;
int deskTapCount = 0;
uint32_t deskTapAt = 0;

// hold-duration soothing level (1 cute .. 4 euphoric), kept for the linger log
int holdSoothingLevel = 0;

// focus timer screen touch state: tap = start/pause, double-tap = skip
// (Pomodoro), long-press = reset. Kept separate from the face gesture engine.
bool focusTapPending = false;
int focusTapCount = 0;
uint32_t focusTapLastAt = 0, focusTapResolveAt = 0;
bool focusHoldFired = false;
bool focusWasAlarmRinging = false;
bool focusWasFocusRing = false;

// ===== touch interrupt + ISR -> loop event ring (single core) =====
void IRAM_ATTR touchISR() {
  uint32_t us = (uint32_t)micros();
  bool pressed = digitalRead(TOUCH_PIN) == HIGH;
  portENTER_CRITICAL_ISR(&touchMux);
  touchIrqCount = touchIrqCount + 1;
  if ((uint32_t)(us - touchLastEdgeUs) < TOUCH_DEBOUNCE_US) {
    touchEdgeSkips = touchEdgeSkips + 1;
    portEXIT_CRITICAL_ISR(&touchMux);
    return;
  }
  uint8_t next = (uint8_t)((touchHead + 1) % TOUCH_RING_SIZE);
  if (next == touchTail) {
    touchDrops = touchDrops + 1;
  } else {
    touchRing[touchHead].ms = (uint32_t)millis();
    touchRing[touchHead].pressed = pressed ? 1 : 0;
    touchHead = next;
    touchLastEdgeUs = us;
  }
  portEXIT_CRITICAL_ISR(&touchMux);
}

bool peekTouchEvent(TouchEvent& out) {
  bool ok = false;
  portENTER_CRITICAL(&touchMux);
  if (touchTail != touchHead) {
    out.ms = touchRing[touchTail].ms;
    out.pressed = touchRing[touchTail].pressed;
    ok = true;
  }
  portEXIT_CRITICAL(&touchMux);
  return ok;
}

void popTouchEvent() {
  portENTER_CRITICAL(&touchMux);
  if (touchTail != touchHead)
    touchTail = (uint8_t)((touchTail + 1) % TOUCH_RING_SIZE);
  portEXIT_CRITICAL(&touchMux);
}

void enqueueTouchEvent(uint32_t ms, bool pressed) {
  portENTER_CRITICAL(&touchMux);
  uint8_t next = (uint8_t)((touchHead + 1) % TOUCH_RING_SIZE);
  if (next == touchTail) {
    touchDrops = touchDrops + 1;
  } else {
    touchRing[touchHead].ms = ms;
    touchRing[touchHead].pressed = pressed ? 1 : 0;
    touchHead = next;
  }
  portEXIT_CRITICAL(&touchMux);
}

uint8_t touchQueueUsed() {
  uint8_t used;
  portENTER_CRITICAL(&touchMux);
  used = (uint8_t)((touchHead + TOUCH_RING_SIZE - touchTail) % TOUCH_RING_SIZE);
  portEXIT_CRITICAL(&touchMux);
  return used;
}

// forward declarations (touch state machine)
void handleResolvedTaps(int n);
void flushPendingTaps();
void triggerLongPress(uint32_t ts);
void endLiveMode(bool logIt);

// focus/timer touch + screen helpers (defined below the gesture engine)
bool focusTouchContext();
void focusClearTapState();
void focusClearInputState();
void focusHandleSingleTap(uint32_t ts);
void focusHandleDoubleTap(uint32_t ts);
void focusHandleTripleTap(uint32_t ts);
void focusHandleLongPress(uint32_t ts);
void flushFocusTap(uint32_t now);
void focusWakeForUi(unsigned long now);
void focusShowTimerScreen(unsigned long now);
void focusReturnFaceScreen(unsigned long now);

// animation
Expression pose = EXPR_SMILE;
Expression pendingPose = EXPR_SMILE;
bool hasPending = false;
int blinkPhase = 0;            // 0 open, 1 closing, 2 opening
unsigned long blinkT0 = 0;
unsigned long nextBlinkAt = 0;
bool doubleBlinkArmed = false;
float gazeX = 0, gazeY = 0;
float gazeTX = 0, gazeTY = 0;
unsigned long nextSaccadeAt = 0;
unsigned long nextIdleAt = 0;
bool holdForever = false;
unsigned long holdUntil = 0;
unsigned long reactionUntil = 0;
unsigned long weatherOverlayUntil = 0;

// mood / bond (NVS)
int mood = 70;
int bond = 5;
uint32_t touches = 0;
uint32_t lastSeenEpoch = 0;
bool stateDirty = false;
unsigned long lastStateSave = 0;
unsigned long lastMoodDecay = 0;
bool offlineDecayDone = false;
Preferences prefs;

// events
EventType autoEvent = EVT_NONE;
bool hasForcedEvent = false;
EventType forcedEvent = EVT_NONE;

// weather
WeatherIcon weatherIcon = WI_NONE;      // currently shown (real or demo)
WeatherIcon realWeatherIcon = WI_NONE;  // last icon from a real weather fetch
bool weatherAvailable = false;
float temperature = 0;
int weatherCode = -1;
bool wifiWasConnected = false;
unsigned long lastWiFiAttempt = 0;
unsigned long lastWeatherUpdate = 0;
unsigned long weatherUpdatedAt = 0;   // millis of last successful fetch
bool netWorkerReady = false;
bool netBusy = false;                 // one background request at a time
uint8_t netBusyType = NET_TASK_NONE;

// WiFi credentials (NVS overrides compile-time secrets.h) + setup portal
char staSsid[33] = "";
char staPass[65] = "";
bool usingStoredCreds = false;
bool portalActive = false;            // setup AP + captive portal DNS are on
bool portalTrying = false;            // attempting to join a network from portal
bool portalAutoOpened = false;        // opened as a fallback, auto-closes on connect
bool portalSuppressed = false;        // user closed portal -> no auto re-open this boot
unsigned long portalTryStart = 0;
char portalTrySsid[33] = "";
char portalTryPass[65] = "";
String portalMessage = "Setup portal is off";
bool webServerStarted = false;
bool mdnsStarted = false;
unsigned long bootAt = 0;
unsigned long offlineSince = 0;       // start of current offline stretch (for portal fallback)
WebServer webServer(80);
DNSServer dnsServer;
struct ScanEntry { char ssid[33]; int8_t rssi; bool secure; };
ScanEntry scanList[SCAN_LIST_MAX];
uint8_t scanListCount = 0;
bool scanListValid = false;
unsigned long scanListAt = 0;
char scanError[48] = "";

// time cache
bool timeValid = false;
int curHour = -1, curMinute = -1, curWday = -1, curMon = -1, curMday = -1;
String clockStr = "--:--";
String dateStr = "--/--/----";
unsigned long lastTimeRefresh = 0;

// housekeeping
unsigned long lastActivity = 0;
unsigned long lastFrame = 0;
unsigned long loopLastAt = 0;
uint32_t loopMaxGapMs = 0;

// forward declarations
void saveState(bool force = false);
void showExpression(Expression e, const char* source);
void startReaction(Expression e, unsigned long ms);
void exitNightScreen();
void enterSleep(const char* reason);
void wakeUp();
void handleScanResult(const NetResult& res);
void startPortal(const char* reason, bool autoOpened);
bool stopPortalByUser();
bool startPortalTry(const String& ssid, const String& pass, String& err);
bool requestWiFiScan(String& err);
void setupWebServer();
void ensureWebServerStarted();
void printWebInfo();
void printHeapInfo();
bool parseLongStrict(const String& sIn, long& out);
void fillTimerJson(JsonObject o, unsigned long t);

// =====================================
// SMALL HELPERS
// =====================================
static inline int clampInt(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }

void addMood(int d) {
  int m = clampInt(mood + d, 0, 100);
  if (m != mood) { mood = m; stateDirty = true; }
}
void addBond(int d) {
  int b = clampInt(bond + d, 0, 100);
  if (b != bond) { bond = b; stateDirty = true; }
}

// =====================================
// PERSISTENCE (NVS)
// =====================================
void saveState(bool force) {
  if (!force && !stateDirty) return;
  time_t ep = time(nullptr);
  if (ep > 1700000000) lastSeenEpoch = (uint32_t)ep;
  prefs.putInt("mood", mood);
  prefs.putInt("bond", bond);
  prefs.putUInt("touches", touches);
  prefs.putUInt("lastSeen", lastSeenEpoch);
  stateDirty = false;
  lastStateSave = millis();
}

void loadState() {
  prefs.begin("pocket-sensei", false);
  mood = prefs.getInt("mood", 70);
  bond = prefs.getInt("bond", 5);
  touches = prefs.getUInt("touches", 0);
  lastSeenEpoch = prefs.getUInt("lastSeen", 0);
  mood = clampInt(mood, 0, 100);
  bond = clampInt(bond, 0, 100);
  Log.printf("State loaded: mood=%d bond=%d touches=%lu lastSeen=%lu\n",
                mood, bond, (unsigned long)touches, (unsigned long)lastSeenEpoch);
}

void applyOfflineDecay() {
  if (offlineDecayDone) return;
  time_t ep = time(nullptr);
  if (ep < 1700000000) return;
  offlineDecayDone = true;
  if (lastSeenEpoch > 1700000000 && (uint32_t)ep > lastSeenEpoch) {
    uint32_t hours = ((uint32_t)ep - lastSeenEpoch) / 3600;
    if (hours > 0) {
      uint32_t dec = hours > 40 ? 40 : hours;
      int before = mood;
      mood = clampInt(mood - (int)dec, 10, 100);
      if (mood != before) {
        stateDirty = true;
        Log.printf("Offline decay: %lu h away, mood %d -> %d\n", (unsigned long)hours, before, mood);
      }
    }
  }
  lastSeenEpoch = (uint32_t)ep;
  saveState(true);
}

// =====================================
// TIME / EVENTS
// =====================================
const char* eventName(EventType e) {
  switch (e) {
    case EVT_CHRISTMAS: return "Christmas";
    case EVT_NEWYEAR:   return "NewYear";
    case EVT_FRIDAY:    return "Friday";
    case EVT_MONDAY:    return "Monday";
    default:            return "none";
  }
}

EventType computeAutoEvent() {
  if (curMon == 11 && curMday == 25) return EVT_CHRISTMAS;
  if (curMon == 0 && curMday == 1) return EVT_NEWYEAR;
  if (curWday == 5) return EVT_FRIDAY;
  if (curWday == 1) return EVT_MONDAY;
  return EVT_NONE;
}

EventType effectiveEvent() { return hasForcedEvent ? forcedEvent : autoEvent; }

bool isNightHour() { return timeValid && (curHour >= 22 || curHour < 6); }

void refreshTimeCache() {
  struct tm t;
  if (!getLocalTime(&t, 5)) return;
  if (!timeValid) {
    timeValid = true;
    Log.printf("NTP synced: %02d-%02d-%04d %02d:%02d\n",
                  t.tm_mday, t.tm_mon + 1, t.tm_year + 1900, t.tm_hour, t.tm_min);
    applyOfflineDecay();
  }
  curHour = t.tm_hour;
  curMinute = t.tm_min;
  curWday = t.tm_wday;
  curMon = t.tm_mon;
  curMday = t.tm_mday;

  int h12 = t.tm_hour % 12;
  if (h12 == 0) h12 = 12;
  char buf[32];
  snprintf(buf, sizeof(buf), "%02d:%02d %s", h12, t.tm_min, t.tm_hour < 12 ? "AM" : "PM");
  clockStr = buf;
  snprintf(buf, sizeof(buf), "%02d-%02d-%04d", t.tm_mday, t.tm_mon + 1, t.tm_year + 1900);
  dateStr = buf;

  EventType prev = autoEvent;
  autoEvent = computeAutoEvent();
  if (autoEvent != prev) {
    Log.printf("Event: %s\n", eventName(autoEvent));
  }
}

// =====================================
// BLINK / POSE / IDLE ENGINE
// =====================================
void beginBlink() {
  if (blinkPhase != 0) return;
  blinkPhase = 1;
  blinkT0 = millis();
}

void requestPose(Expression e) {
  pendingPose = e;
  hasPending = true;
  if (blinkPhase == 0) beginBlink();
}

void gazeTargetRandom() {
  if (random(0, 100) < 42) { gazeTX = 0; gazeTY = 0; return; }  // glance back at you
  gazeTX = (float)random(-5, 6);
  gazeTY = (float)random(-3, 4);
}

void startReaction(Expression e, unsigned long ms) {
  unsigned long now = millis();
  holdForever = false;
  weatherOverlayUntil = 0;
  weatherIcon = realWeatherIcon;
  reactionUntil = now + ms;
  holdUntil = reactionUntil;
  requestPose(e);
  Log.printf("Reaction: %s (%lu ms)\n", expressionName(e), ms);
}

Expression pickIdlePose(unsigned long now) {
  (void)now;
  int hour = timeValid ? curHour : 12;
  bool night   = (hour >= 22 || hour < 6);
  bool morning = (hour >= 6 && hour < 11);
  bool evening = (hour >= 17 && hour < 22);
  int m = mood;

  static const Expression nightPool[]   = { EXPR_SLEEPY, EXPR_SLEEPY, EXPR_ZEN, EXPR_BORED, EXPR_THINKING, EXPR_SMILE, EXPR_ASLEEP };
  static const Expression morningPool[] = { EXPR_EXCITED, EXPR_HAPPY, EXPR_LAUGH, EXPR_SMILE, EXPR_CURIOUS, EXPR_WINK };
  static const Expression eveningPool[] = { EXPR_ZEN, EXPR_SMILE, EXPR_PROUD, EXPR_THINKING, EXPR_BORED, EXPR_HAPPY };
  static const Expression lowPool[]     = { EXPR_SAD, EXPR_BORED, EXPR_SLEEPY, EXPR_NEUTRAL, EXPR_THINKING, EXPR_ZEN };
  static const Expression midPool[]     = { EXPR_SMILE, EXPR_SMILE, EXPR_NEUTRAL, EXPR_CURIOUS, EXPR_THINKING, EXPR_HAPPY, EXPR_WINK, EXPR_BORED, EXPR_CUTE, EXPR_SUSPICIOUS };
  static const Expression highPool[]    = { EXPR_SMILE, EXPR_HAPPY, EXPR_HAPPY, EXPR_CUTE, EXPR_EXCITED, EXPR_WINK, EXPR_LOVE, EXPR_PROUD, EXPR_MISCHIEF, EXPR_CURIOUS, EXPR_LAUGH };

  if (night && random(0, 100) < 55)
    return nightPool[random(0, 7)];
  if (morning && m >= 55 && random(0, 100) < 40)
    return morningPool[random(0, 6)];
  if (evening && random(0, 100) < 30)
    return eveningPool[random(0, 6)];

  if (m < 35) return lowPool[random(0, 6)];
  if (m < 65) return midPool[random(0, 10)];
  return highPool[random(0, 11)];
}

int currentBlink(unsigned long now) {
  if (blinkPhase == 1) {
    int v = (int)((now - blinkT0) * 100UL / BLINK_CLOSE_MS);
    return v > 100 ? 100 : v;
  }
  if (blinkPhase == 2) {
    int v = 100 - (int)((now - blinkT0) * 100UL / BLINK_OPEN_MS);
    return v < 0 ? 0 : v;
  }
  return 0;
}

void updateAnimation(unsigned long now) {
  // --- blink state machine (pose swaps hide behind the closed lids) ---
  if (blinkPhase == 1) {
    if (now - blinkT0 >= BLINK_CLOSE_MS) {
      if (hasPending) { pose = pendingPose; hasPending = false; }
      blinkPhase = 2;
      blinkT0 = now;
    }
  } else if (blinkPhase == 2) {
    if (now - blinkT0 >= BLINK_OPEN_MS) {
      blinkPhase = 0;
      if (doubleBlinkArmed) { doubleBlinkArmed = false; nextBlinkAt = now + 120; }
      else nextBlinkAt = now + 2200 + (unsigned long)random(0, 3800);
      if (hasPending) beginBlink();
    }
  } else if (hasPending) {
    beginBlink();
  } else if (now >= nextBlinkAt) {
    beginBlink();
    if (random(0, 100) < 16) doubleBlinkArmed = true;   // occasional double blink
  }

  // --- eye saccades ---
  if (now >= nextSaccadeAt) {
    gazeTargetRandom();
    nextSaccadeAt = now + 1200 + (unsigned long)random(0, 2200);
  }
  gazeX += (gazeTX - gazeX) * 0.35f;
  gazeY += (gazeTY - gazeY) * 0.35f;

  // --- autonomous idle poses ---
  bool held = holdForever || now < holdUntil;
  if (!held && now >= nextIdleAt) {
    nextIdleAt = now + 2500 + (unsigned long)random(0, 3500);
    Expression next = pickIdlePose(now);
    if (next != pose || hasPending) requestPose(next);
  }
}

// =====================================
// NIGHT MODE / SLEEP
// =====================================
void enterNightScreen(bool forced) {
  unsigned long now = millis();
  if (sleeping) { sleeping = false; oled.setPowerSave(0); }
  nightScreen = true;
  if (forced) nightForced = true;
  oled.setContrast(deskBrightness() < BRIGHT_NIGHT ? deskBrightness() : BRIGHT_NIGHT);
  lastActivity = now;
  Log.printf("Night mode on (%s)\n", forced ? "forced" : "idle at night");
}

void exitNightScreen() {
  if (!nightScreen && !nightForced) return;
  nightScreen = false;
  nightForced = false;
  if (!sleeping) oled.setContrast(deskBrightness());
  Log.println("Night mode off");
}

void enterSleep(const char* reason) {
  if (sleeping) return;
  sleeping = true;
  saveState(true);
  endLiveMode(false);
  sleepCandidate = false;
  sleepArmed = false;
  sleepArmLoggedSec = -1;
  holdSoothingLevel = 0;
  longPressFired = false;
  tapPending = false;
  tapCount = 0;
  focusClearTapState();
  reactionUntil = 0;
  holdUntil = 0;
  nightScreen = false;
  nightForced = false;
  blinkPhase = 0;
  oled.setContrast(deskBrightness());
  oled.setPowerSave(1);
  Log.printf("Sleeping (%s)\n", reason);
}

void wakeUp() {
  if (!sleeping) return;
  unsigned long now = millis();
  sleeping = false;
  oled.setPowerSave(0);
  oled.setContrast(deskBrightness());
  nightScreen = false;
  nightForced = false;
  // stretch awake: WAKING pose for a moment, then back to idle
  holdForever = false;
  endLiveMode(false);
  sleepCandidate = false;
  sleepArmed = false;
  sleepArmLoggedSec = -1;
  holdSoothingLevel = 0;
  focusClearTapState();
  blinkPhase = 0;
  hasPending = false;
  pose = EXPR_WAKING;
  pendingPose = EXPR_WAKING;
  reactionUntil = now + 1600;
  holdUntil = reactionUntil;
  nextBlinkAt = now + 1800;
  lastActivity = now;
}

// =====================================
// WEATHER
// =====================================
const char* getWeatherText() {
  int c = weatherCode;
  if (c < 0) return "Weather";
  if (c == 0) return "Clear";
  if (c >= 1 && c <= 3) return "Cloudy";
  if (c >= 45 && c <= 48) return "Fog";
  if (c >= 51 && c <= 67) return "Rain";
  if (c >= 71 && c <= 77) return "Snow";
  if (c >= 80 && c <= 82) return "Showers";
  if (c >= 95) return "Storm";
  return "Weather";
}

WeatherIcon weatherIconFromCode(int c) {
  if (c < 0) return WI_NONE;
  if (c == 0) return WI_CLEAR;
  if (c >= 1 && c <= 3) return WI_CLOUDY;
  if (c >= 45 && c <= 48) return WI_FOG;
  if (c >= 51 && c <= 67) return WI_RAIN;
  if (c >= 71 && c <= 77) return WI_SNOW;
  if (c >= 80 && c <= 82) return WI_RAIN;
  if (c >= 95) return WI_STORM;
  return WI_CLOUDY;
}

Expression weatherReactionExpr(WeatherIcon wi) {
  switch (wi) {
    case WI_CLEAR:  return EXPR_HAPPY;
    case WI_CLOUDY: return EXPR_ZEN;
    case WI_RAIN:   return EXPR_SAD;
    case WI_SNOW:   return EXPR_COLD;
    case WI_STORM:  return EXPR_SCARED;
    case WI_FOG:    return EXPR_CONFUSED;
    default:        return EXPR_NEUTRAL;
  }
}

// Weather runs in the background network task (net_worker.cpp), so a slow
// HTTPS fetch never blocks the face loop, touch handling or the web server.
// Only one network job is in flight at a time; the loop owns all app state.
bool requestWeatherFetch(bool triggerReaction, bool manual) {
  if (!netWorkerReady) {
    if (manual) Log.println("Weather fetch FAILED (network worker not started)");
    return false;
  }
  if (WiFi.status() != WL_CONNECTED) {
    if (manual) {
      Log.println("Weather: no WiFi connection");
      Log.println("Weather fetch FAILED");
    }
    return false;
  }
  if (netBusy) {
    if (manual) Log.println("Weather: fetch already in progress");
    return false;
  }

  NetRequest req = {};
  req.type = NET_TASK_WEATHER;
  req.triggerReaction = triggerReaction ? 1 : 0;
  req.manual = manual ? 1 : 0;
  req.lat = LATITUDE;
  req.lon = LONGITUDE;

  netBusy = true;
  netBusyType = NET_TASK_WEATHER;
  if (!netWorkerSend(req)) {
    netBusy = false;
    netBusyType = NET_TASK_NONE;
    if (manual) Log.println("Weather fetch FAILED (request queue)");
    return false;
  }
  lastWeatherUpdate = millis();
  if (manual) Log.println("Weather fetch started (async)...");
  return true;
}

void handleWeatherResult(const NetResult& res) {
  if (res.ok) {
    temperature = res.temp;
    weatherCode = res.code;
    weatherAvailable = true;
    realWeatherIcon = weatherIconFromCode(weatherCode);
    weatherIcon = realWeatherIcon;
    weatherUpdatedAt = millis();
    Log.printf("Weather updated: %.1f C, code %d (%s)\n",
                  temperature, weatherCode, getWeatherText());
    if (res.triggerReaction) {
      unsigned long now = millis();
      Expression e = weatherReactionExpr(weatherIcon);
      startReaction(e, WEATHER_REACTION_MS);
      weatherOverlayUntil = now + WEATHER_REACTION_MS;
      // glance toward the weather icon in the top-right corner
      gazeTX = 4; gazeTY = -2;
      nextSaccadeAt = now + WEATHER_REACTION_MS;
      Log.printf("Weather reaction: %s + %s icon, %.0f C\n",
                    expressionName(e), getWeatherText(), temperature);
    }
    if (res.manual) Log.println("Weather fetch OK");
  } else {
    if (res.error[0]) Log.println(res.error);
    if (res.manual) Log.println("Weather fetch FAILED");
  }
}

// Drain results from the background network worker (never blocks).
void serviceNet() {
  NetResult res;
  while (netWorkerPoll(res)) {
    if (res.type == NET_TASK_WEATHER) handleWeatherResult(res);
    else if (res.type == NET_TASK_SCAN) handleScanResult(res);
    netBusy = false;
    netBusyType = NET_TASK_NONE;
  }
}

// =====================================
// SCREEN DRAWING
// =====================================
void drawInfoScreen() {
  oled.clearBuffer();

  oled.setFont(u8g2_font_5x8_tf);
  if (WiFi.status() == WL_CONNECTED) oled.drawStr(2, 8, "WiFi OK");
  else oled.drawStr(2, 8, "WiFi OFF");

  // mood / bond badge (top right)
  char mb[16];
  snprintf(mb, sizeof(mb), "M%d B%d", mood, bond);
  oled.setFont(u8g2_font_4x6_tf);
  int mw = oled.getStrWidth(mb);
  oled.drawStr(126 - mw, 8, mb);

  // large clock
  oled.setFont(u8g2_font_10x20_tf);
  int cw = oled.getStrWidth(clockStr.c_str());
  oled.drawStr((128 - cw) / 2, 34, clockStr.c_str());

  // date
  oled.setFont(u8g2_font_5x8_tf);
  int dw = oled.getStrWidth(dateStr.c_str());
  oled.drawStr((128 - dw) / 2, 45, dateStr.c_str());

  oled.drawHLine(0, 49, 128);

  // Use the full bottom row for the weather.
  if (weatherAvailable) {
    String wt = String(temperature, 1) + "C " + getWeatherText();
    oled.drawStr(2, 62, wt.c_str());
  } else oled.drawStr(2, 62, "Weather unavailable");
  oled.sendBuffer();
}

void drawFaceScreen(unsigned long now) {
  FaceContext ctx;
  ctx.expr = pose;
  ctx.gazeX = (int)lroundf(gazeX);
  ctx.gazeY = (int)lroundf(gazeY);
  ctx.blink = currentBlink(now);

  // micro-bob (livelier when laughing/excited, slow breathing while sleepy)
  float bobF = 1.0f * sinf((float)now / 1350.0f);
  if (pose == EXPR_LAUGH || pose == EXPR_EXCITED || pose == EXPR_EUPHORIC) {
    bobF += 1.5f * fabsf(sinf((float)now / 180.0f));
  } else if (pose == EXPR_ASLEEP || pose == EXPR_SLEEPY || pose == EXPR_ZEN || pose == EXPR_BLISS) {
    bobF = 0.8f * sinf((float)now / 2600.0f);
  }
  ctx.bob = (int)lroundf(bobF);

  // anti-burn-in drift: face slowly wanders by a pixel or two
  ctx.ox = (int)lroundf(1.6f * sinf((float)now / 17000.0f));
  ctx.oy = (int)lroundf(1.0f * sinf((float)now / 23000.0f + 1.3f));
  ctx.now = now;

  ctx.event = effectiveEvent();
  ctx.weatherIcon = weatherIcon;
  ctx.temp = temperature;
  ctx.hasWeather = weatherIcon != WI_NONE && now < weatherOverlayUntil;

  // sleep combo armed: show "Sleep in Ns" + progress bar so the hold is obvious
  if (sleepArmed && touchDown) {
    unsigned long held = now - touchDownAt;
    ctx.sleepArm = true;
    ctx.sleepProgress = (held >= HOLD_SLEEP_MS) ? 1.0f : (float)held / (float)HOLD_SLEEP_MS;
    ctx.sleepTenthsLeft = (held >= HOLD_SLEEP_MS) ? 0 : (int)((HOLD_SLEEP_MS - held + 99UL) / 100UL);
  }

  renderFace(ctx);
}

// =====================================
// GESTURES / REACTIONS
// =====================================
Expression targetExpression() { return hasPending ? pendingPose : pose; }

void showExpression(Expression e, const char* source) {
  unsigned long now = millis();
  if (sleeping) {
    sleeping = false;
    oled.setPowerSave(0);
    oled.setContrast(deskBrightness());
    nightScreen = false;
    nightForced = false;
  }
  if (nightScreen || nightForced) {
    nightScreen = false;
    nightForced = false;
    oled.setContrast(deskBrightness());
  }
  holdForever = true;
  holdUntil = 0;
  reactionUntil = 0;
  weatherOverlayUntil = 0;
  weatherIcon = realWeatherIcon;
  screenMode = SCREEN_FACE;
  lastActivity = now;
  endLiveMode(false);
  sleepCandidate = false;
  sleepArmed = false;
  sleepArmLoggedSec = -1;
  holdSoothingLevel = 0;
  longPressFired = false;
  tapPending = false;
  tapCount = 0;
  focusClearTapState();
  requestPose(e);
  Log.printf("Expression: %s (%d/%d) [%s]\n",
                expressionName(e), (int)e, (int)EXPR_COUNT, source);
}

void nextExpressionStep() {
  int idx = ((int)targetExpression() + 1) % (int)EXPR_COUNT;
  showExpression((Expression)idx, "next");
}

void resumeAuto() {
  unsigned long now = millis();
  if (sleeping) {
    sleeping = false;
    oled.setPowerSave(0);
    oled.setContrast(deskBrightness());
  }
  nightScreen = false;
  nightForced = false;
  oled.setContrast(deskBrightness());
  holdForever = false;
  holdUntil = 0;
  reactionUntil = 0;
  weatherOverlayUntil = 0;
  weatherIcon = realWeatherIcon;
  screenMode = SCREEN_FACE;
  lastActivity = now;
  endLiveMode(false);
  sleepCandidate = false;
  sleepArmed = false;
  sleepArmLoggedSec = -1;
  holdSoothingLevel = 0;
  longPressFired = false;
  tapPending = false;
  tapCount = 0;
  focusClearTapState();
  nextIdleAt = now + 600;
  nextSaccadeAt = now + 800;
  requestPose(EXPR_SMILE);
  Log.println("Auto idle mode");
}

void setLastGesture(const char* name) {
  lastGesture = name;
  lastGestureAt = (uint32_t)millis();
}

// ===== live tap escalation =====
// Rapid tapping: 4 angry -> 8 furious -> 12 enraged -> 16 livid
// Calm petting:   4 cute  -> 6 love    -> 10 bliss   -> 15 euphoric
int rapidLevelFor(int n) { return n >= 16 ? 4 : (n >= 12 ? 3 : (n >= 8 ? 2 : 1)); }
int calmLevelFor(int n)  { return n >= 15 ? 4 : (n >= 10 ? 3 : (n >= 6 ? 2 : 1)); }

const Expression kRapidExpr[4]   = { EXPR_ANGRY, EXPR_FURIOUS, EXPR_ENRAGED, EXPR_LIVID };
const unsigned long kRapidMs[4]  = { 2500, 3500, 4800, 6500 };
const char* const kRapidName[4]  = { "angry", "furious", "enraged", "livid" };

const Expression kCalmExpr[4]    = { EXPR_CUTE, EXPR_LOVE, EXPR_BLISS, EXPR_EUPHORIC };
const unsigned long kCalmMs[4]   = { 3000, 4500, 5500, 6500 };
const char* const kCalmGesture[4] = { "pats", "petting", "bliss", "euphoric" };

void endLiveMode(bool logIt) {
  if (liveMode == LIVE_NONE) return;
  if (logIt) {
    int idx = clampInt(liveLevel, 1, 4) - 1;
    Log.printf("Live %s ended at x%d (last level %s)\n",
                  liveMode == LIVE_RAPID ? "rapid" : "calm", liveTaps,
                  liveMode == LIVE_RAPID ? kRapidName[idx] : kCalmGesture[idx]);
  }
  liveMode = LIVE_NONE;
  liveTaps = 0;
  liveLevel = 0;
  liveEndAt = 0;
}

void applyLiveLevel(int level) {
  liveLevel = clampInt(level, 1, 4);
  int idx = liveLevel - 1;
  screenMode = SCREEN_FACE;
  lastActivity = millis();
  if (liveMode == LIVE_RAPID) {
    startReaction(kRapidExpr[idx], kRapidMs[idx]);
    setLastGesture(kRapidName[idx]);
    if (liveLevel == 1) {
      addMood(-3);
      Log.printf("Live rapid x%d - angry! keep tapping: x8 furious, x12 enraged, x16 livid\n", liveTaps);
    } else if (liveLevel == 2) {
      addMood(-4);
      Log.printf("Escalated x%d - FURIOUS! keep tapping: x12 enraged, x16 livid\n", liveTaps);
    } else if (liveLevel == 3) {
      addMood(-5);
      Log.printf("Escalated x%d - ENRAGED! keep tapping: x16 livid\n", liveTaps);
    } else {
      addMood(-6);
      Log.printf("Escalated x%d - LIVID!! (max anger)\n", liveTaps);
    }
  } else {
    startReaction(kCalmExpr[idx], kCalmMs[idx]);
    setLastGesture(kCalmGesture[idx]);
    if (liveLevel == 1) {
      addMood(3); addBond(2);
      Log.printf("Live calm x%d - gentle pats (cute)! keep tapping: x6 love, x10 bliss, x15 euphoric\n", liveTaps);
    } else if (liveLevel == 2) {
      addMood(3); addBond(1);
      Log.printf("Escalated x%d - petting (love, hearts)! keep tapping: x10 bliss, x15 euphoric\n", liveTaps);
    } else if (liveLevel == 3) {
      addMood(2); addBond(1);
      Log.printf("Escalated x%d - bliss! keep tapping: x15 euphoric\n", liveTaps);
    } else {
      addMood(2); addBond(1);
      Log.printf("Escalated x%d - EUPHORIC!! (max soothing)\n", liveTaps);
    }
  }
  stateDirty = true;
  saveState();
}

void enterLiveMode(LiveKind kind, int count, unsigned long avgGap) {
  liveMode = kind;
  liveTaps = count;
  liveLevel = 0;
  liveEndAt = lastTapAt + LIVE_END_MS;
  tapPending = false;
  tapCount = 0;
  touches += (uint32_t)liveTaps;
  stateDirty = true;
  Log.printf("Taps: x%d, avg gap %lu ms -> live %s (reacting now)\n",
                liveTaps, avgGap, kind == LIVE_RAPID ? "rapid" : "calm");
  applyLiveLevel(1);
}

// another tap arrived while live escalation is still active
void liveTapContinue(uint32_t ts) {
  liveTaps++;
  liveEndAt = ts + LIVE_END_MS;
  touches += 1;
  stateDirty = true;
  lastActivity = ts;
  int want = (liveMode == LIVE_RAPID) ? rapidLevelFor(liveTaps) : calmLevelFor(liveTaps);
  if (want > liveLevel) applyLiveLevel(want);
  else saveState();
}

// ===== hold-duration soothing =====
const Expression kSootheExpr[4]      = { EXPR_CUTE, EXPR_LOVE, EXPR_BLISS, EXPR_EUPHORIC };
const unsigned long kSootheLingerMs[4] = { 3000, 4500, 6000, 7500 };
const char* const kSootheName[4]     = { "cute", "love", "bliss", "euphoric" };
const char* const kSootheGesture[4]  = { "soothe-cute", "soothe-love", "soothe-bliss", "soothe-euphoric" };

int holdSoothingLevelFor(unsigned long held) {
  if (held >= SOOTH_L4_MS) return 4;
  if (held >= SOOTH_L3_MS) return 3;
  if (held >= SOOTH_L2_MS) return 2;
  return 1;
}

void applyHoldSoothingLevel(int lvl) {
  lvl = clampInt(lvl, 1, 4);
  holdSoothingLevel = lvl;
  unsigned long now = millis();
  holdForever = false;
  reactionUntil = 0;
  weatherOverlayUntil = 0;
  weatherIcon = realWeatherIcon;
  holdUntil = now + kSootheLingerMs[lvl - 1];   // refreshed while the finger stays down
  requestPose(kSootheExpr[lvl - 1]);
  setLastGesture(kSootheGesture[lvl - 1]);
}

void serviceHoldSoothing(unsigned long now, unsigned long held) {
  if (!longPressFired) return;
  int want = holdSoothingLevelFor(held);
  if (want > holdSoothingLevel) {
    applyHoldSoothingLevel(want);
    addMood(2);
    addBond(1);
    stateDirty = true;
    saveState();
    Log.printf("Soothing escalated L%d - %s (held %.1f s)\n",
                  want, kSootheName[want - 1], (double)held / 1000.0);
  }
  if (holdSoothingLevel >= 1 && holdSoothingLevel <= 4)
    holdUntil = now + kSootheLingerMs[holdSoothingLevel - 1];
}

void finishHoldSoothing(uint32_t ts, unsigned long held) {
  int lvl = clampInt(holdSoothingLevel, 1, 4);
  longPressFired = false;
  holdUntil = ts + kSootheLingerMs[lvl - 1];
  lastActivity = ts;
  Log.printf("Soothing released: %s after %.1f s (lingers %.1f s)\n",
                kSootheName[lvl - 1], (double)held / 1000.0,
                (double)kSootheLingerMs[lvl - 1] / 1000.0);
}

void triggerLongPress(uint32_t ts) {
  if (longPressFired) return;
  longPressFired = true;
  if (tapPending) flushPendingTaps();   // resolve any taps made before this hold
  sleepCandidate = false;
  sleepArmed = false;
  sleepArmLoggedSec = -1;
  endLiveMode(false);
  screenMode = SCREEN_FACE;
  holdSoothingLevel = 0;
  applyHoldSoothingLevel(1);
  addMood(3);
  addBond(1);
  touches += 1;
  stateDirty = true;
  saveState();
  lastActivity = ts;
  Log.println("Long press - soothing: cute (hold 2.5 s love, 5 s bliss, 8 s euphoric)");
}

void openDeskScreen(const char* page = "home");
void handleResolvedTaps(int n) {
  if (n <= 0) return;   // never treat an empty sequence as a gesture
  unsigned long avgGap = (n > 1) ? (lastTapAt - firstTapAt) / (unsigned long)(n - 1) : 0;
  Log.printf("Taps: x%d, avg gap %lu ms\n", n, avgGap);

  if (n == 1) {
    // single tap: toggle face <-> info (boop on returning to face)
    setLastGesture("single");
    holdForever = false;
    holdUntil = 0;
    reactionUntil = 0;
    if (screenMode == SCREEN_FACE) {
      screenMode = SCREEN_INFO;
      Log.println("Single tap - info screen");
    } else {
      screenMode = SCREEN_FACE;
      requestPose(EXPR_SMILE);
      Log.println("Single tap - face (boop)");
    }
    addMood(2);
    touches += 1;
    stateDirty = true;
  } else if (n == 2) {
    if (screenMode == SCREEN_INFO) {
      openDeskScreen();
      setLastGesture("desk-menu");
      return;
    }
    // double tap: affection reaction
    setLastGesture("double");
    screenMode = SCREEN_FACE;
    static const Expression loveSet[] = { EXPR_LOVE, EXPR_LOVE, EXPR_KISS, EXPR_WINK, EXPR_CUTE, EXPR_SHY };
    startReaction(loveSet[random(0, 6)], 4000);
    Log.println("Double tap - love reaction");
    addMood(5);
    addBond(2);
    touches += 2;
    stateDirty = true;
  } else if (n == 3) {
    // triple tap: next expression (steps through all 37)
    setLastGesture("triple");
    addMood(2);
    touches += 3;
    stateDirty = true;
    nextExpressionStep();
  } else {
    // safety net: normally live mode takes over on the 4th tap
    LiveKind kind = (avgGap < TAP_RAPID_MS) ? LIVE_RAPID : LIVE_CALM;
    enterLiveMode(kind, n, avgGap);
    return;
  }

  saveState();
}

void flushPendingTaps() {
  if (!tapPending) return;
  tapPending = false;
  int n = tapCount;
  tapCount = 0;
  handleResolvedTaps(n);   // pass the count explicitly (old bug read 0 here)
}

void applyDeskResult(DeskResult result) {
  deskTapPending = false;
  deskTapCount = 0;
  if (result == DESK_EXIT) screenMode = SCREEN_FACE;
  if (result == DESK_SHOW_TIMER) focusShowTimerScreen(millis());
  if (result == DESK_BRIGHTNESS && !sleeping && !nightScreen && !nightForced)
    oled.setContrast(deskBrightness());
  if (result == DESK_OPEN_PORTAL) {
    startPortal("device settings", false);
    String ip = portalActive ? WiFi.softAPIP().toString() : String("");
    deskPortalView(portalActive, PORTAL_SSID, ip.c_str());
  }
  if (result == DESK_CLOSE_PORTAL) {
    stopPortalByUser();
    deskOpen("settings");
  }
  lastActivity = millis();
  lastFrame = 0;
}
void openDeskScreen(const char* page) {
  if (sleeping) wakeUp();
  if (nightScreen || nightForced) exitNightScreen();
  focusClearInputState();
  if (touchDown) gestureConsumed = true;
  endLiveMode(false);
  sleepCandidate = false; sleepArmed = false;
  deskTapPending = false; deskTapCount = 0;
  deskOpen(page);
  screenMode = SCREEN_DESK;
  lastActivity = millis(); lastFrame = 0;
}
void flushDeskTap() {
  if (!deskTapPending) return;
  int count = deskTapCount;
  deskTapPending = false; deskTapCount = 0;
  if (screenMode != SCREEN_DESK || focusAlarmRinging() || focusRingActive()) return;
  if (count == 1) { deskNext(); lastFrame = 0; }
  else if (count == 2) applyDeskResult(deskSelect());
}

void onTouchPress(uint32_t ts) {
  if (deskTapPending && (int32_t)(ts - deskTapAt) > 0) flushDeskTap();
  // a previous tap sequence that timed out before this press resolves first
  if (!focusTouchContext() && tapPending && !touchDown && (int32_t)(ts - tapResolveAt) > 0)
    flushPendingTaps();

  touchDown = true;
  touchDownAt = ts;
  gestureConsumed = false;
  longPressFired = false;
  focusHoldFired = false;
  sleepCandidate = false;
  sleepArmed = false;
  sleepArmLoggedSec = -1;
  lastActivity = ts;

  if (sleeping) {
    wakeUp();
    gestureConsumed = true;      // waking tap must not toggle screens / trigger gestures
    setLastGesture("wake");
    Log.println("Touched - woke from sleep");
    return;
  }
  if (nightScreen || nightForced) {
    exitNightScreen();
    gestureConsumed = true;      // tap only exits night screen
    setLastGesture("night wake");
    Log.println("Night wake - night screen dismissed");
    return;
  }

  if (screenMode == SCREEN_REMINDER && !focusTouchContext()) return;
  if (screenMode == SCREEN_CAMERA && !focusTouchContext()) return;

  if (screenMode == SCREEN_CANVAS && !focusTouchContext()) {
    screenMode = SCREEN_FACE;
    lastFrame = 0;
    gestureConsumed = true;
    setLastGesture("canvas-hide");
    return;
  }

  if (screenMode == SCREEN_DESK && !focusTouchContext()) return;

  // Timer screen / ringing screens use their own tap state machine.
  if (focusTouchContext()) {
    if (focusTapPending && (int32_t)(ts - focusTapResolveAt) > 0) flushFocusTap(ts);
    return;
  }

  // Double tap + immediate third press: hold for 6.5 s to sleep.
  // A quick release (< SLEEP_ARM_MS) still counts as the third tap of a triple tap.
  if (tapPending && tapCount == 2 && (int32_t)(ts - tapResolveAt) <= 0) {
    sleepCandidate = true;
  }
}

void onTouchRelease(uint32_t ts) {
  if (!touchDown) return;        // spurious release without a press
  touchDown = false;
  uint32_t duration = ts - touchDownAt;
  lastTapDurationMs = duration;

  if (gestureConsumed) {
    gestureConsumed = false;
    return;                      // consumed by wake / night exit
  }

  if (screenMode == SCREEN_REMINDER && !focusTouchContext()) {
    if (duration >= LONG_PRESS_MS) reminderSnooze(activeReminder, ts);
    activeReminder = -1; screenMode = SCREEN_FACE;
    lastActivity = ts; lastFrame = 0;
    return;
  }
  if (screenMode == SCREEN_CAMERA && !focusTouchContext()) {
    cameraClear(); screenMode = SCREEN_FACE; lastActivity = ts; lastFrame = 0;
    return;
  }

  if (screenMode == SCREEN_DESK && !focusTouchContext()) {
    if (duration >= LONG_PRESS_MS) {
      deskTapPending = false; deskTapCount = 0;
      applyDeskResult(deskBack());
    } else {
      if (deskTapPending && (int32_t)(ts - deskTapAt) > 0) flushDeskTap();
      if (screenMode != SCREEN_DESK) return;
      deskTapPending = true;
      ++deskTapCount;
      deskTapAt = ts + TAP_GAP_MS;
      if (deskTapCount >= 2) flushDeskTap();
    }
    return;
  }

  // long press already handled on the timer / ring screen: swallow the release
  if (focusHoldFired) {
    focusHoldFired = false;
    return;
  }

  // --- timer screen / ringing screens: tap, double-tap, hold ---
  if (focusTouchContext()) {
    if (screenMode == SCREEN_TIMER && !focusAlarmRinging() && !focusRingActive() && duration >= LONG_PRESS_MS) {
      focusTapPending = false; focusTapCount = 0;
      if (duration >= TIMER_MENU_HOLD_MS) { openDeskScreen(); setLastGesture("desk-menu"); }
      return;
    }
    if (duration >= LONG_PRESS_MS) {
      focusTapPending = false;
      focusTapCount = 0;
      focusHandleLongPress(ts);
      lastActivity = ts;
      return;
    }
    if (focusTapPending && (int32_t)(ts - focusTapResolveAt) > 0) flushFocusTap(ts);
    if (!focusTapPending) {
      focusTapPending = true;
      focusTapCount = 0;
    }
    focusTapCount++;
    focusTapLastAt = ts;
    if (focusTapCount >= 3) {
      focusTapPending = false;
      focusTapCount = 0;
      focusHandleTripleTap(ts);
    } else {
      focusTapResolveAt = ts + (focusTapCount == 1 ? TAP_FIRST_GAP_MS : TAP_GAP_MS);
    }
    lastActivity = ts;
    return;
  }

  // --- third press after a double tap: quick release = triple, hold = sleep ---
  if (sleepCandidate) {
    sleepCandidate = false;
    if (duration < SLEEP_ARM_MS) {
      if (tapPending && tapCount == 2) {
        tapCount++;              // third tap of a triple tap
        lastTapAt = ts;
        tapResolveAt = ts + TAP_GAP_MS;
        lastActivity = ts;
      }
      return;
    }
    tapPending = false;
    tapCount = 0;
    if (duration >= HOLD_SLEEP_MS) {
      setLastGesture("sleep");
      enterSleep("double-tap + hold 6.5s");
      Log.println("Sleep: double-tap + hold 6.5 s - forced sleep");
    } else {
      holdUntil = 0;
      reactionUntil = 0;
      nextIdleAt = ts + 500;
      lastActivity = ts;
      sleepArmLoggedSec = -1;
      setLastGesture("sleep-cancel");
      Log.printf("Sleep cancelled - released after %.1f s (need full 6.5 s hold)\n", (double)duration / 1000.0);
    }
    return;
  }
  if (sleepArmed) {
    sleepArmed = false;
    if (duration >= HOLD_SLEEP_MS) {
      setLastGesture("sleep");
      enterSleep("double-tap + hold 6.5s");
      Log.println("Sleep: double-tap + hold 6.5 s - forced sleep");
    } else {
      holdUntil = 0;
      reactionUntil = 0;
      nextIdleAt = ts + 500;
      lastActivity = ts;
      sleepArmLoggedSec = -1;
      setLastGesture("sleep-cancel");
      Log.printf("Sleep cancelled - released after %.1f s (need full 6.5 s hold)\n", (double)duration / 1000.0);
    }
    return;
  }

  // --- long-press soothing ---
  if (longPressFired) {
    finishHoldSoothing(ts, duration);
    return;
  }
  if (duration >= LONG_PRESS_MS) {
    // the loop was busy during the hold: start + escalate now from the real duration
    triggerLongPress(ts);
    serviceHoldSoothing(millis(), duration);
    finishHoldSoothing(ts, duration);
    return;
  }

  // --- live escalation: another tap while rapid/calm mode is active ---
  if (liveMode != LIVE_NONE) {
    liveTapContinue(ts);
    return;
  }

  // --- ordinary tap counting (1..4 taps) ---
  if (tapPending && (int32_t)(ts - tapResolveAt) > 0) flushPendingTaps();
  if (!tapPending) {
    tapPending = true;
    tapCount = 0;
  }
  if (tapCount == 0) firstTapAt = ts;
  tapCount++;
  lastTapAt = ts;
  lastActivity = ts;

  if (tapCount >= 4) {
    // 4th tap: react immediately instead of waiting for silence
    unsigned long avgGap = (lastTapAt - firstTapAt) / (unsigned long)(tapCount - 1);
    LiveKind kind = (avgGap < TAP_RAPID_MS) ? LIVE_RAPID : LIVE_CALM;
    enterLiveMode(kind, tapCount, avgGap);
    return;
  }
  // Resolve a single tap faster (320 ms); allow a longer window after 2+
  // taps so triple taps and the double-tap + hold sleep combo are easy.
  unsigned long window = (tapCount == 1) ? TAP_FIRST_GAP_MS : TAP_GAP_MS;
  tapResolveAt = ts + window;
}

void serviceTouchHolds(unsigned long now) {
  if (!touchDown || gestureConsumed || sleeping) return;
  if (screenMode == SCREEN_DESK && !focusTouchContext()) return;
  if (screenMode == SCREEN_REMINDER && !focusTouchContext()) return;
  if (screenMode == SCREEN_CAMERA && !focusTouchContext()) return;
  unsigned long held = now - touchDownAt;

  // A timer hold opens tools. Ring holds retain their existing actions.
  if (focusTouchContext()) {
    if (screenMode == SCREEN_TIMER && !focusAlarmRinging() && !focusRingActive()) {
      if (held >= TIMER_MENU_HOLD_MS) {
        openDeskScreen();
        setLastGesture("desk-menu");
      }
      return;
    }
    if (held >= LONG_PRESS_MS && !focusHoldFired) {
      focusHoldFired = true;
      focusTapPending = false;
      focusTapCount = 0;
      focusHandleLongPress((uint32_t)now);
    }
    return;
  }

  // Third press after a double tap arms SLEEPY after 350 ms.
  if (sleepCandidate) {
    if (held >= HOLD_SLEEP_MS) {
      sleepCandidate = false;
      tapPending = false;
      tapCount = 0;
      gestureConsumed = true;
      setLastGesture("sleep");
      enterSleep("double-tap + hold 6.5s");
      Log.println("Sleep: double-tap + hold 6.5 s - forced sleep");
    } else if (held >= SLEEP_ARM_MS) {
      sleepCandidate = false;
      sleepArmed = true;
      tapPending = false;
      tapCount = 0;
      endLiveMode(false);
      holdForever = false;
      reactionUntil = 0;
      weatherOverlayUntil = 0;
      weatherIcon = realWeatherIcon;
      screenMode = SCREEN_FACE;
      holdUntil = now + (HOLD_SLEEP_MS - held) + 1000;   // keep SLEEPY visible while armed
      requestPose(EXPR_SLEEPY);
      setLastGesture("sleep-armed");
      sleepArmLoggedSec = (int)((HOLD_SLEEP_MS - held + 999UL) / 1000UL);
      Log.printf("Sleep armed - KEEP HOLDING %.1f s more to sleep (6.5 s total; watch the OLED countdown, release cancels)\n",
                    (double)(HOLD_SLEEP_MS - held) / 1000.0);
    }
    return;
  }
  if (sleepArmed) {
    holdUntil = now + 1500;
    if (held >= HOLD_SLEEP_MS) {
      sleepArmed = false;
      sleepArmLoggedSec = -1;
      gestureConsumed = true;
      setLastGesture("sleep");
      enterSleep("double-tap + hold 6.5s");
      Log.println("Sleep: double-tap + hold 6.5 s - forced sleep");
    } else {
      int left = (int)((HOLD_SLEEP_MS - held + 999UL) / 1000UL);
      if (left != sleepArmLoggedSec) {
        sleepArmLoggedSec = left;
        Log.printf("Sleep countdown: %d s left (keep holding)\n", left);
      }
    }
    return;
  }

  // hold-duration soothing: cute -> love -> bliss -> euphoric while held
  if (!longPressFired && held >= LONG_PRESS_MS) {
    triggerLongPress((uint32_t)now);
  }
  if (longPressFired) {
    serviceHoldSoothing(now, held);
  }
}

void handleTouch() {
  TouchEvent ev;
  while (peekTouchEvent(ev)) {
    unsigned long now = millis();
    if ((int32_t)(now - ev.ms) < 0) break;   // future event from sim, not due yet
    popTouchEvent();
    if (ev.pressed) onTouchPress(ev.ms);
    else onTouchRelease(ev.ms);
  }

  unsigned long now = millis();
  serviceTouchHolds(now);
  if (deskTapPending && !touchDown && (int32_t)(now - deskTapAt) >= 0) flushDeskTap();

  // end live tap escalation after a pause
  if (liveMode != LIVE_NONE && !touchDown && (int32_t)(now - liveEndAt) >= 0) {
    endLiveMode(true);
  }

  // resolve a pending 1..3 tap sequence after a short silence
  if (tapPending && !touchDown && (int32_t)(now - tapResolveAt) >= 0) {
    flushPendingTaps();
  }

  // resolve a pending focus-screen single tap after a short silence
  if (focusTapPending && !touchDown && (int32_t)(now - focusTapResolveAt) >= 0) {
    flushFocusTap((uint32_t)now);
  }
}

// =====================================
// FOCUS / TIMER INTEGRATION (screen, touch actions, ring tick)
// =====================================
bool focusTouchContext() {
  return focusAlarmRinging() || focusRingActive() || screenMode == SCREEN_TIMER;
}

void focusClearTapState() {
  focusTapPending = false;
  focusTapCount = 0;
  focusTapLastAt = 0;
  focusTapResolveAt = 0;
  focusHoldFired = false;
}

void focusClearInputState() {
  focusClearTapState();
  tapPending = false;
  tapCount = 0;
}

void focusWakeForUi(unsigned long now) {
  if (sleeping) {
    wakeUp();
    Log.println("Focus: woke OLED for timer");
  }
  if (nightScreen || nightForced) exitNightScreen();
  lastActivity = now;
}

void focusShowTimerScreen(unsigned long now) {
  focusWakeForUi(now);
  if (screenMode != SCREEN_TIMER) {
    screenMode = SCREEN_TIMER;
    Log.println("Focus: timer screen shown");
  }
  lastActivity = now;
  lastFrame = 0;   // redraw immediately on the next loop pass
}

void focusReturnFaceScreen(unsigned long now) {
  if (screenMode != SCREEN_TIMER) return;
  focusWakeForUi(now);
  screenMode = SCREEN_FACE;
  focusClearInputState();
  lastActivity = now;
  lastFrame = 0;
  Log.println("Focus: back to face");
}

bool focusUiStart(FocusKind kind, uint16_t minutes, unsigned long now) {
  if (!focusStart(kind, minutes, now)) return false;
  focusShowTimerScreen(now);
  return true;
}

// Dismiss whatever ring is active (alarm has priority over the focus ring).
// After a focus ring, the timer screen stays up showing the next phase ready;
// after an alarm the screen that was underneath comes back.
bool focusUiDismiss(unsigned long now, bool* wasAlarm = nullptr) {
  bool alarm = focusAlarmRinging();
  bool ok = focusDismissActiveRing(now, &alarm);
  if (!ok) return false;
  if (wasAlarm) *wasAlarm = alarm;
  if (!alarm) screenMode = SCREEN_TIMER;
  focusWakeForUi(now);
  lastFrame = 0;
  return true;
}

bool focusUiToggle(unsigned long now) {
  if (focusAlarmRinging() || focusRingActive()) return focusUiDismiss(now);
  bool wasIdle = !focusIsActive();
  if (!focusToggle(now)) return false;
  if (wasIdle || screenMode == SCREEN_TIMER) focusShowTimerScreen(now);
  else lastFrame = 0;
  return true;
}

bool focusUiReset(unsigned long now) {
  focusReset(now);
  if (screenMode == SCREEN_TIMER) focusReturnFaceScreen(now);
  return true;
}

// shared by single/double tap on a ringing screen
static void focusRingDismissTap(unsigned long now) {
  if (focusAlarmRinging()) {
    focusDismissAlarm(now);
    setLastGesture("alarm-dismiss");
  } else {
    focusDismissFocusRing(now);
    screenMode = SCREEN_TIMER;
    setLastGesture("timer-dismiss");
  }
  focusWakeForUi(now);
  lastFrame = 0;
}

void focusHandleSingleTap(uint32_t ts) {
  unsigned long now = (unsigned long)ts;
  touches += 1;
  stateDirty = true;
  lastActivity = now;
  if (focusAlarmRinging() || focusRingActive()) {
    focusRingDismissTap(now);
    return;
  }
  FocusSnapshot snap;
  focusSnapshot(now, snap);
  if (snap.status == FOCUS_RUNNING) {
    focusPause(now);
    setLastGesture("timer-pause");
  } else if (snap.status == FOCUS_PAUSED) {
    focusResume(now);
    setLastGesture("timer-resume");
  } else {
    focusStart(snap.kind, 0, now);
    setLastGesture("timer-start");
  }
  screenMode = SCREEN_TIMER;
  lastFrame = 0;
}

void focusHandleDoubleTap(uint32_t ts) {
  unsigned long now = (unsigned long)ts;
  touches += 1;
  stateDirty = true;
  lastActivity = now;
  if (focusAlarmRinging() || focusRingActive()) {
    focusRingDismissTap(now);
    return;
  }
  if (!focusSkip(now)) {
    setLastGesture("timer-skip-ignored");
    Log.println("Focus: skip ignored (only during a Pomodoro focus/break phase)");
    return;
  }
  setLastGesture("timer-skip");
  lastFrame = 0;
}

void focusHandleTripleTap(uint32_t ts) {
  unsigned long now = (unsigned long)ts;
  touches += 1;
  stateDirty = true;
  if (focusAlarmRinging() || focusRingActive()) {
    focusRingDismissTap(now);
    return;
  }
  focusReturnFaceScreen(now);
  setLastGesture("timer-hide");
}

void focusHandleLongPress(uint32_t ts) {
  unsigned long now = (unsigned long)ts;
  touches += 1;
  stateDirty = true;
  lastActivity = now;
  if (focusAlarmRinging()) {
    if (focusSnoozeAlarm(now)) setLastGesture("alarm-snooze");
    lastFrame = 0;
    return;
  }
  focusReset(now);
  setLastGesture("timer-reset");
  if (screenMode == SCREEN_TIMER) focusReturnFaceScreen(now);
  else lastFrame = 0;
}

void flushFocusTap(uint32_t now) {
  if (!focusTapPending) return;
  int count = focusTapCount;
  focusTapPending = false;
  focusTapCount = 0;
  if (count == 1) focusHandleSingleTap(now);
  else if (count == 2) focusHandleDoubleTap(now);
}

// Runs every loop: phase countdown, ring start/timeout, snooze and daily alarms.
// Rising ring edges wake the OLED, force the timer/ring display and keep the
// device awake while a ring is sounding.
void serviceFocus(unsigned long now) {
  bool prevAlarm = focusWasAlarmRinging;
  bool prevRing = focusWasFocusRing;
  time_t ep = time(nullptr);
  uint32_t epoch = (ep > 1700000000) ? (uint32_t)ep : 0u;
  focusTick(now, timeValid, epoch, curHour, curMinute, curWday);
  bool alarm = focusAlarmRinging();
  bool ring = focusRingActive();

  if ((alarm && !prevAlarm) || (ring && !prevRing)) {
    deskTapPending = false; deskTapCount = 0;
    focusWakeForUi(now);
    // A focus ring shows the timer screen; an alarm ring overlays whatever
    // screen was underneath (face / info / timer) and reveals it again later.
    if (ring && !alarm) screenMode = SCREEN_TIMER;
    focusClearTapState();
    setLastGesture(alarm ? "alarm-ring" : "timer-ring");
    lastFrame = 0;
  }
  if (alarm || ring) lastActivity = now;
  if (prevAlarm && !alarm) {
    lastActivity = now;
    lastFrame = 0;
  }
  if (prevRing && !ring) {
    // ring dismissed or timed out: the timer screen shows the next phase ready
    if (!alarm && screenMode != SCREEN_TIMER && focusIsActive()) screenMode = SCREEN_TIMER;
    lastActivity = now;
    lastFrame = 0;
  }
  focusWasAlarmRinging = alarm;
  focusWasFocusRing = ring;
}

// =====================================
// SERIAL TEST CLI
// =====================================
void printTouchDebug() {
  uint32_t irq, drops, skips;
  portENTER_CRITICAL(&touchMux);
  irq = touchIrqCount;
  drops = touchDrops;
  skips = touchEdgeSkips;
  portEXIT_CRITICAL(&touchMux);
  uint8_t used = touchQueueUsed();
  unsigned long now = millis();
  Log.printf("touch: pin=%d down=%d pending=%d taps=%d ring=%u irq=%lu dropped=%lu skipped=%lu\n",
                digitalRead(TOUCH_PIN) == HIGH ? 1 : 0, touchDown ? 1 : 0,
                tapPending ? 1 : 0, tapCount, used,
                (unsigned long)irq, (unsigned long)drops, (unsigned long)skips);
  Log.printf("touch: lastGesture=%s (%lu s ago) lastTapLen=%lu ms\n",
                lastGesture, lastGestureAt ? (now - lastGestureAt) / 1000UL : 0UL,
                (unsigned long)lastTapDurationMs);
  Log.printf("touch: live=%s x%d lvl=%d sleepCand=%d sleepArmed=%d sootheLvl=%d\n",
                liveMode == LIVE_RAPID ? "rapid" : (liveMode == LIVE_CALM ? "calm" : "none"),
                liveTaps, liveLevel, sleepCandidate ? 1 : 0, sleepArmed ? 1 : 0, holdSoothingLevel);
  Log.printf("touch: timer screen=%d ringing=%d focusCtx=%d focusTapPending=%d focusTapCount=%d focusHoldFired=%d\n",
                screenMode == SCREEN_TIMER ? 1 : 0, (focusAlarmRinging() || focusRingActive()) ? 1 : 0,
                focusTouchContext() ? 1 : 0, focusTapPending ? 1 : 0, focusTapCount,
                focusHoldFired ? 1 : 0);
}

// queue synthetic press/release edges into the same ring the ISR uses
void scheduleSimTaps(int taps, unsigned long periodMs) {
  uint32_t base = (uint32_t)millis() + 40;
  for (int i = 0; i < taps; i++) {
    uint32_t pressAt = base + (uint32_t)(i * periodMs);
    enqueueTouchEvent(pressAt, true);
    enqueueTouchEvent(pressAt + (uint32_t)SIM_TAP_LEN_MS, false);
  }
  Log.printf("Sim: queued %d tap(s), %lu ms apart\n", taps, periodMs);
}

// =====================================
// SHARED COMMAND ACTIONS (CLI + web API)
// =====================================
// Queue a synthetic gesture into the same touch ring the ISR feeds.
// Returns 1 = accepted, 0 = ignored because touch is busy, -1 = unknown
// gesture. Serial output is identical to the Phase 1 CLI.
int runSimGesture(const String& argRaw, String* reasonOut = nullptr) {
  String arg = argRaw;
  arg.trim();
  arg.toLowerCase();
  if (touchDown) {
    if (reasonOut) *reasonOut = "Touch input is currently down";
    Log.println("Sim ignored: touch input is currently down");
    return 0;
  }
  if (touchQueueUsed() > 0) {
    if (reasonOut) *reasonOut = "Touch events are still queued (try again in a second)";
    Log.println("Sim ignored: touch events are still queued (try again in a second)");
    return 0;
  }
  if (tapPending) flushPendingTaps();
  if (focusTapPending) { focusTapPending = false; focusTapCount = 0; }
  endLiveMode(false);
  if (sleeping) {
    wakeUp();
    Log.println("Sim: woke device first");
  }
  if (nightScreen || nightForced) {
    exitNightScreen();
    Log.println("Sim: exited night mode first");
  }
  // On the timer screen or a ringing screen the simulated taps drive the
  // focus controls instead of the face gestures, so keep the screen as it is.
  if (!focusTouchContext()) screenMode = SCREEN_FACE;
  if (arg == "tap") {
    scheduleSimTaps(1, 0);
  } else if (arg == "double") {
    scheduleSimTaps(2, 180);
  } else if (arg == "triple") {
    scheduleSimTaps(3, 180);
  } else if (arg == "pats") {
    scheduleSimTaps(4, 240);      // live calm x4 -> cute
  } else if (arg == "pet") {
    scheduleSimTaps(6, 240);      // x4 cute -> x6 love
  } else if (arg == "bliss") {
    scheduleSimTaps(10, 240);     // x4 cute -> x6 love -> x10 bliss
  } else if (arg == "euphoric") {
    scheduleSimTaps(15, 240);     // x15 euphoric (max soothing)
  } else if (arg == "rapid") {
    scheduleSimTaps(5, 200);      // live rapid x4 -> angry
  } else if (arg == "furious") {
    scheduleSimTaps(8, 190);      // x4 angry -> x8 furious
  } else if (arg == "enraged") {
    scheduleSimTaps(12, 180);     // x4 angry -> x8 furious -> x12 enraged
  } else if (arg == "livid") {
    scheduleSimTaps(16, 170);     // ... -> x16 livid (max anger)
  } else if (arg == "long") {
    uint32_t base = (uint32_t)millis() + 40;
    enqueueTouchEvent(base, true);
    enqueueTouchEvent(base + 900, false);
    Log.println("Sim: long press (held 0.9 s -> cute soothing, then lingers)");
  } else if (arg == "soothe") {
    // held past 10 s on purpose: hold soothing must never sleep (sleep needs double tap + hold)
    uint32_t base = (uint32_t)millis() + 40;
    enqueueTouchEvent(base, true);
    enqueueTouchEvent(base + 10500, false);
    Log.println("Sim: hold 10.5 s (cute -> love -> bliss -> euphoric; stays soothing past 10 s, never sleeps)");
  } else if (arg == "cancel") {
    // double tap + third press held 1.5 s then released: sleep cancelled
    uint32_t base = (uint32_t)millis() + 40;
    for (int i = 0; i < 2; i++) {
      uint32_t pressAt = base + (uint32_t)(i * 180);
      enqueueTouchEvent(pressAt, true);
      enqueueTouchEvent(pressAt + (uint32_t)SIM_TAP_LEN_MS, false);
    }
    uint32_t holdAt = base + 360;
    enqueueTouchEvent(holdAt, true);
    enqueueTouchEvent(holdAt + 1500, false);
    Log.println("Sim: double tap + hold third press 1.5 s then release (sleep cancelled)");
  } else if (arg == "sleep") {
    // Double tap, then hold the third press past the sleep threshold.
    uint32_t base = (uint32_t)millis() + 40;
    for (int i = 0; i < 2; i++) {
      uint32_t pressAt = base + (uint32_t)(i * 180);
      enqueueTouchEvent(pressAt, true);
      enqueueTouchEvent(pressAt + (uint32_t)SIM_TAP_LEN_MS, false);
    }
    uint32_t holdAt = base + 360;   // 180 ms after 2nd press, inside the 380 ms window
    enqueueTouchEvent(holdAt, true);
    enqueueTouchEvent(holdAt + HOLD_SLEEP_MS + 250UL, false);
    Log.println("Sim: double tap + hold third press 6.75 s (sleeps at 6.5 s; send wake or tap to wake)");
  } else {
    if (reasonOut) *reasonOut = "Unknown sim gesture";
    Log.println("Usage: sim <tap|double|triple|pats|pet|bliss|euphoric|rapid|furious|enraged|livid|long|soothe|cancel|sleep>");
    return -1;
  }
  return 1;
}

// Force (or clear) the date-event overlay. Returns false for unknown names;
// the caller decides whether to print the CLI usage line.
bool applyEventOverride(const String& arg) {
  if (arg == "auto") {
    hasForcedEvent = false;
    Log.printf("Event override cleared; auto event = %s\n", eventName(autoEvent));
  } else if (arg == "off" || arg == "none") {
    hasForcedEvent = true;
    forcedEvent = EVT_NONE;
    Log.println("Event overlay: off");
  } else if (arg == "christmas" || arg == "xmas") {
    hasForcedEvent = true;
    forcedEvent = EVT_CHRISTMAS;
    Log.println("Event overlay: Christmas (Santa hat)");
  } else if (arg == "newyear" || arg == "new-year" || arg == "new_year") {
    hasForcedEvent = true;
    forcedEvent = EVT_NEWYEAR;
    Log.println("Event overlay: New Year (fireworks)");
  } else if (arg == "friday") {
    hasForcedEvent = true;
    forcedEvent = EVT_FRIDAY;
    Log.println("Event overlay: Friday (Fri-yay!)");
  } else if (arg == "monday") {
    hasForcedEvent = true;
    forcedEvent = EVT_MONDAY;
    Log.println("Event overlay: Monday (Ugh, Mon)");
  } else {
    return false;
  }
  lastActivity = millis();
  return true;
}

// Turn the forced night screen on, or clear the night screen. Log strings
// match the Phase 1 'night' command.
void setNightForced(bool on) {
  if (on) {
    enterNightScreen(true);
  } else {
    if (nightScreen || nightForced) {
      nightScreen = false;
      nightForced = false;
      if (!sleeping) oled.setContrast(deskBrightness());
      Log.println("Night mode off");
    } else {
      Log.println("Night mode already off");
    }
    lastActivity = millis();
  }
}

void setMoodValue(int v) {
  mood = clampInt(v, 0, 100);
  stateDirty = true;
  saveState(true);
  Log.printf("Mood set to %d\n", mood);
}

void setBondValue(int v) {
  bond = clampInt(v, 0, 100);
  stateDirty = true;
  saveState(true);
  Log.printf("Bond set to %d\n", bond);
}

void resetProgress() {
  mood = 70;
  bond = 5;
  touches = 0;
  stateDirty = true;
  saveState(true);
  Log.println("Reset: mood=70 bond=5 touches=0");
}

// =====================================
// FOCUS / ALARM CLI
// =====================================
static int splitTokens(const String& s, String* out, int maxTok) {
  int n = 0, start = 0;
  while (start < (int)s.length() && n < maxTok) {
    int sp = s.indexOf(' ', start);
    String tok = (sp < 0) ? s.substring(start) : s.substring(start, sp);
    tok.trim();
    if (tok.length() > 0) out[n++] = tok;
    if (sp < 0) break;
    start = sp + 1;
  }
  return n;
}

static const char* timerScreenName() {
  if (focusAlarmRinging()) return "ALARM";
  if (nightScreen) return "NIGHT";
  if (screenMode == SCREEN_TIMER || focusRingActive()) return "TIMER";
  if (screenMode == SCREEN_REMINDER) return "REMINDER";
  if (screenMode == SCREEN_CAMERA) return "CAMERA";
  if (screenMode == SCREEN_DESK) return "TOOLS";
  if (screenMode == SCREEN_CANVAS) return "CANVAS";
  return screenMode == SCREEN_INFO ? "INFO" : "FACE";
}

void printTimerStatus() {
  unsigned long now = millis();
  FocusSnapshot s;
  focusSnapshot(now, s);
  char rem[12], tot[12], next[12];
  focusFormatMs(s.remainingMs, rem, sizeof(rem));
  focusFormatMs(s.totalMs, tot, sizeof(tot));
  focusFormatMs(s.nextTotalMs, next, sizeof(next));
  const FocusSettings& cfg = focusSettings();
  Log.printf("timer: %s/%s %s %s left of %s (round %u/%u, completed %u)\n",
                focusKindName(s.kind), focusPhaseName(s.phase), focusStatusName(s.status),
                rem, tot, (unsigned)s.round, (unsigned)s.rounds, (unsigned)s.completedWork);
  Log.printf("timer: next=%s %s | ringSecLeft=%lu | alarmRinging=%d snoozed=%d id=%d \"%s\" %s | screen=%s\n",
                s.nextPhaseLabel, next, (unsigned long)s.ringSecLeft,
                s.alarmRinging ? 1 : 0, s.alarmSnoozed ? 1 : 0, (int)s.alarmId,
                s.alarmLabel, s.alarmTime, timerScreenName());
  Log.printf("timer: settings work=%u short=%u long=%u rounds=%u timer=%u\n",
                (unsigned)cfg.workMin, (unsigned)cfg.shortBreakMin, (unsigned)cfg.longBreakMin,
                (unsigned)cfg.roundsBeforeLong, (unsigned)cfg.timerMin);
}

void runTimerCli(const String& arg) {
  String tok[8];
  int n = splitTokens(arg, tok, 8);
  String sub = (n > 0) ? tok[0] : String("status");
  unsigned long now = millis();

  if (sub == "status") {
    printTimerStatus();
  } else if (sub == "start") {
    FocusKind kind = FOCUS_KIND_POMODORO;
    int minutes = 0;
    bool haveMin = false;
    int i = 1;
    if (i < n) {
      if (tok[i] == "pomodoro" || tok[i] == "focus") { kind = FOCUS_KIND_POMODORO; i++; }
      else if (tok[i] == "timer") { kind = FOCUS_KIND_TIMER; i++; }
    }
    if (i < n) {
      long v;
      if (!parseLongStrict(tok[i], v)) {
        Log.println("Usage: timer start [pomodoro|timer] [minutes 1-180]");
        return;
      }
      minutes = (int)v;
      haveMin = true;
      i++;
      if (i == 2) kind = FOCUS_KIND_TIMER;   // 'timer start 5' = 5-minute countdown
    }
    if (kind == FOCUS_KIND_TIMER && haveMin) {
      if (minutes < 1 || minutes > 180 || !focusUiStart(kind, (uint16_t)minutes, now)) {
        Log.println("Timer: minutes must be 1-180");
        return;
      }
    } else if (haveMin) {
      Log.println("Timer: minutes are only used with the 'timer' mode (timer start timer <minutes>)");
      return;
    } else if (!focusUiStart(kind, 0, now)) {
      Log.println("Timer: could not start");
      return;
    }
    printTimerStatus();
  } else if (sub == "pause") {
    if (!focusPause(now)) Log.println("Timer: not running");
    else if (screenMode == SCREEN_TIMER) lastFrame = 0;
    printTimerStatus();
  } else if (sub == "resume") {
    if (!focusResume(now)) Log.println("Timer: not paused");
    else if (screenMode == SCREEN_TIMER) lastFrame = 0;
    printTimerStatus();
  } else if (sub == "toggle") {
    if (!focusUiToggle(now)) Log.println("Timer: could not toggle");
    printTimerStatus();
  } else if (sub == "reset") {
    focusUiReset(now);
    printTimerStatus();
  } else if (sub == "skip") {
    if (!focusSkip(now)) Log.println("Timer: skip ignored (only during a Pomodoro phase)");
    else lastFrame = 0;
    printTimerStatus();
  } else if (sub == "dismiss") {
    bool wasAlarm = false;
    if (!focusUiDismiss(now, &wasAlarm)) Log.println("Timer: nothing is ringing");
    printTimerStatus();
  } else if (sub == "snooze") {
    if (!focusSnoozeAlarm(now)) Log.println("Timer: no alarm is ringing");
    printTimerStatus();
  } else if (sub == "show") {
    focusShowTimerScreen(now);
    printTimerStatus();
  } else if (sub == "hide") {
    if (focusAlarmRinging() || focusRingActive()) Log.println("Timer: dismiss the ring first");
    else focusReturnFaceScreen(now);
    printTimerStatus();
  } else if (sub == "set") {
    long vals[5] = { -1, -1, -1, -1, -1 };
    if (n < 5) {
      Log.println("Usage: timer set <workMin> <shortBreakMin> <longBreakMin> <rounds> [timerMin]");
      return;
    }
    for (int k = 1; k < n && k <= 5; k++) {
      if (!parseLongStrict(tok[k], vals[k - 1]) || vals[k - 1] < 1 || vals[k - 1] > 180) {
        Log.printf("Timer: '%s' must be an integer from 1 to 180\n", tok[k].c_str());
        return;
      }
    }
    char err[96];
    if (!focusUpdateConfig((int)vals[0], (int)vals[1], (int)vals[2], (int)vals[3], (int)vals[4], err, sizeof(err))) {
      Log.printf("Timer: %s\n", err);
      return;
    }
    printTimerStatus();
  } else {
    Log.println("Usage: timer [status|start [pomodoro|timer] [minutes]|pause|resume|toggle|reset|skip|dismiss|snooze|show|hide|set W S L R [T]]");
  }
}

void runAlarmCli(const String& arg) {
  String tok[10];
  int n = splitTokens(arg, tok, 10);
  String sub = (n > 0) ? tok[0] : String("list");
  unsigned long now = millis();

  if (sub == "list" || sub == "status") {
    const FocusAlarm* a = focusAlarms();
    int count = 0;
    for (int i = 0; i < FOCUS_MAX_ALARMS; i++) {
      if (!a[i].used) continue;
      char tm[8], days[48];
      focusFormatAlarmTime(a[i], tm, sizeof(tm));
      focusFormatDays(a[i].daysMask, days, sizeof(days));
      Log.printf("alarm #%d: %s %s \"%s\" [%s]\n", i + 1, tm, days,
                    a[i].label[0] ? a[i].label : "-", a[i].enabled ? "on" : "off");
      count++;
    }
    Log.printf("alarms: %d/%u used%s\n", count, (unsigned)FOCUS_MAX_ALARMS,
                  focusAlarmRinging() ? " (RINGING)" : "");
    if (count == 0) Log.println("alarm: none saved (add: alarm add HH:MM days [label])");
  } else if (sub == "add") {
    if (n < 3) {
      Log.println("Usage: alarm add HH:MM <daily|weekdays|weekends|sun,mon,...> [label]");
      return;
    }
    int colon = tok[1].indexOf(':');
    long hh = -1, mm = -1;
    if (colon <= 0 || colon >= (int)tok[1].length() - 1 ||
        !parseLongStrict(tok[1].substring(0, colon), hh) ||
        !parseLongStrict(tok[1].substring(colon + 1), mm) ||
        hh < 0 || hh > 23 || mm < 0 || mm > 59) {
      Log.println("Alarm: time must be HH:MM (24-hour, 00:00-23:59)");
      return;
    }
    uint8_t mask = 0;
    if (!focusParseDays(tok[2].c_str(), mask)) {
      Log.println("Alarm: days must be daily, weekdays, weekends or sun,mon,tue,wed,thu,fri,sat");
      return;
    }
    String label;
    for (int k = 3; k < n; k++) {
      if (label.length()) label += " ";
      label += tok[k];
      if (label.length() > 16) break;
    }
    char err[96];
    int id = focusAlarmUpsert(0, (uint8_t)hh, (uint8_t)mm, mask, label.c_str(), true, err, sizeof(err));
    if (id < 0) Log.printf("Alarm: %s\n", err);
    else Log.printf("alarm: #%d saved\n", id);
  } else {
    long idv = 0;
    if (n < 2 || !parseLongStrict(tok[1], idv) || idv < 1 || idv > FOCUS_MAX_ALARMS) {
      Log.println("Usage: alarm [list|add HH:MM days [label]|del <id>|on <id>|off <id>|enable <id>|disable <id>|test <id>]");
      return;
    }
    int id = (int)idv;
    if (sub == "del" || sub == "delete" || sub == "rm") {
      if (!focusAlarmDelete(id)) Log.printf("Alarm: #%d not found\n", id);
    } else if (sub == "on" || sub == "enable") {
      if (!focusAlarmSetEnabled(id, true)) Log.printf("Alarm: #%d not found\n", id);
    } else if (sub == "off" || sub == "disable") {
      if (!focusAlarmSetEnabled(id, false)) Log.printf("Alarm: #%d not found\n", id);
      else if (screenMode == SCREEN_TIMER) lastFrame = 0;
    } else if (sub == "test") {
      if (!focusAlarmTest(id, now)) Log.printf("Alarm: #%d not found\n", id);
    } else {
      Log.println("Usage: alarm [list|add HH:MM days [label]|del <id>|on <id>|off <id>|enable <id>|disable <id>|test <id>]");
    }
  }
}

void printHelp() {
  Log.println();
  Log.println("Pocket Sensei Phase 1 - serial commands:");
  Log.println("  help                        this help");
  Log.println("  list                        list all 37 expressions");
  Log.println("  show <n|name>               hold one expression (e.g. show 6, love, or just 6)");
  Log.println("  next                        next expression in the list");
  Log.println("  face | auto                 back to autonomous idle faces");
  Log.println("  info                        runtime state (pose, blink, mood, touch, wifi...)");
  Log.println("  stats                       mood / bond / touches");
  Log.println("  touch                       touch diagnostics (pin, IRQ count, queue, live state, last gesture)");
  Log.println("  sim <gesture>               test gestures without the pad (same event queue):");
  Log.println("                              tap, double, triple, cancel");
  Log.println("                              pats, pet, bliss, euphoric  (calm live escalation)");
  Log.println("                              rapid, furious, enraged, livid  (anger escalation)");
  Log.println("                              long, soothe  (hold-duration soothing)");
  Log.println("                              sleep  (double tap + hold third press 6.5 s)");
  Log.println("  mood <0-100>                set mood");
  Log.println("  bond <0-100>                set bond");
  Log.println("  weather                     fetch weather now in the background + trigger reaction");
  Log.println("  event <christmas|newyear|friday|monday|off|auto>");
  Log.println("  icon <clear|cloudy|rain|snow|storm|fog|off>  weather reaction demo");
  Log.println("  night on | night off        force night screen on/off");
  Log.println("  sleep | wake                force OLED sleep / wake");
  Log.println("  timer [status]              focus timer state, next phase and settings");
  Log.println("  timer start [pomodoro|timer] [minutes]  start a Pomodoro cycle or countdown");
  Log.println("  timer pause|resume|toggle|reset|skip|show  timer controls (skip = Pomodoro only)");
  Log.println("  timer dismiss|snooze        dismiss a ring / snooze the ringing alarm 5 min");
  Log.println("  timer set <work> <short> <long> <rounds> [timerMin]  custom durations");
  Log.println("  alarm [list]                list saved daily alarms");
  Log.println("  alarm add HH:MM <daily|weekdays|weekends|sun,mon,...> [label]");
  Log.println("  alarm del|on|off|test <id>  delete / enable / disable / ring an alarm now");
  Log.println("  reset                       reset mood=70 bond=5 touches=0");
  Log.println("  web                         web dashboard URL, mDNS and portal status");
  Log.println("  portal [on|off]             open/close WiFi setup portal (AP: Pocket-Sensei-Setup)");
  Log.println("  wifi reset                  forget saved WiFi credentials and reboot");
  Log.println("  heap                        free heap, worker stack and max loop gap");
  Log.println();
}

void printExprList() {
  Log.printf("Expressions (%d):\n", (int)EXPR_COUNT);
  for (int i = 0; i < (int)EXPR_COUNT; i++) {
    Log.printf("  %2d  %s\n", i, expressionName((Expression)i));
  }
}

void printStats() {
  Log.printf("stats: mood=%d bond=%d touches=%lu lastSeen=%lu\n",
                mood, bond, (unsigned long)touches, (unsigned long)lastSeenEpoch);
}

// Where the active station credentials came from, for logs and /api/status.
static const char* credsSourceName() {
#ifdef ESPHUB_APP
  return usingStoredCreds ? "nvs" : "none";   // EspHub build: no secrets.h
#else
  return usingStoredCreds ? "nvs" : "secrets.h";
#endif
}

void printInfo() {
  unsigned long now = millis();
  const char* scr = timerScreenName();
  Log.printf("info: screen=%s sleeping=%d nightForced=%d idle=%lu s\n",
                scr, sleeping ? 1 : 0, nightForced ? 1 : 0, (now - lastActivity) / 1000UL);
  Log.printf("info: pose=%s target=%s blink=%d gaze=%d,%d\n",
                expressionName(pose), expressionName(hasPending ? pendingPose : pose),
                currentBlink(now), (int)lroundf(gazeX), (int)lroundf(gazeY));
  Log.printf("info: mood=%d bond=%d touches=%lu hold=%s\n",
                mood, bond, (unsigned long)touches,
                holdForever ? "forever" : (now < holdUntil ? "temp" : "none"));
  Log.printf("info: time=%s date=%s valid=%d hour=%d event=%s (auto=%s forced=%d)\n",
                clockStr.c_str(), dateStr.c_str(), timeValid ? 1 : 0, curHour,
                eventName(effectiveEvent()), eventName(autoEvent), hasForcedEvent ? 1 : 0);
  Log.printf("info: wifi=%d ip=%s rssi=%d weather=%d %.1fC %s icon=%d\n",
                WiFi.status() == WL_CONNECTED ? 1 : 0,
                WiFi.localIP().toString().c_str(), WiFi.RSSI(),
                weatherAvailable ? 1 : 0, (double)temperature, getWeatherText(),
                (int)weatherIcon);
  Log.printf("info: touch down=%d pending=%d taps=%d last=%s irq=%lu dropped=%lu\n",
                touchDown ? 1 : 0, tapPending ? 1 : 0, tapCount, lastGesture,
                (unsigned long)touchIrqCount, (unsigned long)touchDrops);
  Log.printf("info: live=%s x%d lvl=%d sleepCand=%d sleepArmed=%d sootheLvl=%d\n",
                liveMode == LIVE_RAPID ? "rapid" : (liveMode == LIVE_CALM ? "calm" : "none"),
                liveTaps, liveLevel, sleepCandidate ? 1 : 0, sleepArmed ? 1 : 0, holdSoothingLevel);
  FocusSnapshot ts;
  focusSnapshot(now, ts);
  char rem[12];
  focusFormatMs(ts.remainingMs, rem, sizeof(rem));
  Log.printf("info: timer=%s/%s %s left=%s round=%u/%u ringSecLeft=%lu alarmRinging=%d\n",
                focusKindName(ts.kind), focusPhaseName(ts.phase), focusStatusName(ts.status),
                rem, (unsigned)ts.round, (unsigned)ts.rounds,
                (unsigned long)ts.ringSecLeft, ts.alarmRinging ? 1 : 0);
  Log.printf("info: web=%d mdns=%d portal=%d portalAuto=%d portalTrying=%d creds=%s heap=%lu loopMaxGap=%lu\n",
                webServerStarted ? 1 : 0, mdnsStarted ? 1 : 0, portalActive ? 1 : 0,
                portalAutoOpened ? 1 : 0, portalTrying ? 1 : 0,
                credsSourceName(),
                (unsigned long)ESP.getFreeHeap(), (unsigned long)loopMaxGapMs);
}

void printWebInfo() {
  bool conn = WiFi.status() == WL_CONNECTED;
  Log.printf("web: server=%d mdns=%d creds=%s ssid=\"%s\"\n",
                webServerStarted ? 1 : 0, mdnsStarted ? 1 : 0,
                credsSourceName(), staSsid);
  if (conn) {
    Log.printf("web: dashboard http://%s/  (http://%s.local/)\n",
                  WiFi.localIP().toString().c_str(), MDNS_HOST);
  } else {
    Log.println("web: dashboard unavailable (WiFi not connected; try 'portal on')");
  }
  if (portalActive) {
    Log.printf("web: setup portal ON - join WiFi \"%s\" then open http://%s/  (%s)\n",
                  PORTAL_SSID, WiFi.softAPIP().toString().c_str(), portalMessage.c_str());
  } else {
    Log.printf("web: setup portal off (%s)\n", portalMessage.c_str());
  }
}

void printHeapInfo() {
  Log.printf("heap: free=%lu minFree=%lu size=%lu maxAlloc=%lu netStackFree=%lu loopMaxGap=%lu ms\n",
                (unsigned long)ESP.getFreeHeap(), (unsigned long)ESP.getMinFreeHeap(),
                (unsigned long)ESP.getHeapSize(), (unsigned long)ESP.getMaxAllocHeap(),
                (unsigned long)netWorkerStackFree(), (unsigned long)loopMaxGapMs);
}

void processCommand(String line) {
  line.trim();
  line.toLowerCase();
  int sp = line.indexOf(' ');
  String cmd = (sp < 0) ? line : line.substring(0, sp);
  String arg = (sp < 0) ? String("") : line.substring(sp + 1);
  arg.trim();
  unsigned long now = millis();

  // bare expression number is shorthand for "show <n>" (so typing 6 works)
  bool numeric = cmd.length() > 0;
  for (unsigned int i = 0; i < cmd.length(); i++) {
    if (cmd[i] < '0' || cmd[i] > '9') { numeric = false; break; }
  }
  if (numeric) {
    Expression e;
    if (expressionFromName(cmd.c_str(), e)) showExpression(e, "show");
    else Log.printf("Unknown expression '%s' (0..%d, try 'list')\n", cmd.c_str(), (int)EXPR_COUNT - 1);
    return;
  }

  if (cmd == "help" || cmd == "?") {
    printHelp();
  } else if (cmd == "list") {
    printExprList();
  } else if (cmd == "show") {
    if (arg.length() == 0) {
      Log.println("Usage: show <n|name>   (try 'list')");
      return;
    }
    Expression e;
    if (!expressionFromName(arg.c_str(), e)) {
      Log.printf("Unknown expression '%s' (try 'list')\n", arg.c_str());
      return;
    }
    showExpression(e, "show");
  } else if (cmd == "next") {
    nextExpressionStep();
  } else if (cmd == "face" || cmd == "auto") {
    resumeAuto();
  } else if (cmd == "info") {
    printInfo();
  } else if (cmd == "stats") {
    printStats();
  } else if (cmd == "touch") {
    printTouchDebug();
  } else if (cmd == "sim") {
    runSimGesture(arg);
  } else if (cmd == "timer") {
    runTimerCli(arg);
  } else if (cmd == "alarm") {
    runAlarmCli(arg);
  } else if (cmd == "mood") {
    if (arg.length() == 0) { Log.println("Usage: mood <0-100>"); return; }
    setMoodValue(arg.toInt());
  } else if (cmd == "bond") {
    if (arg.length() == 0) { Log.println("Usage: bond <0-100>"); return; }
    setBondValue(arg.toInt());
  } else if (cmd == "weather") {
    lastActivity = now;
    requestWeatherFetch(true, true);   // async; logs 'Weather fetch OK/FAILED' when done
  } else if (cmd == "icon") {
    WeatherIcon wi = WI_NONE;
    if (arg == "clear" || arg == "sun") wi = WI_CLEAR;
    else if (arg == "cloudy" || arg == "cloud") wi = WI_CLOUDY;
    else if (arg == "rain") wi = WI_RAIN;
    else if (arg == "snow") wi = WI_SNOW;
    else if (arg == "storm") wi = WI_STORM;
    else if (arg == "fog") wi = WI_FOG;
    else if (arg == "off") {
      weatherOverlayUntil = 0;
      weatherIcon = realWeatherIcon;
      Log.println("Weather overlay cleared");
      lastActivity = now;
      return;
    } else {
      Log.println("Usage: icon <clear|cloudy|rain|snow|storm|fog|off>");
      return;
    }
    Expression e = weatherReactionExpr(wi);
    startReaction(e, WEATHER_REACTION_MS);
    weatherIcon = wi;
    weatherOverlayUntil = millis() + WEATHER_REACTION_MS;
    gazeTX = 4; gazeTY = -2;
    nextSaccadeAt = millis() + WEATHER_REACTION_MS;
    lastActivity = millis();
    Log.printf("Weather demo: %s + %s icon\n", expressionName(e), arg.c_str());
  } else if (cmd == "event") {
    if (!applyEventOverride(arg))
      Log.println("Usage: event <christmas|newyear|friday|monday|off|auto>");
  } else if (cmd == "night") {
    if (arg == "on") setNightForced(true);
    else if (arg == "off") setNightForced(false);
    else Log.println("Usage: night on|off");
  } else if (cmd == "sleep") {
    enterSleep("CLI");
  } else if (cmd == "wake") {
    if (sleeping) {
      wakeUp();
      Log.println("Woke (CLI)");
    } else {
      Log.println("Already awake");
    }
  } else if (cmd == "reset") {
    resetProgress();
  } else if (cmd == "web") {
    printWebInfo();
  } else if (cmd == "portal") {
    if (arg == "on") {
      startPortal("CLI", false);
    } else if (arg == "off") {
      stopPortalByUser();
    } else {
      if (portalActive) {
        Log.printf("portal: on (join WiFi \"%s\" then open http://%s/)\n",
                      PORTAL_SSID, WiFi.softAPIP().toString().c_str());
      } else {
        Log.println("portal: off");
      }
      Log.println("Usage: portal on|off");
    }
  } else if (cmd == "wifi") {
    if (arg == "reset") {
      prefs.remove("wifi_ssid");
      prefs.remove("wifi_pass");
#ifdef ESPHUB_APP
      // Also forget the shared EspHub networks so the reset really clears WiFi
      // (the setup portal or the Hub can add a network again afterwards).
      eh_wifi_config_t nets[EH_WIFI_MAX];
      int n = eh_wifi_list(nets, EH_WIFI_MAX);
      for (int i = 0; i < n && i < EH_WIFI_MAX; i++) {
        if (nets[i].ssid[0]) eh_wifi_remove(nets[i].ssid);
      }
      memset(nets, 0, sizeof(nets));
#endif
      Log.println("WiFi credentials cleared from NVS; rebooting...");
      Log.flush();
      delay(100);
      ESP.restart();
    } else {
      Log.println("Usage: wifi reset");
    }
  } else if (cmd == "heap") {
    printHeapInfo();
  } else if (arg.length() == 0 && cmd.length() > 0) {
    Log.printf("Unknown command '%s' (try 'help')\n", cmd.c_str());
  }
}

String cliLine;

void handleSerial() {
  while (Serial.available() > 0) {
    char c = (char)Serial.read();
    if (c == '\r') continue;
    if (c == '\n') {
      cliLine.trim();
      if (cliLine.length() > 0) processCommand(cliLine);
      cliLine = "";
    } else if (cliLine.length() < 96) {
      cliLine += c;
    }
  }
}

// =====================================
// WIFI / MDNS / SETUP PORTAL
// =====================================
void copyStr(char* dst, size_t n, const char* src) {
  if (!n) return;
  if (!src) src = "";
  strncpy(dst, src, n - 1);
  dst[n - 1] = 0;
}

// Credentials: NVS (saved by the setup portal) override secrets.h.
void loadWiFiCreds() {
  staSsid[0] = 0;
  staPass[0] = 0;
  usingStoredCreds = false;
  String s = prefs.getString("wifi_ssid", "");
  String p = prefs.getString("wifi_pass", "");
  s.trim();
  if (s.length() > 0 && s.length() <= 32) {
    copyStr(staSsid, sizeof(staSsid), s.c_str());
    copyStr(staPass, sizeof(staPass), p.c_str());
    usingStoredCreds = true;
  } else {
#ifdef ESPHUB_APP
    // EspHub build: reuse the most recent network saved in the shared EspHub
    // store (written by the Bootloader and by earlier portal joins), so the
    // app starts online on the same WiFi the Bootloader used for OTA.
    eh_wifi_config_t nets[EH_WIFI_MAX];
    int n = eh_wifi_list(nets, EH_WIFI_MAX);
    bool seeded = false;
    for (int i = 0; i < n && i < EH_WIFI_MAX; i++) {
      if (nets[i].ssid[0]) {
        copyStr(staSsid, sizeof(staSsid), nets[i].ssid);
        copyStr(staPass, sizeof(staPass), nets[i].password);
        usingStoredCreds = true;
        seeded = true;
        break;
      }
    }
    memset(nets, 0, sizeof(nets));   // the copies contain passwords
    if (!seeded) {
      staSsid[0] = 0;                // no saved network yet -> stay offline, setup portal fallback
      staPass[0] = 0;
    }
#else
    copyStr(staSsid, sizeof(staSsid), WIFI_SSID);
    copyStr(staPass, sizeof(staPass), WIFI_PASS);
#endif
  }
#ifdef ESPHUB_APP
  Log.printf("WiFi creds: %s (SSID \"%s\")\n", usingStoredCreds ? "NVS" : "none", staSsid);
#else
  Log.printf("WiFi creds: %s (SSID \"%s\")\n", usingStoredCreds ? "NVS" : "secrets.h", staSsid);
#endif
}

void saveWiFiCreds(const char* ssid, const char* pass) {
  prefs.putString("wifi_ssid", ssid);
  prefs.putString("wifi_pass", pass);
  copyStr(staSsid, sizeof(staSsid), ssid);
  copyStr(staPass, sizeof(staPass), pass);
  usingStoredCreds = true;
#ifdef ESPHUB_APP
  // Share a portal-joined network with the EspHub Bootloader so OTA keeps
  // working on the new WiFi even before the SDK learns the link by itself.
  eh_wifi_add(ssid, pass, false);
#endif
}

void startWiFi() {
  WiFi.persistent(false);
  WiFi.mode(WIFI_STA);
#ifdef ESPHUB_APP
  // App-managed WiFi: apply EspHub's transmit power ceiling after esp_wifi_start().
  eh_wifi_apply_tx_power();
#endif
  WiFi.setAutoReconnect(false);     // single explicit retry every 30 s (no retry spam)
  WiFi.setHostname(MDNS_HOST);
  WiFi.begin(staSsid, staPass);
  lastWiFiAttempt = millis();
  offlineSince = lastWiFiAttempt;
}

void startMDNS() {
  if (mdnsStarted) return;
  if (MDNS.begin(MDNS_HOST)) {
    MDNS.setInstanceName("Pocket Sensei");
    MDNS.addService("http", "tcp", 80);
    mdnsStarted = true;
    Log.printf("mDNS: http://%s.local/\n", MDNS_HOST);
  } else {
    Log.println("mDNS: failed to start");
  }
}

void stopMDNS() {
  if (!mdnsStarted) return;
  MDNS.end();
  mdnsStarted = false;
}

// Open the setup AP + captive DNS. STA stays enabled so the saved network can
// reconnect in the background (a fallback portal closes itself when it does).
void startPortal(const char* reason, bool autoOpened) {
  if (portalActive) {
    if (!autoOpened) {
      portalAutoOpened = false;
      portalSuppressed = false;
      portalMessage = "Setup portal is open";
      Log.println("Portal: already open");
    }
    return;
  }
  WiFi.persistent(false);
  unsigned long openAt = millis();
  WiFi.mode(WIFI_AP_STA);
#ifdef ESPHUB_APP
  // App-managed WiFi: re-apply EspHub's transmit power ceiling after the mode change.
  eh_wifi_apply_tx_power();
#endif
  WiFi.softAP(PORTAL_SSID);            // open AP on purpose: local setup only
  delay(20);
  IPAddress apIP = WiFi.softAPIP();
  dnsServer.setErrorReplyCode(DNSReplyCode::NoError);
  dnsServer.start(53, "*", apIP);
  unsigned long openMs = millis() - openAt;
  if (openMs >= 250) Log.printf("Portal: open took %lu ms (WiFi driver)\n", openMs);
  portalActive = true;
  portalTrying = false;
  portalAutoOpened = autoOpened;
  portalSuppressed = false;
  portalMessage = "Setup portal is open";
  ensureWebServerStarted();
  Log.printf("Portal: setup AP \"%s\" open at http://%s/ (%s)\n",
                PORTAL_SSID, apIP.toString().c_str(), reason);
}

bool stopPortalByUser() {
  if (!portalActive) {
    portalMessage = "Setup portal is already off";
    Log.println("Portal: already off");
    return false;
  }
  bool wasConnected = (WiFi.status() == WL_CONNECTED);
  portalActive = false;
  portalTrying = false;
  portalAutoOpened = false;
  portalSuppressed = true;        // never auto re-open this boot after a manual close
  memset(portalTryPass, 0, sizeof(portalTryPass));
  unsigned long closeAt = millis();
  dnsServer.stop();
  WiFi.softAPdisconnect(true);    // drops the AP interface only; STA stays enabled
  unsigned long closeMs = millis() - closeAt;
  if (closeMs >= 250) Log.printf("Portal: close took %lu ms (WiFi driver)\n", closeMs);
  if (wasConnected) {
    portalMessage = "Setup portal closed";
    Log.println("Portal: setup AP closed (still connected to saved WiFi)");
    // If dropping the AP interface also drops the STA link, reconnect at once.
    lastWiFiAttempt = millis() - WIFI_RETRY_INTERVAL;
    offlineSince = millis();
  } else {
    portalMessage = "Setup portal closed; reconnecting to saved WiFi";
    Log.println("Portal: setup AP closed; retrying saved WiFi...");
    wifiWasConnected = false;
    stopMDNS();
    WiFi.disconnect(false);
    delay(20);
    WiFi.begin(staSsid, staPass);
    lastWiFiAttempt = millis();
    offlineSince = lastWiFiAttempt;
  }
  return true;
}

// Try to join a new network from the portal without dropping the AP.
bool startPortalTry(const String& ssidIn, const String& pass, String& err) {
  String ssid = ssidIn;
  ssid.trim();
  if (!portalActive) { err = "Open the setup portal first"; return false; }
  if (portalTrying) { err = "Already trying to join a network"; return false; }
  if (ssid.length() == 0 || ssid.length() > 32) { err = "SSID must be 1-32 characters"; return false; }
  if (pass.length() > 64) { err = "Password must be at most 64 characters"; return false; }
  if (pass.length() > 0 && pass.length() < 8) {
    err = "Password must be empty (open network) or at least 8 characters";
    return false;
  }

  copyStr(portalTrySsid, sizeof(portalTrySsid), ssid.c_str());
  copyStr(portalTryPass, sizeof(portalTryPass), pass.c_str());
  portalTrying = true;
  portalTryStart = millis();
  portalMessage = "Connecting to \"" + ssid + "\"...";
  wifiWasConnected = false;
  stopMDNS();
  // Drop the old STA association without touching the AP, then try new creds.
  WiFi.persistent(false);
  WiFi.disconnect(false);
  delay(20);
  WiFi.begin(portalTrySsid, portalTryPass);
  lastWiFiAttempt = portalTryStart;
  Log.printf("Portal: trying to join \"%s\"...\n", portalTrySsid);
  return true;
}

// Called every loop while the portal is open: completes or times out a join.
void servicePortal(unsigned long now) {
  if (!portalActive || !portalTrying) return;

  if (WiFi.status() == WL_CONNECTED) {
    portalTrying = false;
    saveWiFiCreds(portalTrySsid, portalTryPass);
    String joined(portalTrySsid);
    memset(portalTryPass, 0, sizeof(portalTryPass));
    portalActive = false;
    portalAutoOpened = false;
    portalSuppressed = false;
    dnsServer.stop();
    WiFi.softAPdisconnect(true);
    portalMessage = "Connected to \"" + joined + "\". Portal closed.";
    Log.printf("Portal: joined \"%s\"; credentials saved to NVS (portal closed)\n", staSsid);
    wifiWasConnected = false;     // maintainWiFi logs it + starts mDNS/web/weather
    offlineSince = 0;
    // If leaving AP_STA drops the fresh link, retry the new creds immediately.
    lastWiFiAttempt = millis() - WIFI_RETRY_INTERVAL;
    return;
  }

  if ((long)(now - portalTryStart) >= (long)PORTAL_TRY_TIMEOUT_MS) {
    portalTrying = false;
    String failed(portalTrySsid);
    memset(portalTryPass, 0, sizeof(portalTryPass));
    portalMessage = "Could not join \"" + failed + "\" (timeout). Check the password and try again.";
    Log.printf("Portal: could not join \"%s\" (timeout); saved credentials unchanged\n", failed.c_str());
    wifiWasConnected = false;
    stopMDNS();
    // Return to the saved network in the background while the portal stays up.
    WiFi.persistent(false);
    WiFi.disconnect(false);
    delay(20);
    WiFi.begin(staSsid, staPass);
    lastWiFiAttempt = millis();
    offlineSince = 0;   // maintainWiFi restarts the fallback countdown if still offline
  }
}

void maintainWiFi(unsigned long now) {
  if (WiFi.status() == WL_CONNECTED) {
    offlineSince = 0;
    if (!wifiWasConnected) {
      wifiWasConnected = true;
      Log.printf("WiFi connected: IP=%s  RSSI=%d dBm\n",
                    WiFi.localIP().toString().c_str(), WiFi.RSSI());
      configTime(19800, 0, "pool.ntp.org", "time.google.com");
      lastTimeRefresh = 0;   // refresh clock as soon as NTP answers
      ensureWebServerStarted();
      startMDNS();
      requestWeatherFetch(true, false);
      lastWeatherUpdate = now;
    }
    // A fallback portal closes itself once the saved network is back.
    if (portalActive && !portalTrying && portalAutoOpened) {
      portalActive = false;
      portalAutoOpened = false;
      dnsServer.stop();
      WiFi.softAPdisconnect(true);
      portalMessage = "WiFi connected. Portal closed.";
      Log.println("Portal: closed automatically (WiFi connected)");
    }
    return;
  }

  // A portal join attempt owns the STA while it runs (servicePortal handles it).
  if (portalTrying) return;

  if (wifiWasConnected) {
    wifiWasConnected = false;
    Log.println("WiFi connection lost");
    stopMDNS();
    offlineSince = now;
  }
  if (offlineSince == 0) offlineSince = now;

  // No WiFi for 60 s -> open the setup portal on its own (once per boot unless suppressed).
  if (!portalActive && !portalSuppressed &&
      (long)(now - offlineSince) >= (long)WIFI_PORTAL_FALLBACK_MS) {
    startPortal("no WiFi link for 60 s, auto fallback", true);
  }

  if ((long)(now - lastWiFiAttempt) >= (long)WIFI_RETRY_INTERVAL) {
    lastWiFiAttempt = now;
    Log.println("WiFi retry...");
    WiFi.disconnect(false);
    delay(10);
    WiFi.begin(staSsid, staPass);
  }
}

// Ask the background worker for a WiFi scan (runs off the main loop).
bool requestWiFiScan(String& err) {
  if (!netWorkerReady) { err = "Network worker not ready"; return false; }
  if (netBusy) {
    if (netBusyType == NET_TASK_SCAN) err = "Scan already in progress";
    else err = "Weather fetch in progress, try again shortly";
    return false;
  }
  NetRequest req = {};
  req.type = NET_TASK_SCAN;
  netBusy = true;
  netBusyType = NET_TASK_SCAN;
  if (!netWorkerSend(req)) {
    netBusy = false;
    netBusyType = NET_TASK_NONE;
    err = "Scan request queue failed";
    return false;
  }
  return true;
}

// Copy scan results out of the WiFi driver (loop context), dedupe by SSID
// (strongest RSSI wins), sort strongest first and keep the top entries.
void handleScanResult(const NetResult& res) {
  if (!res.ok) {
    WiFi.scanDelete();
    copyStr(scanError, sizeof(scanError), res.error[0] ? res.error : "WiFi scan failed");
    Log.println(scanError);
    return;
  }
  static ScanEntry all[NET_SCAN_READ_MAX];
  uint8_t nAll = 0;
  int n = (int)res.scanCount;
  if (n > (int)NET_SCAN_READ_MAX) n = NET_SCAN_READ_MAX;
  for (int i = 0; i < n; i++) {
    String s = WiFi.SSID(i);
    if (s.length() == 0 || s.length() > 32) continue;
    if (s == PORTAL_SSID) continue;
    int rssi = WiFi.RSSI(i);
    bool secure = WiFi.encryptionType(i) != WIFI_AUTH_OPEN;
    int found = -1;
    for (uint8_t j = 0; j < nAll; j++) {
      if (strcmp(all[j].ssid, s.c_str()) == 0) { found = j; break; }
    }
    if (found >= 0) {
      if (rssi > all[found].rssi) { all[found].rssi = (int8_t)rssi; all[found].secure = secure; }
      continue;
    }
    if (nAll < NET_SCAN_READ_MAX) {
      copyStr(all[nAll].ssid, sizeof(all[nAll].ssid), s.c_str());
      all[nAll].rssi = (int8_t)clampInt(rssi, -128, 0);
      all[nAll].secure = secure;
      nAll++;
    }
  }
  WiFi.scanDelete();
  for (uint8_t i = 1; i < nAll; i++) {   // insertion sort: strongest first
    ScanEntry key = all[i];
    int j = (int)i - 1;
    while (j >= 0 && all[j].rssi < key.rssi) { all[j + 1] = all[j]; j--; }
    all[j + 1] = key;
  }
  scanListCount = nAll > SCAN_LIST_MAX ? SCAN_LIST_MAX : nAll;
  for (uint8_t i = 0; i < scanListCount; i++) scanList[i] = all[i];
  scanError[0] = 0;
  scanListValid = true;
  scanListAt = millis();
  Log.printf("WiFi scan: %u network(s)\n", (unsigned)scanListCount);
}

// =====================================
// WEB DASHBOARD / REST API
// =====================================
// All handlers run in loop() context (webServer.handleClient()), so they can
// touch app state directly. Request bodies are small JSON objects; plain
// query/form arguments are accepted too for easy curl testing.

bool parseJsonBody(JsonDocument& doc) {
  if (!webServer.hasArg("plain")) return false;
  String body = webServer.arg("plain");
  if (body.length() == 0) return false;
  DeserializationError err = deserializeJson(doc, body);
  return !err && doc.is<JsonObject>();
}

bool reqHas(JsonObject obj, const char* key) {
  if (!obj.isNull() && !obj[key].isNull()) return true;
  return webServer.hasArg(key);
}

String reqStr(JsonObject obj, const char* key, const char* def = "") {
  if (!obj.isNull() && !obj[key].isNull()) {
    JsonVariant v = obj[key];
    if (v.is<const char*>()) return String(v.as<const char*>());
    return v.as<String>();
  }
  if (webServer.hasArg(key)) return webServer.arg(key);
  return String(def);
}

bool parseLongStrict(const String& sIn, long& out) {
  String s = sIn;
  s.trim();
  if (s.length() == 0 || s.length() > 12) return false;
  char* end = nullptr;
  long v = strtol(s.c_str(), &end, 10);
  if (!end || *end != 0) return false;
  out = v;
  return true;
}

long reqLong(JsonObject obj, const char* key, long def, bool* ok = nullptr) {
  if (ok) *ok = false;
  if (!obj.isNull() && !obj[key].isNull()) {
    JsonVariant v = obj[key];
    if (v.is<const char*>()) {
      long out;
      if (parseLongStrict(String(v.as<const char*>()), out)) { if (ok) *ok = true; return out; }
      return def;
    }
    if (v.is<bool>()) { if (ok) *ok = true; return v.as<bool>() ? 1 : 0; }
    if (v.is<float>() || v.is<double>() || v.is<int>() || v.is<long>() || v.is<long long>()) {
      double d = v.as<double>();
      if (d != (double)(long)d) return def;   // reject fractions
      if (ok) *ok = true;
      return (long)d;
    }
    return def;
  }
  if (webServer.hasArg(key)) {
    long out;
    if (parseLongStrict(webServer.arg(key), out)) { if (ok) *ok = true; return out; }
  }
  return def;
}

bool parseBoolText(const String& sIn, bool& out) {
  String s = sIn;
  s.trim();
  s.toLowerCase();
  if (s == "1" || s == "true" || s == "on" || s == "yes") { out = true; return true; }
  if (s == "0" || s == "false" || s == "off" || s == "no" || s == "none") { out = false; return true; }
  return false;
}

bool reqBool(JsonObject obj, const char* key, bool def, bool* ok = nullptr) {
  if (ok) *ok = false;
  if (!obj.isNull() && !obj[key].isNull()) {
    JsonVariant v = obj[key];
    if (v.is<bool>()) { if (ok) *ok = true; return v.as<bool>(); }
    if (v.is<const char*>()) {
      bool b;
      if (parseBoolText(String(v.as<const char*>()), b)) { if (ok) *ok = true; return b; }
      return def;
    }
    if (v.is<float>() || v.is<double>() || v.is<int>() || v.is<long>() || v.is<long long>()) {
      if (ok) *ok = true;
      return v.as<double>() != 0.0;
    }
    return def;
  }
  if (webServer.hasArg(key)) {
    bool b;
    if (parseBoolText(webServer.arg(key), b)) { if (ok) *ok = true; return b; }
  }
  return def;
}

void sendJsonDoc(JsonDocument& doc, int code = 200) {
  size_t n = measureJson(doc);
  String out;
  out.reserve(n + 1);
  serializeJson(doc, out);
  webServer.sendHeader("Cache-Control", "no-store");
  webServer.send(code, "application/json", out);
}

void sendJsonError(int code, const char* msg) {
  JsonDocument doc;
  doc["ok"] = false;
  doc["error"] = msg;
  sendJsonDoc(doc, code);
}

void fillRemindersJson(JsonObject out) {
  JsonArray items = out["items"].to<JsonArray>();
  for (int i = 0; i < REMINDER_COUNT; ++i) {
    ReminderState s; reminderGet(i, s);
    JsonObject item = items.add<JsonObject>();
    item["id"] = reminderKey(i); item["name"] = reminderName(i);
    item["enabled"] = s.enabled; item["minutes"] = s.minutes;
  }
}

void buildStatusJson(JsonDocument& doc) {
  unsigned long t = millis();
  bool connected = WiFi.status() == WL_CONNECTED;
  doc["ok"] = true;
  doc["fw"] = FW_VERSION;
  doc["uptimeMs"] = t;
  doc["mood"] = mood;
  doc["bond"] = bond;
  doc["touches"] = touches;
  doc["time"] = clockStr;
  doc["date"] = dateStr;
  doc["timeValid"] = timeValid;
  doc["hour"] = curHour;
  doc["event"] = eventName(effectiveEvent());
  doc["autoEvent"] = eventName(autoEvent);
  doc["eventForced"] = hasForcedEvent;

  JsonObject o = doc["oled"].to<JsonObject>();
  const char* screenName;
  if (focusAlarmRinging()) screenName = "alarm";
  else if (nightScreen) screenName = "night";
  else if (screenMode == SCREEN_REMINDER && !focusRingActive()) screenName = "reminder";
  else if (screenMode == SCREEN_CAMERA && !focusRingActive()) screenName = "camera";
  else if (screenMode == SCREEN_TIMER || focusRingActive()) screenName = "timer";
  else if (screenMode == SCREEN_DESK) screenName = "desk";
  else if (screenMode == SCREEN_CANVAS) screenName = "canvas";
  else screenName = (screenMode == SCREEN_INFO) ? "info" : "face";
  o["screen"] = screenName;
  if (screenMode == SCREEN_REMINDER && activeReminder >= 0) o["reminder"] = reminderName(activeReminder);
  o["sleeping"] = sleeping;
  o["nightForced"] = nightForced;
  o["nightHour"] = isNightHour();
  Expression target = targetExpression();
  o["pose"] = expressionName(pose);
  o["poseIndex"] = (int)pose;
  o["target"] = expressionName(target);
  o["targetIndex"] = (int)target;
  o["hold"] = holdForever ? "forever" : (t < holdUntil ? "temp" : "none");
  o["idleSec"] = (lastActivity <= t) ? (t - lastActivity) / 1000UL : 0UL;

  JsonObject tr = doc["touch"].to<JsonObject>();
  tr["down"] = touchDown;
  tr["tapPending"] = tapPending;
  tr["tapCount"] = tapCount;
  tr["lastGesture"] = lastGesture;
  tr["lastGestureAgeMs"] = lastGestureAt ? (uint32_t)(t - lastGestureAt) : 0;
  tr["irq"] = (uint32_t)touchIrqCount;
  tr["dropped"] = (uint32_t)touchDrops;
  tr["live"] = liveMode == LIVE_RAPID ? "rapid" : (liveMode == LIVE_CALM ? "calm" : "none");
  tr["liveTaps"] = liveTaps;
  tr["liveLevel"] = liveLevel;
  tr["sleepArmed"] = sleepArmed;
  tr["sootheLevel"] = holdSoothingLevel;

  JsonObject w = doc["weather"].to<JsonObject>();
  w["available"] = weatherAvailable;
  w["tempC"] = temperature;
  w["code"] = weatherCode;
  w["text"] = getWeatherText();
  w["icon"] = (int)weatherIcon;
  w["busy"] = (netBusy && netBusyType == NET_TASK_WEATHER);
  w["updatedAgeMs"] = (weatherAvailable && weatherUpdatedAt != 0) ? (long)(t - weatherUpdatedAt) : -1L;
  long nextMs = (long)WEATHER_INTERVAL - (long)(t - lastWeatherUpdate);
  w["nextInMs"] = nextMs < 0 ? 0L : nextMs;

  JsonObject n = doc["net"].to<JsonObject>();
  n["busy"] = netBusy;
  n["task"] = netBusyType == NET_TASK_WEATHER ? "weather" : (netBusyType == NET_TASK_SCAN ? "scan" : "none");
  n["worker"] = netWorkerReady;
  n["scanning"] = (netBusy && netBusyType == NET_TASK_SCAN);

  JsonObject wf = doc["wifi"].to<JsonObject>();
  wf["connected"] = connected;
  wf["ip"] = connected ? WiFi.localIP().toString() : String("");
  wf["ssid"] = connected ? WiFi.SSID() : String("");
  wf["rssi"] = connected ? WiFi.RSSI() : 0;
  wf["mdns"] = mdnsStarted;
  wf["hostname"] = MDNS_HOST;
  wf["web"] = webServerStarted;
  wf["credsFromNvs"] = usingStoredCreds;
  wf["configuredSsid"] = String(staSsid);

  JsonObject p = doc["portal"].to<JsonObject>();
  p["active"] = portalActive;
  p["trying"] = portalTrying;
  p["autoOpened"] = portalAutoOpened;
  p["suppressed"] = portalSuppressed;
  p["ssid"] = PORTAL_SSID;
  p["ip"] = portalActive ? WiFi.softAPIP().toString() : String("192.168.4.1");
  p["clients"] = portalActive ? WiFi.softAPgetStationNum() : 0;
  p["message"] = portalMessage;
  p["trySsid"] = portalTrying ? String(portalTrySsid) : String("");
  long leftMs = 0;
  if (portalTrying) {
    leftMs = (long)PORTAL_TRY_TIMEOUT_MS - (long)(t - portalTryStart);
    if (leftMs < 0) leftMs = 0;
  }
  p["trySecLeft"] = (leftMs + 999) / 1000;

  JsonObject tm = doc["timer"].to<JsonObject>();
  fillTimerJson(tm, t);

  JsonObject cv = doc["canvas"].to<JsonObject>();
  bool deskArt = screenMode == SCREEN_DESK && strcmp(deskPage(), "art") == 0;
  cv["visible"] = (screenMode == SCREEN_CANVAS || deskArt) && !focusAlarmRinging() && !focusRingActive();
  cv["source"] = canvasSource();
  if (screenMode == SCREEN_CANVAS || deskArt) {
    char hex[CANVAS_PHOTO_BYTES * 2 + 1];
    canvasEncodeImage(canvasPixels(), canvasImageBytes(), hex);
    cv["data"] = String(hex);
  }
  JsonObject desk = doc["desk"].to<JsonObject>();
  desk["visible"] = screenMode == SCREEN_DESK && !focusAlarmRinging() && !focusRingActive();
  desk["page"] = deskPage();
  desk["index"] = deskIndex();
  desk["count"] = deskCount();
  desk["item"] = String(deskItem(deskIndex()));
  desk["sides"] = deskSides();
  desk["value"] = deskValue();
  desk["minutes"] = deskMinutes();
  desk["canvasId"] = deskCanvasId();
  desk["slideshow"] = deskSlideshow();
  desk["name"] = deskName();
  desk["slideSeconds"] = deskSlideSeconds();
  desk["hints"] = deskHints();
  desk["brightness"] = deskBrightnessPercent();
  desk["rps"] = deskRpsValue();
  desk["rpsPlayer"] = deskRpsPlayer(); desk["rpsOutcome"] = deskRpsOutcome();
  fillRemindersJson(doc["reminders"].to<JsonObject>());
  doc["camera"]["active"] = cameraActive();

  JsonObject d = doc["diag"].to<JsonObject>();
  d["freeHeap"] = ESP.getFreeHeap();
  d["minFreeHeap"] = ESP.getMinFreeHeap();
  d["heapSize"] = ESP.getHeapSize();
  d["maxAllocHeap"] = ESP.getMaxAllocHeap();
  d["loopMaxGapMs"] = loopMaxGapMs;
  d["netStackFree"] = netWorkerStackFree();
  d["scanResults"] = scanListCount;
}

// ----- page -----
void handleWebRoot() {
  webServer.sendHeader("Cache-Control", "no-cache");
  webServer.send_P(200, "text/html; charset=utf-8", WEB_UI_HTML);
}

void handleWebNotFound() {
  String uri = webServer.uri();
  if (uri.startsWith("/api/")) {
    sendJsonError(404, "Unknown API endpoint");
    return;
  }
  if (uri == "/favicon.ico") {
    webServer.send(204, "text/plain", "");
    return;
  }
  // Captive portal: only redirect clients that arrived over the setup AP, so
  // a browser on the home WiFi is never bounced to 192.168.4.1.
  bool viaAp = false;
  if (portalActive && (WiFi.getMode() & WIFI_MODE_AP)) {
    viaAp = (webServer.client().localIP() == WiFi.softAPIP());
  }
  if (viaAp) {
    String loc = "http://" + WiFi.softAPIP().toString() + "/";
    webServer.sendHeader("Location", loc, true);
    webServer.send(302, "text/plain", "");
    return;
  }
  webServer.sendHeader("Location", "/", true);
  webServer.send(302, "text/plain", "");
}

// ----- status / expressions -----
void handleApiStatus() {
  JsonDocument doc;
  buildStatusJson(doc);
  sendJsonDoc(doc);
}

void handleApiExpressions() {
  JsonDocument doc;
  doc["ok"] = true;
  doc["count"] = (int)EXPR_COUNT;
  JsonArray arr = doc["expressions"].to<JsonArray>();
  for (int i = 0; i < (int)EXPR_COUNT; i++) {
    JsonObject o = arr.add<JsonObject>();
    o["index"] = i;
    o["name"] = expressionName((Expression)i);
  }
  sendJsonDoc(doc);
}

void handleApiExpression() {
  JsonDocument doc;
  parseJsonBody(doc);
  JsonObject obj = doc.as<JsonObject>();
  Expression e = EXPR_NEUTRAL;
  bool found = false;
  if (reqHas(obj, "name")) {
    String name = reqStr(obj, "name");
    name.trim();
    found = (name.length() > 0) && expressionFromName(name.c_str(), e);
  } else if (reqHas(obj, "index")) {
    bool ok = false;
    long idx = reqLong(obj, "index", -1, &ok);
    if (ok && idx >= 0 && idx < (long)EXPR_COUNT) {
      e = (Expression)idx;
      found = true;
    }
  } else {
    sendJsonError(400, "Missing expression name or index");
    return;
  }
  if (!found) {
    sendJsonError(400, "Unknown expression (use name or index 0-36)");
    return;
  }
  showExpression(e, "web");
  JsonDocument out;
  out["ok"] = true;
  out["expression"] = expressionName(e);
  out["index"] = (int)e;
  out["target"] = expressionName(targetExpression());
  sendJsonDoc(out);
}

void handleApiNext() {
  nextExpressionStep();
  JsonDocument out;
  out["ok"] = true;
  Expression e = targetExpression();
  out["expression"] = expressionName(e);
  out["index"] = (int)e;
  sendJsonDoc(out);
}

void handleApiAuto() {
  resumeAuto();
  JsonDocument out;
  out["ok"] = true;
  out["mode"] = "auto";
  sendJsonDoc(out);
}

void handleApiMood() {
  JsonDocument doc;
  parseJsonBody(doc);
  JsonObject obj = doc.as<JsonObject>();
  bool ok = false;
  long v = reqLong(obj, "value", -1, &ok);
  if (!reqHas(obj, "value") || !ok || v < 0 || v > 100) {
    sendJsonError(400, "value must be an integer 0-100");
    return;
  }
  setMoodValue((int)v);
  JsonDocument out;
  out["ok"] = true;
  out["mood"] = mood;
  sendJsonDoc(out);
}

void handleApiBond() {
  JsonDocument doc;
  parseJsonBody(doc);
  JsonObject obj = doc.as<JsonObject>();
  bool ok = false;
  long v = reqLong(obj, "value", -1, &ok);
  if (!reqHas(obj, "value") || !ok || v < 0 || v > 100) {
    sendJsonError(400, "value must be an integer 0-100");
    return;
  }
  setBondValue((int)v);
  JsonDocument out;
  out["ok"] = true;
  out["bond"] = bond;
  sendJsonDoc(out);
}

void handleApiSim() {
  JsonDocument doc;
  parseJsonBody(doc);
  JsonObject obj = doc.as<JsonObject>();
  String g = reqStr(obj, "gesture");
  g.trim();
  g.toLowerCase();
  if (g.length() == 0) {
    sendJsonError(400, "Missing gesture");
    return;
  }
  String reason;
  int rc = runSimGesture(g, &reason);
  if (rc == 0) {
    sendJsonError(409, reason.length() ? reason.c_str() : "Touch input is busy");
    return;
  }
  if (rc < 0) {
    sendJsonError(400, reason.length() ? reason.c_str() : "Unknown sim gesture");
    return;
  }
  JsonDocument out;
  out["ok"] = true;
  out["gesture"] = g;
  out["message"] = "Touch sim queued: " + g;
  sendJsonDoc(out);
}

void handleApiWeatherRefresh() {
  JsonDocument doc;
  parseJsonBody(doc);
  JsonObject obj = doc.as<JsonObject>();
  bool has = reqHas(obj, "reaction");
  bool ok = false;
  bool reaction = reqBool(obj, "reaction", true, &ok);
  if (has && !ok) {
    sendJsonError(400, "reaction must be true or false");
    return;
  }
  if (!netWorkerReady) {
    sendJsonError(503, "Network worker not ready");
    return;
  }
  if (WiFi.status() != WL_CONNECTED) {
    sendJsonError(503, "No WiFi connection");
    return;
  }
  if (netBusy) {
    sendJsonError(409, netBusyType == NET_TASK_SCAN ? "WiFi scan in progress, try again shortly"
                                                    : "Weather fetch already in progress");
    return;
  }
  if (!requestWeatherFetch(reaction, true)) {
    sendJsonError(503, "Could not queue weather fetch");
    return;
  }
  JsonDocument out;
  out["ok"] = true;
  out["started"] = true;
  out["async"] = true;
  out["reaction"] = reaction;
  sendJsonDoc(out, 202);
}

void handleApiNight() {
  JsonDocument doc;
  parseJsonBody(doc);
  JsonObject obj = doc.as<JsonObject>();
  bool ok = false;
  bool on = reqBool(obj, "on", false, &ok);
  if (!reqHas(obj, "on") || !ok) {
    sendJsonError(400, "on must be true or false");
    return;
  }
  setNightForced(on);
  JsonDocument out;
  out["ok"] = true;
  out["night"] = nightScreen || nightForced;
  out["forced"] = nightForced;
  out["sleeping"] = sleeping;
  sendJsonDoc(out);
}

void handleApiSleep() {
  enterSleep("web");
  JsonDocument out;
  out["ok"] = true;
  out["sleeping"] = sleeping;
  sendJsonDoc(out);
}

void handleApiWake() {
  bool was = sleeping;
  if (was) {
    wakeUp();
    Log.println("Woke (web)");
  }
  JsonDocument out;
  out["ok"] = true;
  out["sleeping"] = sleeping;
  out["wasSleeping"] = was;
  sendJsonDoc(out);
}

void handleApiEvent() {
  JsonDocument doc;
  parseJsonBody(doc);
  JsonObject obj = doc.as<JsonObject>();
  String ev = reqStr(obj, "event");
  ev.trim();
  ev.toLowerCase();
  if (ev.length() == 0) {
    sendJsonError(400, "Missing event");
    return;
  }
  if (!applyEventOverride(ev)) {
    sendJsonError(400, "Unknown event (christmas|newyear|friday|monday|off|auto)");
    return;
  }
  JsonDocument out;
  out["ok"] = true;
  out["event"] = eventName(effectiveEvent());
  out["auto"] = eventName(autoEvent);
  out["forced"] = hasForcedEvent;
  sendJsonDoc(out);
}

void handleApiReset() {
  resetProgress();
  JsonDocument out;
  out["ok"] = true;
  out["mood"] = mood;
  out["bond"] = bond;
  out["touches"] = touches;
  sendJsonDoc(out);
}

// ----- WiFi scan / setup portal -----
void handleApiScanGet() {
  JsonDocument out;
  out["ok"] = true;
  bool scanning = (netBusy && netBusyType == NET_TASK_SCAN);
  out["scanning"] = scanning;
  out["hasResults"] = scanListValid;
  out["ageSec"] = scanListValid ? (long)((millis() - scanListAt) / 1000UL) : -1L;
  out["error"] = String(scanError);
  JsonArray arr = out["networks"].to<JsonArray>();
  if (scanListValid) {
    for (uint8_t i = 0; i < scanListCount; i++) {
      JsonObject n = arr.add<JsonObject>();
      n["ssid"] = String(scanList[i].ssid);
      n["rssi"] = (int)scanList[i].rssi;
      n["secure"] = scanList[i].secure;
    }
  }
  sendJsonDoc(out);
}

void handleApiScanPost() {
  if (!netWorkerReady) {
    sendJsonError(503, "Network worker not ready");
    return;
  }
  if (netBusy) {
    sendJsonError(409, netBusyType == NET_TASK_SCAN ? "Scan already in progress"
                                                    : "Weather fetch in progress, try again shortly");
    return;
  }
  String err;
  if (!requestWiFiScan(err)) {
    sendJsonError(503, err.length() ? err.c_str() : "Could not start scan");
    return;
  }
  JsonDocument out;
  out["ok"] = true;
  out["scanning"] = true;
  sendJsonDoc(out, 202);
}

void handleApiWifiPortal() {
  JsonDocument doc;
  parseJsonBody(doc);
  JsonObject obj = doc.as<JsonObject>();
  bool ok = false;
  bool on = reqBool(obj, "on", false, &ok);
  if (!reqHas(obj, "on") || !ok) {
    sendJsonError(400, "on must be true or false");
    return;
  }
  if (on) {
    startPortal("web request", false);
  } else if (portalActive) {
    stopPortalByUser();
  }
  JsonDocument out;
  out["ok"] = true;
  out["portal"] = portalActive;
  out["message"] = portalMessage;
  sendJsonDoc(out);
}

void handleApiWifiConnect() {
  JsonDocument doc;
  parseJsonBody(doc);
  JsonObject obj = doc.as<JsonObject>();
  if (!portalActive) {
    sendJsonError(409, "Open the setup portal first");
    return;
  }
  if (portalTrying) {
    sendJsonError(409, "Already trying to join a network");
    return;
  }
  String ssid = reqStr(obj, "ssid");
  ssid.trim();
  String pass = reqStr(obj, "password");
  if (ssid.length() == 0) {
    sendJsonError(400, "Missing ssid");
    return;
  }
  String err;
  if (!startPortalTry(ssid, pass, err)) {
    sendJsonError(400, err.length() ? err.c_str() : "Could not start connection");
    return;
  }
  JsonDocument out;
  out["ok"] = true;
  out["trying"] = true;
  out["ssid"] = ssid;
  out["timeoutSec"] = (unsigned long)(PORTAL_TRY_TIMEOUT_MS / 1000UL);
  sendJsonDoc(out, 202);
}

// ----- pixel canvas -----
void fillCanvasJson(JsonObject out) {
  char hex[CANVAS_PHOTO_BYTES * 2 + 1];
  canvasEncodeImage(canvasPixels(), canvasImageBytes(), hex);
  out["data"] = String(hex);
  out["source"] = canvasSource();
  out["visible"] = (screenMode == SCREEN_CANVAS ||
    (screenMode == SCREEN_DESK && !strcmp(deskPage(), "art"))) && !focusAlarmRinging() && !focusRingActive();
  out["capacity"] = CANVAS_SLOTS;
  out["freeEntries"] = canvasFreeEntries();
  JsonArray arr = out["slots"].to<JsonArray>();
  for (int id = 1; id <= CANVAS_SLOTS; ++id) {
    const CanvasArt* art = canvasSlot(id);
    if (!art) continue;
    JsonObject item = arr.add<JsonObject>();
    item["id"] = id;
    item["name"] = String(art->name);
    item["type"] = art->photo ? "photo" : "pixel";
    item["favorite"] = deskFavorite(id);
  }
}

void showCanvasScreen() {
  if (sleeping) wakeUp();
  if (nightScreen || nightForced) exitNightScreen();
  focusClearInputState();
  if (touchDown) gestureConsumed = true;
  screenMode = SCREEN_CANVAS;
  lastActivity = millis();
  lastFrame = 0;
}

void handleApiCanvasGet() {
  JsonDocument out;
  out["ok"] = true;
  if (webServer.hasArg("id")) {
    int id = webServer.arg("id").toInt();
    const CanvasArt* art = canvasSlot(id);
    char hex[CANVAS_PHOTO_BYTES * 2 + 1];
    if (!art || !canvasReadHex(id, hex, sizeof(hex))) { sendJsonError(404, "Canvas slot not found"); return; }
    JsonObject item = out["item"].to<JsonObject>();
    item["id"] = id; item["name"] = String(art->name);
    item["type"] = art->photo ? "photo" : "pixel"; item["data"] = String(hex);
    item["favorite"] = deskFavorite(id);
    sendJsonDoc(out);
    return;
  }
  fillCanvasJson(out["canvas"].to<JsonObject>());
  sendJsonDoc(out);
}

void handleApiCanvasPost() {
  JsonDocument doc;
  if (!parseJsonBody(doc)) {
    sendJsonError(400, "Expected a JSON object");
    return;
  }
  JsonObject obj = doc.as<JsonObject>();
  String action = reqStr(obj, "action");
  action.toLowerCase();
  if (action == "preview" || action == "show") {
    if (focusAlarmRinging() || focusRingActive()) {
      sendJsonError(409, "Dismiss the ring before showing canvas");
      return;
    }
    if (action == "preview") {
      String data = reqStr(obj, "data");
      if (!canvasPreview(data.c_str())) {
        sendJsonError(400, "data must contain 64 or 2048 hexadecimal characters");
        return;
      }
    } else if (reqHas(obj, "id")) {
      bool ok = false;
      long id = reqLong(obj, "id", 0, &ok);
      if (!ok || id < 1 || id > CANVAS_SLOTS || !canvasLoad((int)id)) {
        sendJsonError(404, "Canvas slot not found");
        return;
      }
    }
    showCanvasScreen();
  } else if (action == "hide") {
    if (screenMode == SCREEN_CANVAS || (screenMode == SCREEN_DESK && !strcmp(deskPage(), "art"))) {
      screenMode = SCREEN_FACE;
      lastActivity = millis();
      lastFrame = 0;
    }
  } else if (action == "save" || action == "delete") {
    bool ok = false;
    long id = reqLong(obj, "id", 0, &ok);
    if (!ok || id < 1 || id > CANVAS_SLOTS) {
      sendJsonError(400, "id must be an integer 1-128");
      return;
    }
    if (action == "delete") {
      if (!canvasSlot((int)id)) { sendJsonError(404, "Canvas slot not found"); return; }
      if (!canvasDelete((int)id)) { sendJsonError(500, "Could not delete canvas"); return; }
      deskForgetFavorite((int)id);
    } else {
      String name = reqStr(obj, "name");
      String data = reqStr(obj, "data");
      name.trim();
      bool validData = data.length() == CANVAS_BYTES * 2 || data.length() == CANVAS_PHOTO_BYTES * 2;
      for (unsigned int i = 0; validData && i < data.length(); ++i)
        if (!isHexadecimalDigit(data[i])) validData = false;
      if (!name.length() || name.length() > CANVAS_NAME_MAX || !validData) {
        sendJsonError(400, "Provide a 1-16 character name and valid canvas data");
        return;
      }
      for (unsigned int i = 0; i < name.length(); ++i) {
        if ((unsigned char)name[i] < 32 || (unsigned char)name[i] >= 127) {
          sendJsonError(400, "Name must use printable ASCII");
          return;
        }
      }
      if (!canvasSave((int)id, name.c_str(), data.c_str())) {
        sendJsonError(507, "Not enough device storage or could not save canvas");
        return;
      }
    }
  } else {
    sendJsonError(400, "Unknown canvas action");
    return;
  }
  JsonDocument out;
  out["ok"] = true;
  out["action"] = action;
  fillCanvasJson(out["canvas"].to<JsonObject>());
  sendJsonDoc(out);
}

// ----- touch tools -----
void handleApiCameraPost() {
  JsonDocument doc;
  if (!parseJsonBody(doc)) { sendJsonError(400, "Expected a JSON object"); return; }
  JsonObject obj = doc.as<JsonObject>();
  String action = reqStr(obj, "action");
  if (action == "start") {
    if (focusAlarmRinging() || focusRingActive()) { sendJsonError(409, "Dismiss the ring first"); return; }
    uint32_t session = cameraStart(millis());
    if (!session) { sendJsonError(409, "Camera is already streaming"); return; }
    if (sleeping) wakeUp();
    if (nightScreen || nightForced) exitNightScreen();
    focusClearInputState();
    if (touchDown) gestureConsumed = true;
    endLiveMode(false);
    screenMode = SCREEN_CAMERA; lastActivity = millis(); lastFrame = 0;
    JsonDocument out; out["ok"] = true; out["session"] = session;
    sendJsonDoc(out); return;
  }
  bool ok = false; long session = reqLong(obj, "session", 0, &ok);
  if (!ok || session <= 0) { sendJsonError(400, "A camera session is required"); return; }
  if (action == "frame") {
    String data = reqStr(obj, "data");
    if (screenMode != SCREEN_CAMERA || !cameraFrame(session, data.c_str(), data.length(), millis())) {
      sendJsonError(409, "Camera session ended or frame is invalid"); return;
    }
    lastActivity = millis(); lastFrame = 0;
  } else if (action == "stop") {
    if (!cameraStop(session)) { sendJsonError(409, "Camera session ended"); return; }
    if (screenMode == SCREEN_CAMERA) screenMode = SCREEN_FACE;
    lastActivity = millis(); lastFrame = 0;
  } else { sendJsonError(400, "Unknown camera action"); return; }
  JsonDocument out; out["ok"] = true; sendJsonDoc(out);
}
void handleApiRemindersGet() {
  JsonDocument out; out["ok"] = true;
  fillRemindersJson(out["reminders"].to<JsonObject>());
  sendJsonDoc(out);
}
void handleApiRemindersPost() {
  JsonDocument doc;
  if (!parseJsonBody(doc)) { sendJsonError(400, "Expected a JSON object"); return; }
  JsonObject obj = doc.as<JsonObject>();
  String key = reqStr(obj, "id");
  int id = -1;
  for (int i = 0; i < REMINDER_COUNT; ++i) if (key == reminderKey(i)) id = i;
  if (id < 0) { sendJsonError(400, "Choose water, break or study"); return; }
  ReminderState s; reminderGet(id, s);
  bool enabledOk = false, minutesOk = false;
  bool enabled = reqBool(obj, "enabled", s.enabled, &enabledOk);
  long minutes = reqLong(obj, "minutes", s.minutes, &minutesOk);
  if ((reqHas(obj, "enabled") && !enabledOk) || (reqHas(obj, "minutes") && !minutesOk) ||
      minutes < 1 || minutes > REMINDER_MAX_MIN) {
    sendJsonError(400, "Use an enabled value and 1-180 minutes"); return;
  }
  if (!reminderSet(id, enabled, minutes, millis())) { sendJsonError(500, "Could not save reminder"); return; }
  if (!enabled && activeReminder == id && screenMode == SCREEN_REMINDER) {
    activeReminder = -1; screenMode = SCREEN_FACE; lastFrame = 0; lastActivity = millis();
  }
  handleApiRemindersGet();
}
void fillDeskJson(JsonObject out) {
  out["visible"] = screenMode == SCREEN_DESK && !focusAlarmRinging() && !focusRingActive();
  out["page"] = deskPage();
  out["index"] = deskIndex(); out["count"] = deskCount();
  out["item"] = String(deskItem(deskIndex()));
  out["sides"] = deskSides(); out["value"] = deskValue();
  out["minutes"] = deskMinutes(); out["canvasId"] = deskCanvasId();
  out["slideshow"] = deskSlideshow(); out["name"] = deskName();
  out["slideSeconds"] = deskSlideSeconds(); out["hints"] = deskHints();
  out["brightness"] = deskBrightnessPercent(); out["rps"] = deskRpsValue();
  out["rpsPlayer"] = deskRpsPlayer(); out["rpsOutcome"] = deskRpsOutcome();
}
void handleApiDeskGet() {
  JsonDocument out; out["ok"] = true;
  fillDeskJson(out["desk"].to<JsonObject>());
  sendJsonDoc(out);
}
void handleApiDeskPost() {
  JsonDocument doc;
  if (!parseJsonBody(doc)) { sendJsonError(400, "Expected a JSON object"); return; }
  JsonObject obj = doc.as<JsonObject>();
  String action = reqStr(obj, "action");
  if (focusAlarmRinging() || focusRingActive()) { sendJsonError(409, "Dismiss the ring first"); return; }
  if (action == "open") {
    String page = reqStr(obj, "page", "home");
    if (page != "home" && page != "timer" && page != "canvas" && page != "coin" && page != "dice" &&
        page != "rps" && page != "reminders" &&
        page != "settings" && page != "help") {
      sendJsonError(400, "Unknown tools page"); return;
    }
    if (page == "dice" && reqHas(obj, "sides")) {
      bool ok = false; long sides = reqLong(obj, "sides", 0, &ok);
      if (!ok || !deskSetSides(sides)) { sendJsonError(400, "Unsupported dice size"); return; }
    }
    openDeskScreen(page.c_str());
  } else if (action == "play") {
    bool ok = false; long choice = reqLong(obj, "choice", -1, &ok);
    if (!ok || choice < 0 || choice > 2) { sendJsonError(400, "Choose rock, paper or scissors"); return; }
    if (screenMode != SCREEN_DESK || (strcmp(deskPage(), "rps") && strcmp(deskPage(), "rps-result")))
      openDeskScreen("rps");
    deskPlayRps(choice);
    lastActivity = millis(); lastFrame = 0;
  } else if (action == "favorite") {
    bool idOk = false, favOk = false;
    long id = reqLong(obj, "id", 0, &idOk);
    bool favorite = reqBool(obj, "favorite", false, &favOk);
    if (!idOk || !favOk || id < 1 || id > CANVAS_SLOTS || !canvasSlot(id)) {
      sendJsonError(400, "Choose an existing slot and a favorite value"); return;
    }
    if (!deskSetFavorite(id, favorite)) { sendJsonError(500, "Could not save favorite"); return; }
  } else if (action == "brightness") {
    bool ok = false; long percent = reqLong(obj, "value", 0, &ok);
    if (!ok || !deskSetBrightness(percent)) { sendJsonError(400, "Choose 25, 50, 75 or 100 percent"); return; }
    if (!sleeping) {
      int contrast = deskBrightness();
      if ((nightScreen || nightForced) && contrast > BRIGHT_NIGHT) contrast = BRIGHT_NIGHT;
      oled.setContrast(contrast);
    }
    lastFrame = 0;
  } else if (action == "settings") {
    bool secOk = false, hintsOk = false;
    String name = reqStr(obj, "name", deskName());
    long seconds = reqLong(obj, "slideSeconds", deskSlideSeconds(), &secOk);
    bool hints = reqBool(obj, "hints", deskHints(), &hintsOk);
    if ((reqHas(obj, "slideSeconds") && !secOk) || (reqHas(obj, "hints") && !hintsOk) ||
        !deskUpdateSettings(name.c_str(), seconds, hints)) {
      sendJsonError(400, "Use a 1-16 character name and 3, 5, 10 or 30 seconds"); return;
    }
  } else if (action == "slideshow") {
    bool any = false;
    for (int id = 1; id <= CANVAS_SLOTS; ++id) if (canvasSlot(id)) { any = true; break; }
    if (!any) { sendJsonError(404, "Save an image first"); return; }
    openDeskScreen("canvas");
    deskStartSlideshow();
  } else if (action == "stop") {
    deskStopSlideshow();
  } else if (action == "face") {
    if (sleeping) wakeUp();
    if (nightScreen || nightForced) exitNightScreen();
    focusClearInputState();
    if (touchDown) gestureConsumed = true;
    applyDeskResult(DESK_EXIT);
  } else {
    if (screenMode != SCREEN_DESK) { sendJsonError(409, "Open tools first"); return; }
    deskTapPending = false; deskTapCount = 0;
    if (action == "next") deskNext();
    else if (action == "select") applyDeskResult(deskSelect());
    else if (action == "back") applyDeskResult(deskBack());
    else if (action == "close") applyDeskResult(DESK_EXIT);
    else if (action == "roll" && (!strcmp(deskPage(), "coin") || !strcmp(deskPage(), "dice") || !strcmp(deskPage(), "rps"))) deskRoll();
    else { sendJsonError(400, "Unknown tools action"); return; }
    lastActivity = millis(); lastFrame = 0;
  }
  JsonDocument out; out["ok"] = true;
  fillDeskJson(out["desk"].to<JsonObject>());
  sendJsonDoc(out);
}

// ----- focus timer / alarms -----
void fillTimerJson(JsonObject o, unsigned long t) {
  FocusSnapshot s;
  focusSnapshot(t, s);
  const FocusSettings& cfg = focusSettings();
  char rem[12];
  focusFormatMs(s.remainingMs, rem, sizeof(rem));
  uint32_t remSec = (s.remainingMs + 999UL) / 1000UL;
  uint32_t totSec = (s.totalMs + 999UL) / 1000UL;
  o["kind"] = focusKindName(s.kind);
  o["phase"] = focusPhaseName(s.phase);
  o["status"] = focusStatusName(s.status);
  o["phaseLabel"] = s.phaseLabel;
  o["remainingMs"] = s.remainingMs;
  o["totalMs"] = s.totalMs;
  o["remainingSec"] = remSec;
  o["totalSec"] = totSec;
  o["remaining"] = rem;
  o["round"] = (int)s.round;
  o["rounds"] = (int)s.rounds;
  o["completedWork"] = (int)s.completedWork;
  o["focusRinging"] = (s.status == FOCUS_RINGING);
  o["ringSecLeft"] = s.ringSecLeft;
  o["nextPhase"] = focusPhaseName(s.nextPhase);
  o["nextPhaseLabel"] = s.nextPhaseLabel;
  o["nextMs"] = s.nextTotalMs;
  o["alarmRinging"] = s.alarmRinging;
  o["alarmSnoozed"] = s.alarmSnoozed;
  o["alarmId"] = (int)s.alarmId;
  o["alarmLabel"] = s.alarmLabel;
  o["alarmTime"] = s.alarmTime;
  o["workMin"] = (unsigned)cfg.workMin;
  o["shortBreakMin"] = (unsigned)cfg.shortBreakMin;
  o["longBreakMin"] = (unsigned)cfg.longBreakMin;
  o["timerMin"] = (unsigned)cfg.timerMin;
  o["active"] = focusIsActive();
  o["touchContext"] = focusTouchContext();
}

void fillAlarmJson(JsonObject o, int id, const FocusAlarm& a) {
  char tm[8], days[48];
  focusFormatAlarmTime(a, tm, sizeof(tm));
  focusFormatDays(a.daysMask, days, sizeof(days));
  o["id"] = id;
  o["hour"] = (int)a.hour;
  o["minute"] = (int)a.minute;
  o["time"] = tm;
  o["label"] = a.label;
  o["daysMask"] = (int)a.daysMask;
  o["days"] = days;
  o["enabled"] = a.enabled;
}

void handleApiTimerGet() {
  JsonDocument out;
  out["ok"] = true;
  fillTimerJson(out["timer"].to<JsonObject>(), millis());
  sendJsonDoc(out);
}

void handleApiTimerPost() {
  JsonDocument doc;
  parseJsonBody(doc);
  JsonObject obj = doc.as<JsonObject>();
  String action = reqStr(obj, "action");
  action.trim();
  action.toLowerCase();
  if (action.length() == 0) {
    sendJsonError(400, "Missing action (start|pause|resume|toggle|reset|skip|dismiss|snooze|config|show|hide)");
    return;
  }
  unsigned long now = millis();
  String msg;

  if (action == "start") {
    String mode = reqStr(obj, "mode", "pomodoro");
    mode.trim();
    mode.toLowerCase();
    FocusKind kind;
    if (mode == "pomodoro" || mode == "focus") kind = FOCUS_KIND_POMODORO;
    else if (mode == "timer" || mode == "countdown") kind = FOCUS_KIND_TIMER;
    else {
      sendJsonError(400, "mode must be 'pomodoro' or 'timer'");
      return;
    }
    int minutes = 0;
    if (reqHas(obj, "minutes")) {
      bool ok = false;
      long v = reqLong(obj, "minutes", 0, &ok);
      if (!ok || v < 1 || v > 180) {
        sendJsonError(400, "minutes must be an integer 1-180");
        return;
      }
      if (kind == FOCUS_KIND_TIMER) minutes = (int)v;
    }
    if (!focusUiStart(kind, (uint16_t)minutes, now)) {
      sendJsonError(400, "Could not start timer (minutes 1-180)");
      return;
    }
    FocusSnapshot s;
    focusSnapshot(now, s);
    char total[12];
    focusFormatMs(s.totalMs, total, sizeof(total));
    msg = String(kind == FOCUS_KIND_TIMER ? "Timer started (" : "Pomodoro started (") + total + ")";
  } else if (action == "pause") {
    if (!focusPause(now)) {
      sendJsonError(409, "Timer is not running");
      return;
    }
    if (screenMode == SCREEN_TIMER) lastFrame = 0;
    msg = "Timer paused";
  } else if (action == "resume") {
    if (!focusResume(now)) {
      sendJsonError(409, "Timer is not paused");
      return;
    }
    if (screenMode == SCREEN_TIMER) lastFrame = 0;
    msg = "Timer resumed";
  } else if (action == "toggle") {
    if (!focusUiToggle(now)) {
      sendJsonError(409, "Could not toggle timer in the current state");
      return;
    }
    msg = "Timer toggled";
  } else if (action == "reset") {
    focusUiReset(now);
    msg = "Timer reset";
  } else if (action == "skip") {
    if (!focusSkip(now)) {
      sendJsonError(409, "Skip is only available during a Pomodoro phase");
      return;
    }
    lastFrame = 0;
    msg = "Phase skipped";
  } else if (action == "dismiss") {
    bool wasAlarm = false;
    if (!focusUiDismiss(now, &wasAlarm)) {
      sendJsonError(409, "Nothing is ringing");
      return;
    }
    msg = wasAlarm ? "Alarm dismissed" : "Timer dismissed - next phase ready";
  } else if (action == "snooze") {
    if (!focusSnoozeAlarm(now)) {
      sendJsonError(409, "No alarm is ringing");
      return;
    }
    lastFrame = 0;
    msg = "Alarm snoozed for 5 min";
  } else if (action == "show") {
    focusShowTimerScreen(now);
    msg = "Timer screen shown";
  } else if (action == "hide") {
    if (focusAlarmRinging() || focusRingActive()) {
      sendJsonError(409, "Dismiss the ring before showing the face");
      return;
    }
    focusReturnFaceScreen(now);
    msg = "Face screen shown";
  } else if (action == "config") {
    long v[5] = { -1, -1, -1, -1, -1 };
    static const char* const keys[5] = { "workMin", "shortBreakMin", "longBreakMin", "rounds", "timerMin" };
    for (int k = 0; k < 5; k++) {
      if (!reqHas(obj, keys[k])) continue;
      bool ok = false;
      long x = reqLong(obj, keys[k], -1, &ok);
      if (!ok || x < 1 || x > 180) {
        String m = String(keys[k]) + " must be a positive integer within the setting's range";
        sendJsonError(400, m.c_str());
        return;
      }
      v[k] = x;
    }
    char err[96];
    if (!focusUpdateConfig((int)v[0], (int)v[1], (int)v[2], (int)v[3], (int)v[4], err, sizeof(err))) {
      sendJsonError(400, err);
      return;
    }
    if (screenMode == SCREEN_TIMER) lastFrame = 0;
    msg = "Settings saved";
  } else {
    sendJsonError(400, "Unknown action (start|pause|resume|toggle|reset|skip|dismiss|snooze|config|show|hide)");
    return;
  }

  JsonDocument out;
  out["ok"] = true;
  out["action"] = action;
  out["message"] = msg;
  fillTimerJson(out["timer"].to<JsonObject>(), millis());
  sendJsonDoc(out);
}

void handleApiAlarmsGet() {
  JsonDocument out;
  out["ok"] = true;
  out["max"] = (int)FOCUS_MAX_ALARMS;
  JsonArray arr = out["alarms"].to<JsonArray>();
  const FocusAlarm* a = focusAlarms();
  int count = 0;
  for (int i = 0; i < FOCUS_MAX_ALARMS; i++) {
    if (!a[i].used) continue;
    fillAlarmJson(arr.add<JsonObject>(), i + 1, a[i]);
    count++;
  }
  out["count"] = count;
  sendJsonDoc(out);
}

// Reads "id" from a JSON body / query args; 1..FOCUS_MAX_ALARMS only.
bool readAlarmId(JsonObject obj, int& idOut) {
  if (!reqHas(obj, "id")) {
    sendJsonError(400, "Missing alarm id");
    return false;
  }
  bool ok = false;
  long v = reqLong(obj, "id", 0, &ok);
  if (!ok || v < 1 || v > (long)FOCUS_MAX_ALARMS) {
    sendJsonError(400, "id must be an integer 1-4");
    return false;
  }
  idOut = (int)v;
  return true;
}

void handleApiAlarmsPost() {
  JsonDocument doc;
  parseJsonBody(doc);
  JsonObject obj = doc.as<JsonObject>();

  long id = 0;
  if (reqHas(obj, "id")) {
    bool ok = false;
    id = reqLong(obj, "id", 0, &ok);
    if (!ok || id < 0 || id > (long)FOCUS_MAX_ALARMS) {
      sendJsonError(400, "id must be 1-4 (0 or omitted creates a new alarm)");
      return;
    }
  }
  const FocusAlarm* existing = nullptr;
  if (id > 0) {
    const FocusAlarm* a = focusAlarms();
    if (!a[id - 1].used) {
      sendJsonError(404, "Alarm not found");
      return;
    }
    existing = &a[id - 1];
  }

  int hour = existing ? (int)existing->hour : -1;
  if (reqHas(obj, "hour")) {
    bool ok = false;
    long v = reqLong(obj, "hour", -1, &ok);
    if (!ok || v < 0 || v > 23) {
      sendJsonError(400, "hour must be an integer 0-23");
      return;
    }
    hour = (int)v;
  }
  if (hour < 0) {
    sendJsonError(400, "Missing hour (0-23)");
    return;
  }

  int minute = existing ? (int)existing->minute : -1;
  if (reqHas(obj, "minute")) {
    bool ok = false;
    long v = reqLong(obj, "minute", -1, &ok);
    if (!ok || v < 0 || v > 59) {
      sendJsonError(400, "minute must be an integer 0-59");
      return;
    }
    minute = (int)v;
  }
  if (minute < 0) {
    sendJsonError(400, "Missing minute (0-59)");
    return;
  }

  uint8_t mask = existing ? existing->daysMask : 0x7F;
  if (reqHas(obj, "days")) {
    String ds = reqStr(obj, "days");
    ds.trim();
    ds.toLowerCase();
    if (!focusParseDays(ds.c_str(), mask)) {
      sendJsonError(400, "days must be daily|weekdays|weekends or comma-separated sun,mon,tue,wed,thu,fri,sat");
      return;
    }
  } else if (reqHas(obj, "daysMask")) {
    bool ok = false;
    long v = reqLong(obj, "daysMask", 0, &ok);
    if (!ok || v < 1 || v > 127) {
      sendJsonError(400, "daysMask must be an integer 1-127 (bit 0 Sunday .. bit 6 Saturday)");
      return;
    }
    mask = (uint8_t)v;
  }

  String label = existing ? String(existing->label) : String("");
  if (reqHas(obj, "label")) label = reqStr(obj, "label");
  label.trim();
  if (label.length() > 16) {
    sendJsonError(400, "label must be up to 16 printable ASCII characters");
    return;
  }

  bool enabled = existing ? existing->enabled : true;
  if (reqHas(obj, "enabled")) {
    bool ok = false;
    bool b = reqBool(obj, "enabled", false, &ok);
    if (!ok) {
      sendJsonError(400, "enabled must be true or false");
      return;
    }
    enabled = b;
  }

  char err[96];
  int saved = focusAlarmUpsert((int)id, (uint8_t)hour, (uint8_t)minute, mask, label.c_str(), enabled, err, sizeof(err));
  if (saved < 0) {
    sendJsonError(400, err);
    return;
  }

  JsonDocument out;
  out["ok"] = true;
  out["id"] = saved;
  out["message"] = String("Alarm #") + saved + " saved";
  fillAlarmJson(out["alarm"].to<JsonObject>(), saved, focusAlarms()[saved - 1]);
  sendJsonDoc(out);
}

void handleApiAlarmDelete() {
  JsonDocument doc;
  parseJsonBody(doc);
  JsonObject obj = doc.as<JsonObject>();
  int id = 0;
  if (!readAlarmId(obj, id)) return;
  if (!focusAlarmDelete(id)) {
    sendJsonError(404, "Alarm not found");
    return;
  }
  lastFrame = 0;
  JsonDocument out;
  out["ok"] = true;
  out["id"] = id;
  out["message"] = String("Alarm #") + id + " deleted";
  sendJsonDoc(out);
}

void handleApiAlarmToggle() {
  JsonDocument doc;
  parseJsonBody(doc);
  JsonObject obj = doc.as<JsonObject>();
  int id = 0;
  if (!readAlarmId(obj, id)) return;
  if (!reqHas(obj, "enabled")) {
    sendJsonError(400, "Missing enabled (true or false)");
    return;
  }
  bool ok = false;
  bool enabled = reqBool(obj, "enabled", false, &ok);
  if (!ok) {
    sendJsonError(400, "enabled must be true or false");
    return;
  }
  if (!focusAlarmSetEnabled(id, enabled)) {
    sendJsonError(404, "Alarm not found");
    return;
  }
  if (screenMode == SCREEN_TIMER) lastFrame = 0;
  JsonDocument out;
  out["ok"] = true;
  out["id"] = id;
  out["enabled"] = enabled;
  out["message"] = String("Alarm #") + id + (enabled ? " enabled" : " disabled");
  sendJsonDoc(out);
}

void handleApiAlarmTest() {
  JsonDocument doc;
  parseJsonBody(doc);
  JsonObject obj = doc.as<JsonObject>();
  int id = 0;
  if (!readAlarmId(obj, id)) return;
  unsigned long now = millis();
  if (!focusAlarmTest(id, now)) {
    sendJsonError(404, "Alarm not found");
    return;
  }
  focusWakeForUi(now);
  lastFrame = 0;
  JsonDocument out;
  out["ok"] = true;
  out["id"] = id;
  out["ringing"] = true;
  out["message"] = String("Alarm #") + id + " ringing (test)";
  fillTimerJson(out["timer"].to<JsonObject>(), millis());
  sendJsonDoc(out);
}

void ensureWebServerStarted() {
  if (webServerStarted) return;
  setupWebServer();
  webServerStarted = true;
  Log.println("Web: server started on port 80");
}

void setupWebServer() {
  webServer.on("/", HTTP_GET, handleWebRoot);
  webServer.on("/api/status", HTTP_GET, handleApiStatus);
  webServer.on("/api/expressions", HTTP_GET, handleApiExpressions);
  webServer.on("/api/expression", HTTP_POST, handleApiExpression);
  webServer.on("/api/next", HTTP_POST, handleApiNext);
  webServer.on("/api/auto", HTTP_POST, handleApiAuto);
  webServer.on("/api/mood", HTTP_POST, handleApiMood);
  webServer.on("/api/bond", HTTP_POST, handleApiBond);
  webServer.on("/api/sim", HTTP_POST, handleApiSim);
  webServer.on("/api/weather/refresh", HTTP_POST, handleApiWeatherRefresh);
  webServer.on("/api/night", HTTP_POST, handleApiNight);
  webServer.on("/api/sleep", HTTP_POST, handleApiSleep);
  webServer.on("/api/wake", HTTP_POST, handleApiWake);
  webServer.on("/api/event", HTTP_POST, handleApiEvent);
  webServer.on("/api/reset", HTTP_POST, handleApiReset);
  webServer.on("/api/wifi/scan", HTTP_GET, handleApiScanGet);
  webServer.on("/api/wifi/scan", HTTP_POST, handleApiScanPost);
  webServer.on("/api/wifi/portal", HTTP_POST, handleApiWifiPortal);
  webServer.on("/api/wifi/connect", HTTP_POST, handleApiWifiConnect);
  webServer.on("/api/timer", HTTP_GET, handleApiTimerGet);
  webServer.on("/api/timer", HTTP_POST, handleApiTimerPost);
  webServer.on("/api/canvas", HTTP_GET, handleApiCanvasGet);
  webServer.on("/api/canvas", HTTP_POST, handleApiCanvasPost);
  webServer.on("/api/desk", HTTP_GET, handleApiDeskGet);
  webServer.on("/api/desk", HTTP_POST, handleApiDeskPost);
  webServer.on("/api/reminders", HTTP_GET, handleApiRemindersGet);
  webServer.on("/api/reminders", HTTP_POST, handleApiRemindersPost);
  webServer.on("/api/camera", HTTP_POST, handleApiCameraPost);
  webServer.on("/api/alarms", HTTP_GET, handleApiAlarmsGet);
  webServer.on("/api/alarms", HTTP_POST, handleApiAlarmsPost);
  webServer.on("/api/alarms/delete", HTTP_POST, handleApiAlarmDelete);
  webServer.on("/api/alarms/toggle", HTTP_POST, handleApiAlarmToggle);
  webServer.on("/api/alarms/test", HTTP_POST, handleApiAlarmTest);
  webServer.onNotFound(handleWebNotFound);
  webServer.begin();
}

// =====================================
// BOOT SPLASH
// =====================================
// Animated loading screen (~1.5 s): title, greeting, bouncy mini face, stage
// status text with animated dots and a smoothly filling progress bar. The real
// init (NVS state, touch interrupt, OLED) is already done and WiFi association
// runs in the background while this plays.
void playBootSplash() {
  struct BootStage { const char* label; int pct; unsigned long ms; };
  static const BootStage kStages[] = {
    { "Loading state",  18, 180 },
    { "Touch ready",    36, 220 },
    { "Joining WiFi",   62, 420 },
    { "Almost ready",   86, 320 },
    { "Ready",         100, 280 },
  };
  const int n = (int)(sizeof(kStages) / sizeof(kStages[0]));
  int prevPct = 0;
  for (int i = 0; i < n; i++) {
    unsigned long stageStart = millis();
    unsigned long dur = kStages[i].ms;
    while (true) {
      unsigned long now = millis();
      unsigned long el = now - stageStart;
      float f = (el >= dur) ? 1.0f : (float)el / (float)dur;
      int pct = prevPct + (int)((float)(kStages[i].pct - prevPct) * f + 0.5f);
      renderBootSplash(now, pct, kStages[i].label);
      if (el >= dur) break;
      delay(28);   // ~25-30 fps splash animation
    }
    prevPct = kStages[i].pct;
  }
}

// =====================================
// SETUP
// =====================================
void setup() {
  Serial.begin(115200);
  serialOutBegin();      // all Log.* output is queued and written off the main loop
  delay(300);

  Log.println();
  Log.println("Pocket Sensei Phase 1 starting... (type 'help' for test commands)");
  randomSeed(micros());

  // Touch: capture both edges in an interrupt with timestamp + debounce.
  pinMode(TOUCH_PIN, INPUT_PULLDOWN);
  attachInterrupt(digitalPinToInterrupt(TOUCH_PIN), touchISR, CHANGE);
  if (digitalRead(TOUCH_PIN) == HIGH) {
    // finger already on the pad at boot: seed the initial press
    touchLastEdgeUs = (uint32_t)micros();
    enqueueTouchEvent((uint32_t)millis(), true);
  }

  loadState();
  loadWiFiCreds();
  focusBegin();          // FocusEngine: load timer settings + daily alarms from NVS
  canvasBegin();
  deskBegin();
  reminderBegin(millis());

  Wire.begin(OLED_SDA, OLED_SCL);
  Wire.setClock(400000);
  oled.begin();
  oled.setContrast(deskBrightness());

  printHelp();
  Log.println("Touch: interrupt ready on GPIO4 (falling/rising edges, 8 ms debounce)");

  // Background network worker: weather HTTPS + WiFi scans (never blocks loop).
  netWorkerReady = netWorkerBegin();
  if (!netWorkerReady) Log.println("Net worker: failed to start (weather/scan disabled)");

  // Kick off WiFi association before the splash so it progresses in the background.
  startWiFi();
  lastWiFiAttempt = millis();

  // Animated boot splash with loading bar + face animation.
  playBootSplash();

  // Ignore any touches made during the splash so they don't queue up as gestures.
  TouchEvent ev;
  while (peekTouchEvent(ev)) popTouchEvent();

  unsigned long now = millis();
  lastActivity = now;
  lastFrame = now - FRAME_MS_FACE;   // draw the first face immediately
  lastMoodDecay = now;
  lastStateSave = now;
  lastTimeRefresh = 0;
  nextBlinkAt = now + 2500;
  nextIdleAt = now + 5000;
  nextSaccadeAt = now + 1500;
  gazeX = 0; gazeY = 0; gazeTX = 0; gazeTY = 0;
  pose = EXPR_SMILE;
  pendingPose = EXPR_SMILE;
  hasPending = false;
  reactionUntil = now + 1800;
  holdUntil = reactionUntil;

  // Web server starts before the loop so the dashboard/API and the setup
  // portal are reachable as soon as an interface is up.
  ensureWebServerStarted();
  bootAt = millis();
  loopLastAt = bootAt;
  loopMaxGapMs = 0;
}

// =====================================
// MAIN LOOP
// =====================================
void loop() {
  unsigned long now = millis();
  if (loopLastAt != 0) {
    uint32_t gap = (uint32_t)(now - loopLastAt);
    if (gap > loopMaxGapMs) loopMaxGapMs = gap;
  }
  loopLastAt = now;

  handleSerial();
  handleTouch();

  servicePortal(now);
  if (screenMode == SCREEN_DESK && !strcmp(deskPage(), "portal") && !portalActive)
    deskPortalView(false, PORTAL_SSID, "");
  serviceNet();
  maintainWiFi(now);
  if (webServerStarted) webServer.handleClient();
  if (portalActive) dnsServer.processNextRequest();

  // Refresh the time base after request handlers: they can set lastActivity
  // or frame timers to a newer millis(), and reusing the older timestamp below
  // would make the idle/sleep checks wrap and fire immediately.
  now = millis();

  // clock cache + event auto detection (once a second)
  if (lastTimeRefresh == 0 || now - lastTimeRefresh >= 1000) {
    lastTimeRefresh = now;
    refreshTimeCache();
  }

  updateAnimation(now);

  // focus/timer countdown, phase ring, snooze and daily alarms
  serviceFocus(now);
  if (cameraActive() && (screenMode != SCREEN_CAMERA || focusAlarmRinging() || focusRingActive() || cameraExpired(now))) {
    cameraClear();
    if (screenMode == SCREEN_CAMERA) screenMode = SCREEN_FACE;
    lastActivity = now; lastFrame = 0;
  }
  if (screenMode == SCREEN_REMINDER && !touchDown && now - reminderShownAt >= 30000UL) {
    activeReminder = -1; screenMode = SCREEN_FACE; lastActivity = now; lastFrame = 0;
  }
  if (!touchDown && !focusAlarmRinging() && !focusRingActive() &&
      (sleeping || screenMode == SCREEN_FACE || screenMode == SCREEN_INFO)) {
    int due = reminderTakeDue(now);
    if (due >= 0) {
      if (sleeping) wakeUp();
      if (nightScreen || nightForced) exitNightScreen();
      focusClearInputState();
      tapPending = false; tapCount = 0;
      activeReminder = due; reminderShownAt = now; screenMode = SCREEN_REMINDER;
      lastActivity = now; lastFrame = 0;
    }
  }
  if (screenMode == SCREEN_DESK && !focusAlarmRinging() && !focusRingActive()) {
    deskTick(now);
    if (deskSlideshow()) lastActivity = now;
  }

  // weather overlay (reaction icon + temp) expires after its 6 s window
  if (weatherOverlayUntil != 0 && now >= weatherOverlayUntil) {
    weatherOverlayUntil = 0;
    weatherIcon = realWeatherIcon;
  }

  // weather refresh every 15 min (signed compare avoids unsigned wrap when
  // lastWeatherUpdate was just set this iteration). Skipped while a network
  // job is already in flight and retried on the next loop.
  if (WiFi.status() == WL_CONNECTED && !netBusy &&
      (long)(now - lastWeatherUpdate) >= (long)WEATHER_INTERVAL) {
    requestWeatherFetch(true, false);
  }

  // auto night mode: dim moon+stars screen after 20 s idle at night
  if (!sleeping && !nightScreen && !nightForced && isNightHour() &&
      screenMode == SCREEN_FACE && !focusAlarmRinging() && !focusRingActive() &&
      (now - lastActivity) >= NIGHT_IDLE_MS) {
    enterNightScreen(false);
  }

  // inactivity sleep (2 min) -> OLED power save
  if (!sleeping && (now - lastActivity) >= SLEEP_TIME) {
    enterSleep("inactivity 2min");
  }

  // mood slowly decays while idle (every 5 min, min 10)
  if (now - lastMoodDecay >= MOOD_DECAY_MS) {
    lastMoodDecay = now;
    if (mood > 10) {
      mood--;
      stateDirty = true;
      Log.printf("Mood decay -> %d\n", mood);
    }
  }
  if (stateDirty && now - lastStateSave >= 60000UL) saveState();

  // OLED refresh: alarm ring > focus ring > night > timer screen > info > face
  if (!sleeping) {
    bool alarmRing = focusAlarmRinging();
    bool focusRing = focusRingActive();
    bool timerView = (screenMode == SCREEN_TIMER);
    unsigned long interval = (alarmRing || focusRing) ? FRAME_MS_TIMER
                            : (nightScreen ? FRAME_MS_NIGHT
                            : (screenMode == SCREEN_CAMERA ? 100
                            : (screenMode == SCREEN_DESK ? (!strcmp(deskPage(), "art") ? 250 : 90)
                            : (screenMode == SCREEN_CANVAS ? 1000
                            : (timerView ? FRAME_MS_TIMER
                            : (screenMode == SCREEN_INFO ? FRAME_MS_INFO : FRAME_MS_FACE))))));
    if (now - lastFrame >= interval) {
      lastFrame = now;
      if (alarmRing || focusRing) {
        focusRenderScreen(now, clockStr.c_str());
      } else if (nightScreen) {
        int ox = (int)lroundf(1.2f * sinf((float)now / 19000.0f));
        int oy = (int)lroundf(0.8f * sinf((float)now / 27000.0f + 0.7f));
        renderNight(now, clockStr.c_str(), ox, oy);
      } else if (timerView) {
        focusRenderScreen(now, clockStr.c_str(), touchDown && !gestureConsumed ? now - touchDownAt : 0);
      } else if (screenMode == SCREEN_CAMERA) {
        cameraRender();
      } else if (screenMode == SCREEN_REMINDER) {
        reminderRender(activeReminder);
      } else if (screenMode == SCREEN_DESK) {
        deskRender(now);
      } else if (screenMode == SCREEN_CANVAS) {
        canvasRender();
      } else if (screenMode == SCREEN_INFO) {
        drawInfoScreen();
      } else {
        drawFaceScreen(now);
      }
    }
  }

  delay(2);
}
