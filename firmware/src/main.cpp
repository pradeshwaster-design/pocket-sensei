// =====================================================
// Pocket Sensei - Phase 1 firmware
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
//     5 s bliss -> 8 s euphoric); double tap + 10 s third-press hold = sleep
//   - Mood + bond + touch counter persisted in NVS with offline decay
//   - Night mode (dim moon+stars+clock screen after 20 s idle, 22:00-06:00)
//   - Special-date overlays (Christmas, New Year, Friday, Monday)
//   - Weather reaction + corner weather icon/temp for 6 s
//   - Anti-burn-in drift, 400 kHz I2C, 25 fps face
//   - Serial test CLI (type 'help')
// =====================================================

#include <Arduino.h>
#include <Wire.h>
#include <U8g2lib.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include <ArduinoJson.h>
#include <Preferences.h>
#include <time.h>
#include <math.h>
#include <string.h>

#include "secrets.h"
#include "face.h"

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
const unsigned long FRAME_MS_NIGHT     = 150;
const unsigned long LONG_PRESS_MS      = 700;    // hold this long -> begin hold soothing (cute)
const unsigned long HOLD_SLEEP_MS      = 10000;  // double tap + hold third press this long -> sleep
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
const int BRIGHT_NORMAL = 180;
const int BRIGHT_NIGHT  = 90;

// =====================================
// STATE
// =====================================
enum ScreenMode : uint8_t { SCREEN_FACE = 0, SCREEN_INFO = 1 };

ScreenMode screenMode = SCREEN_FACE;
bool sleeping = false;
bool nightScreen = false;
bool nightForced = false;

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

// sleep combo: double tap, then press + hold the third press for 10 s
bool sleepCandidate = false;   // third press is down inside the double-tap window
bool sleepArmed = false;       // held past SLEEP_ARM_MS, showing SLEEPY + countdown
int sleepArmLoggedSec = -1;    // last whole second announced during the armed hold

// hold-duration soothing level (1 cute .. 4 euphoric), kept for the linger log
int holdSoothingLevel = 0;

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

// time cache
bool timeValid = false;
int curHour = -1, curWday = -1, curMon = -1, curMday = -1;
String clockStr = "--:--";
String dateStr = "--/--/----";
unsigned long lastTimeRefresh = 0;

// housekeeping
unsigned long lastActivity = 0;
unsigned long lastFrame = 0;

// forward declarations
void saveState(bool force = false);
void showExpression(Expression e, const char* source);
void startReaction(Expression e, unsigned long ms);
void exitNightScreen();
void enterSleep(const char* reason);
void wakeUp();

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
  Serial.printf("State loaded: mood=%d bond=%d touches=%lu lastSeen=%lu\n",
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
        Serial.printf("Offline decay: %lu h away, mood %d -> %d\n", (unsigned long)hours, before, mood);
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
    Serial.printf("NTP synced: %02d-%02d-%04d %02d:%02d\n",
                  t.tm_mday, t.tm_mon + 1, t.tm_year + 1900, t.tm_hour, t.tm_min);
    applyOfflineDecay();
  }
  curHour = t.tm_hour;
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
    Serial.printf("Event: %s\n", eventName(autoEvent));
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
  Serial.printf("Reaction: %s (%lu ms)\n", expressionName(e), ms);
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
  oled.setContrast(BRIGHT_NIGHT);
  lastActivity = now;
  Serial.printf("Night mode on (%s)\n", forced ? "forced" : "idle at night");
}

void exitNightScreen() {
  if (!nightScreen && !nightForced) return;
  nightScreen = false;
  nightForced = false;
  if (!sleeping) oled.setContrast(BRIGHT_NORMAL);
  Serial.println("Night mode off");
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
  reactionUntil = 0;
  holdUntil = 0;
  nightScreen = false;
  nightForced = false;
  blinkPhase = 0;
  oled.setContrast(BRIGHT_NORMAL);
  oled.setPowerSave(1);
  Serial.printf("Sleeping (%s)\n", reason);
}

void wakeUp() {
  if (!sleeping) return;
  unsigned long now = millis();
  sleeping = false;
  oled.setPowerSave(0);
  oled.setContrast(BRIGHT_NORMAL);
  nightScreen = false;
  nightForced = false;
  // stretch awake: WAKING pose for a moment, then back to idle
  holdForever = false;
  endLiveMode(false);
  sleepCandidate = false;
  sleepArmed = false;
  sleepArmLoggedSec = -1;
  holdSoothingLevel = 0;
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

bool updateWeather(bool triggerReaction) {
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("Weather: no WiFi connection");
    return false;
  }

  WiFiClientSecure client;
  client.setInsecure();
  HTTPClient https;

  String url =
    "https://api.open-meteo.com/v1/forecast"
    "?latitude=" + String(LATITUDE, 4) +
    "&longitude=" + String(LONGITUDE, 4) +
    "&current=temperature_2m,weather_code";

  bool ok = false;
  if (https.begin(client, url)) {
    https.setTimeout(8000);
    int code = https.GET();
    if (code == HTTP_CODE_OK) {
      // getString() decodes chunked transfer encoding used by the API
      String payload = https.getString();
      JsonDocument doc;
      DeserializationError error = deserializeJson(doc, payload);
      if (!error &&
          !doc["current"]["temperature_2m"].isNull() &&
          !doc["current"]["weather_code"].isNull()) {
        temperature = doc["current"]["temperature_2m"].as<float>();
        weatherCode = doc["current"]["weather_code"].as<int>();
        weatherAvailable = true;
        realWeatherIcon = weatherIconFromCode(weatherCode);
        weatherIcon = realWeatherIcon;
        ok = true;
        Serial.printf("Weather updated: %.1f C, code %d (%s)\n",
                      temperature, weatherCode, getWeatherText());
        if (triggerReaction) {
          unsigned long now = millis();
          Expression e = weatherReactionExpr(weatherIcon);
          startReaction(e, WEATHER_REACTION_MS);
          weatherOverlayUntil = now + WEATHER_REACTION_MS;
          // glance toward the weather icon in the top-right corner
          gazeTX = 4; gazeTY = -2;
          nextSaccadeAt = now + WEATHER_REACTION_MS;
          Serial.printf("Weather reaction: %s + %s icon, %.0f C\n",
                        expressionName(e), getWeatherText(), temperature);
        }
      } else {
        Serial.printf("Weather parse error: %s\n", error.c_str());
      }
    } else {
      Serial.printf("Weather request failed: HTTP %d\n", code);
    }
    https.end();
  }
  return ok;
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

  // weather
  oled.setFont(u8g2_font_5x8_tf);
  if (weatherAvailable) {
    String wt = String(temperature, 1) + "C " + getWeatherText();
    oled.drawStr(2, 62, wt.c_str());
  } else {
    oled.drawStr(2, 62, "Weather unavailable");
  }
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
    ctx.sleepSecLeft = (held >= HOLD_SLEEP_MS) ? 0 : (int)((HOLD_SLEEP_MS - held + 999UL) / 1000UL);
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
    oled.setContrast(BRIGHT_NORMAL);
    nightScreen = false;
    nightForced = false;
  }
  if (nightScreen || nightForced) {
    nightScreen = false;
    nightForced = false;
    oled.setContrast(BRIGHT_NORMAL);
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
  requestPose(e);
  Serial.printf("Expression: %s (%d/%d) [%s]\n",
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
    oled.setContrast(BRIGHT_NORMAL);
  }
  nightScreen = false;
  nightForced = false;
  oled.setContrast(BRIGHT_NORMAL);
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
  nextIdleAt = now + 600;
  nextSaccadeAt = now + 800;
  requestPose(EXPR_SMILE);
  Serial.println("Auto idle mode");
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
    Serial.printf("Live %s ended at x%d (last level %s)\n",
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
      Serial.printf("Live rapid x%d - angry! keep tapping: x8 furious, x12 enraged, x16 livid\n", liveTaps);
    } else if (liveLevel == 2) {
      addMood(-4);
      Serial.printf("Escalated x%d - FURIOUS! keep tapping: x12 enraged, x16 livid\n", liveTaps);
    } else if (liveLevel == 3) {
      addMood(-5);
      Serial.printf("Escalated x%d - ENRAGED! keep tapping: x16 livid\n", liveTaps);
    } else {
      addMood(-6);
      Serial.printf("Escalated x%d - LIVID!! (max anger)\n", liveTaps);
    }
  } else {
    startReaction(kCalmExpr[idx], kCalmMs[idx]);
    setLastGesture(kCalmGesture[idx]);
    if (liveLevel == 1) {
      addMood(3); addBond(2);
      Serial.printf("Live calm x%d - gentle pats (cute)! keep tapping: x6 love, x10 bliss, x15 euphoric\n", liveTaps);
    } else if (liveLevel == 2) {
      addMood(3); addBond(1);
      Serial.printf("Escalated x%d - petting (love, hearts)! keep tapping: x10 bliss, x15 euphoric\n", liveTaps);
    } else if (liveLevel == 3) {
      addMood(2); addBond(1);
      Serial.printf("Escalated x%d - bliss! keep tapping: x15 euphoric\n", liveTaps);
    } else {
      addMood(2); addBond(1);
      Serial.printf("Escalated x%d - EUPHORIC!! (max soothing)\n", liveTaps);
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
  Serial.printf("Taps: x%d, avg gap %lu ms -> live %s (reacting now)\n",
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
    Serial.printf("Soothing escalated L%d - %s (held %.1f s)\n",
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
  Serial.printf("Soothing released: %s after %.1f s (lingers %.1f s)\n",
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
  Serial.println("Long press - soothing: cute (hold 2.5 s love, 5 s bliss, 8 s euphoric)");
}

void handleResolvedTaps(int n) {
  if (n <= 0) return;   // never treat an empty sequence as a gesture
  unsigned long avgGap = (n > 1) ? (lastTapAt - firstTapAt) / (unsigned long)(n - 1) : 0;
  Serial.printf("Taps: x%d, avg gap %lu ms\n", n, avgGap);

  if (n == 1) {
    // single tap: toggle face <-> info (boop on returning to face)
    setLastGesture("single");
    holdForever = false;
    holdUntil = 0;
    reactionUntil = 0;
    if (screenMode == SCREEN_FACE) {
      screenMode = SCREEN_INFO;
      Serial.println("Single tap - info screen");
    } else {
      screenMode = SCREEN_FACE;
      requestPose(EXPR_SMILE);
      Serial.println("Single tap - face (boop)");
    }
    addMood(2);
    touches += 1;
    stateDirty = true;
  } else if (n == 2) {
    // double tap: affection reaction
    setLastGesture("double");
    screenMode = SCREEN_FACE;
    static const Expression loveSet[] = { EXPR_LOVE, EXPR_LOVE, EXPR_KISS, EXPR_WINK, EXPR_CUTE, EXPR_SHY };
    startReaction(loveSet[random(0, 6)], 4000);
    Serial.println("Double tap - love reaction");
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

void onTouchPress(uint32_t ts) {
  // a previous tap sequence that timed out before this press resolves first
  if (tapPending && !touchDown && (int32_t)(ts - tapResolveAt) > 0) flushPendingTaps();

  touchDown = true;
  touchDownAt = ts;
  gestureConsumed = false;
  longPressFired = false;
  sleepCandidate = false;
  sleepArmed = false;
  sleepArmLoggedSec = -1;
  lastActivity = ts;

  if (sleeping) {
    wakeUp();
    gestureConsumed = true;      // waking tap must not toggle screens / trigger gestures
    setLastGesture("wake");
    Serial.println("Touched - woke from sleep");
    return;
  }
  if (nightScreen || nightForced) {
    exitNightScreen();
    gestureConsumed = true;      // tap only exits night screen
    setLastGesture("night wake");
    Serial.println("Night wake - night screen dismissed");
    return;
  }

  // double tap + immediate third press: holding that third press 10 s sleeps.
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
      enterSleep("double-tap + hold 10s");
      Serial.println("Sleep: double-tap + hold 10 s - forced sleep");
    } else {
      holdUntil = 0;
      reactionUntil = 0;
      nextIdleAt = ts + 500;
      lastActivity = ts;
      sleepArmLoggedSec = -1;
      setLastGesture("sleep-cancel");
      Serial.printf("Sleep cancelled - released after %.1f s (need full 10 s hold)\n", (double)duration / 1000.0);
    }
    return;
  }
  if (sleepArmed) {
    sleepArmed = false;
    if (duration >= HOLD_SLEEP_MS) {
      setLastGesture("sleep");
      enterSleep("double-tap + hold 10s");
      Serial.println("Sleep: double-tap + hold 10 s - forced sleep");
    } else {
      holdUntil = 0;
      reactionUntil = 0;
      nextIdleAt = ts + 500;
      lastActivity = ts;
      sleepArmLoggedSec = -1;
      setLastGesture("sleep-cancel");
      Serial.printf("Sleep cancelled - released after %.1f s (need full 10 s hold)\n", (double)duration / 1000.0);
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
  unsigned long held = now - touchDownAt;

  // third press after a double tap: arm SLEEPY after 350 ms, sleep at 10 s
  if (sleepCandidate) {
    if (held >= HOLD_SLEEP_MS) {
      sleepCandidate = false;
      tapPending = false;
      tapCount = 0;
      gestureConsumed = true;
      setLastGesture("sleep");
      enterSleep("double-tap + hold 10s");
      Serial.println("Sleep: double-tap + hold 10 s - forced sleep");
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
      Serial.printf("Sleep armed - KEEP HOLDING %.1f s more to sleep (10 s total; watch the OLED countdown, release cancels)\n",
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
      enterSleep("double-tap + hold 10s");
      Serial.println("Sleep: double-tap + hold 10 s - forced sleep");
    } else {
      int left = (int)((HOLD_SLEEP_MS - held + 999UL) / 1000UL);
      if (left != sleepArmLoggedSec) {
        sleepArmLoggedSec = left;
        Serial.printf("Sleep countdown: %d s left (keep holding)\n", left);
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

  // end live tap escalation after a pause
  if (liveMode != LIVE_NONE && !touchDown && (int32_t)(now - liveEndAt) >= 0) {
    endLiveMode(true);
  }

  // resolve a pending 1..3 tap sequence after a short silence
  if (tapPending && !touchDown && (int32_t)(now - tapResolveAt) >= 0) {
    flushPendingTaps();
  }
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
  Serial.printf("touch: pin=%d down=%d pending=%d taps=%d ring=%u irq=%lu dropped=%lu skipped=%lu\n",
                digitalRead(TOUCH_PIN) == HIGH ? 1 : 0, touchDown ? 1 : 0,
                tapPending ? 1 : 0, tapCount, used,
                (unsigned long)irq, (unsigned long)drops, (unsigned long)skips);
  Serial.printf("touch: lastGesture=%s (%lu s ago) lastTapLen=%lu ms\n",
                lastGesture, lastGestureAt ? (now - lastGestureAt) / 1000UL : 0UL,
                (unsigned long)lastTapDurationMs);
  Serial.printf("touch: live=%s x%d lvl=%d sleepCand=%d sleepArmed=%d sootheLvl=%d\n",
                liveMode == LIVE_RAPID ? "rapid" : (liveMode == LIVE_CALM ? "calm" : "none"),
                liveTaps, liveLevel, sleepCandidate ? 1 : 0, sleepArmed ? 1 : 0, holdSoothingLevel);
}

// queue synthetic press/release edges into the same ring the ISR uses
void scheduleSimTaps(int taps, unsigned long periodMs) {
  uint32_t base = (uint32_t)millis() + 40;
  for (int i = 0; i < taps; i++) {
    uint32_t pressAt = base + (uint32_t)(i * periodMs);
    enqueueTouchEvent(pressAt, true);
    enqueueTouchEvent(pressAt + (uint32_t)SIM_TAP_LEN_MS, false);
  }
  Serial.printf("Sim: queued %d tap(s), %lu ms apart\n", taps, periodMs);
}

void printHelp() {
  Serial.println();
  Serial.println("Pocket Sensei Phase 1 - serial commands:");
  Serial.println("  help                        this help");
  Serial.println("  list                        list all 37 expressions");
  Serial.println("  show <n|name>               hold one expression (e.g. show 6, love, or just 6)");
  Serial.println("  next                        next expression in the list");
  Serial.println("  face | auto                 back to autonomous idle faces");
  Serial.println("  info                        runtime state (pose, blink, mood, touch, wifi...)");
  Serial.println("  stats                       mood / bond / touches");
  Serial.println("  touch                       touch diagnostics (pin, IRQ count, queue, live state, last gesture)");
  Serial.println("  sim <gesture>               test gestures without the pad (same event queue):");
  Serial.println("                              tap, double, triple, cancel");
  Serial.println("                              pats, pet, bliss, euphoric  (calm live escalation)");
  Serial.println("                              rapid, furious, enraged, livid  (anger escalation)");
  Serial.println("                              long, soothe  (hold-duration soothing)");
  Serial.println("                              sleep  (double tap + hold third press 10 s)");
  Serial.println("  mood <0-100>                set mood");
  Serial.println("  bond <0-100>                set bond");
  Serial.println("  weather                     fetch weather now + trigger reaction");
  Serial.println("  event <christmas|newyear|friday|monday|off|auto>");
  Serial.println("  icon <clear|cloudy|rain|snow|storm|fog|off>  weather reaction demo");
  Serial.println("  night on | night off        force night screen on/off");
  Serial.println("  sleep | wake                force OLED sleep / wake");
  Serial.println("  reset                       reset mood=70 bond=5 touches=0");
  Serial.println();
}

void printExprList() {
  Serial.printf("Expressions (%d):\n", (int)EXPR_COUNT);
  for (int i = 0; i < (int)EXPR_COUNT; i++) {
    Serial.printf("  %2d  %s\n", i, expressionName((Expression)i));
  }
}

void printStats() {
  Serial.printf("stats: mood=%d bond=%d touches=%lu lastSeen=%lu\n",
                mood, bond, (unsigned long)touches, (unsigned long)lastSeenEpoch);
}

void printInfo() {
  unsigned long now = millis();
  const char* scr = nightScreen ? "NIGHT" : (screenMode == SCREEN_INFO ? "INFO" : "FACE");
  Serial.printf("info: screen=%s sleeping=%d nightForced=%d idle=%lu s\n",
                scr, sleeping ? 1 : 0, nightForced ? 1 : 0, (now - lastActivity) / 1000UL);
  Serial.printf("info: pose=%s target=%s blink=%d gaze=%d,%d\n",
                expressionName(pose), expressionName(hasPending ? pendingPose : pose),
                currentBlink(now), (int)lroundf(gazeX), (int)lroundf(gazeY));
  Serial.printf("info: mood=%d bond=%d touches=%lu hold=%s\n",
                mood, bond, (unsigned long)touches,
                holdForever ? "forever" : (now < holdUntil ? "temp" : "none"));
  Serial.printf("info: time=%s date=%s valid=%d hour=%d event=%s (auto=%s forced=%d)\n",
                clockStr.c_str(), dateStr.c_str(), timeValid ? 1 : 0, curHour,
                eventName(effectiveEvent()), eventName(autoEvent), hasForcedEvent ? 1 : 0);
  Serial.printf("info: wifi=%d ip=%s rssi=%d weather=%d %.1fC %s icon=%d\n",
                WiFi.status() == WL_CONNECTED ? 1 : 0,
                WiFi.localIP().toString().c_str(), WiFi.RSSI(),
                weatherAvailable ? 1 : 0, (double)temperature, getWeatherText(),
                (int)weatherIcon);
  Serial.printf("info: touch down=%d pending=%d taps=%d last=%s irq=%lu dropped=%lu\n",
                touchDown ? 1 : 0, tapPending ? 1 : 0, tapCount, lastGesture,
                (unsigned long)touchIrqCount, (unsigned long)touchDrops);
  Serial.printf("info: live=%s x%d lvl=%d sleepCand=%d sleepArmed=%d sootheLvl=%d\n",
                liveMode == LIVE_RAPID ? "rapid" : (liveMode == LIVE_CALM ? "calm" : "none"),
                liveTaps, liveLevel, sleepCandidate ? 1 : 0, sleepArmed ? 1 : 0, holdSoothingLevel);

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
    else Serial.printf("Unknown expression '%s' (0..%d, try 'list')\n", cmd.c_str(), (int)EXPR_COUNT - 1);
    return;
  }

  if (cmd == "help" || cmd == "?") {
    printHelp();
  } else if (cmd == "list") {
    printExprList();
  } else if (cmd == "show") {
    if (arg.length() == 0) {
      Serial.println("Usage: show <n|name>   (try 'list')");
      return;
    }
    Expression e;
    if (!expressionFromName(arg.c_str(), e)) {
      Serial.printf("Unknown expression '%s' (try 'list')\n", arg.c_str());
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
    if (touchDown) {
      Serial.println("Sim ignored: touch input is currently down");
      return;
    }
    if (touchQueueUsed() > 0) {
      Serial.println("Sim ignored: touch events are still queued (try again in a second)");
      return;
    }
    if (tapPending) flushPendingTaps();
    endLiveMode(false);
    if (sleeping) {
      wakeUp();
      Serial.println("Sim: woke device first");
    }
    if (nightScreen || nightForced) {
      exitNightScreen();
      Serial.println("Sim: exited night mode first");
    }
    screenMode = SCREEN_FACE;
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
      Serial.println("Sim: long press (held 0.9 s -> cute soothing, then lingers)");
    } else if (arg == "soothe") {
      // held past 10 s on purpose: hold soothing must never sleep (sleep needs double tap + hold)
      uint32_t base = (uint32_t)millis() + 40;
      enqueueTouchEvent(base, true);
      enqueueTouchEvent(base + 10500, false);
      Serial.println("Sim: hold 10.5 s (cute -> love -> bliss -> euphoric; stays soothing past 10 s, never sleeps)");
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
      Serial.println("Sim: double tap + hold third press 1.5 s then release (sleep cancelled)");
    } else if (arg == "sleep") {
      // double tap, then immediately press + hold the third press for 10.2 s
      uint32_t base = (uint32_t)millis() + 40;
      for (int i = 0; i < 2; i++) {
        uint32_t pressAt = base + (uint32_t)(i * 180);
        enqueueTouchEvent(pressAt, true);
        enqueueTouchEvent(pressAt + (uint32_t)SIM_TAP_LEN_MS, false);
      }
      uint32_t holdAt = base + 360;   // 180 ms after 2nd press, inside the 380 ms window
      enqueueTouchEvent(holdAt, true);
      enqueueTouchEvent(holdAt + 10250, false);
      Serial.println("Sim: double tap + hold third press 10.2 s (sleeps at 10 s; send wake or tap to wake)");
    } else {
      Serial.println("Usage: sim <tap|double|triple|pats|pet|bliss|euphoric|rapid|furious|enraged|livid|long|soothe|cancel|sleep>");
    }
  } else if (cmd == "mood") {
    if (arg.length() == 0) { Serial.println("Usage: mood <0-100>"); return; }
    mood = clampInt(arg.toInt(), 0, 100);
    stateDirty = true;
    saveState(true);
    Serial.printf("Mood set to %d\n", mood);
  } else if (cmd == "bond") {
    if (arg.length() == 0) { Serial.println("Usage: bond <0-100>"); return; }
    bond = clampInt(arg.toInt(), 0, 100);
    stateDirty = true;
    saveState(true);
    Serial.printf("Bond set to %d\n", bond);
  } else if (cmd == "weather") {
    lastActivity = now;
    bool ok = updateWeather(true);
    Serial.printf("Weather fetch %s\n", ok ? "OK" : "FAILED");
    lastWeatherUpdate = millis();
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
      Serial.println("Weather overlay cleared");
      lastActivity = now;
      return;
    } else {
      Serial.println("Usage: icon <clear|cloudy|rain|snow|storm|fog|off>");
      return;
    }
    Expression e = weatherReactionExpr(wi);
    startReaction(e, WEATHER_REACTION_MS);
    weatherIcon = wi;
    weatherOverlayUntil = millis() + WEATHER_REACTION_MS;
    gazeTX = 4; gazeTY = -2;
    nextSaccadeAt = millis() + WEATHER_REACTION_MS;
    lastActivity = millis();
    Serial.printf("Weather demo: %s + %s icon\n", expressionName(e), arg.c_str());
  } else if (cmd == "event") {
    if (arg == "auto") {
      hasForcedEvent = false;
      Serial.printf("Event override cleared; auto event = %s\n", eventName(autoEvent));
    } else if (arg == "off" || arg == "none") {
      hasForcedEvent = true;
      forcedEvent = EVT_NONE;
      Serial.println("Event overlay: off");
    } else if (arg == "christmas" || arg == "xmas") {
      hasForcedEvent = true;
      forcedEvent = EVT_CHRISTMAS;
      Serial.println("Event overlay: Christmas (Santa hat)");
    } else if (arg == "newyear" || arg == "new-year" || arg == "new_year") {
      hasForcedEvent = true;
      forcedEvent = EVT_NEWYEAR;
      Serial.println("Event overlay: New Year (fireworks)");
    } else if (arg == "friday") {
      hasForcedEvent = true;
      forcedEvent = EVT_FRIDAY;
      Serial.println("Event overlay: Friday (Fri-yay!)");
    } else if (arg == "monday") {
      hasForcedEvent = true;
      forcedEvent = EVT_MONDAY;
      Serial.println("Event overlay: Monday (Ugh, Mon)");
    } else {
      Serial.println("Usage: event <christmas|newyear|friday|monday|off|auto>");
      return;
    }
    lastActivity = now;
  } else if (cmd == "night") {
    if (arg == "on") {
      enterNightScreen(true);
    } else if (arg == "off") {
      if (nightScreen || nightForced) {
        nightScreen = false;
        nightForced = false;
        if (!sleeping) oled.setContrast(BRIGHT_NORMAL);
        Serial.println("Night mode off");
      } else {
        Serial.println("Night mode already off");
      }
      lastActivity = now;
    } else {
      Serial.println("Usage: night on|off");
    }
  } else if (cmd == "sleep") {
    enterSleep("CLI");
  } else if (cmd == "wake") {
    if (sleeping) {
      wakeUp();
      Serial.println("Woke (CLI)");
    } else {
      Serial.println("Already awake");
    }
  } else if (cmd == "reset") {
    mood = 70;
    bond = 5;
    touches = 0;
    stateDirty = true;
    saveState(true);
    Serial.println("Reset: mood=70 bond=5 touches=0");
  } else if (arg.length() == 0 && cmd.length() > 0) {
    Serial.printf("Unknown command '%s' (try 'help')\n", cmd.c_str());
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
// WIFI
// =====================================
void startWiFi() {
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  lastWiFiAttempt = millis();
}

void maintainWiFi() {
  unsigned long now = millis();

  if (WiFi.status() == WL_CONNECTED) {
    if (!wifiWasConnected) {
      wifiWasConnected = true;
      Serial.printf("WiFi connected: IP=%s  RSSI=%d dBm\n",
                    WiFi.localIP().toString().c_str(), WiFi.RSSI());
      configTime(19800, 0, "pool.ntp.org", "time.google.com");
      lastTimeRefresh = 0;   // refresh clock as soon as NTP answers
      updateWeather(true);
      lastWeatherUpdate = now;
    }
    return;
  }

  if (wifiWasConnected) {
    wifiWasConnected = false;
    Serial.println("WiFi connection lost");
  }

  if (now - lastWiFiAttempt >= WIFI_RETRY_INTERVAL) {
    lastWiFiAttempt = now;
    Serial.println("WiFi retry...");
    WiFi.disconnect();
    WiFi.begin(WIFI_SSID, WIFI_PASS);
  }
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
  delay(300);

  Serial.println();
  Serial.println("Pocket Sensei Phase 1 starting... (type 'help' for test commands)");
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

  Wire.begin(OLED_SDA, OLED_SCL);
  Wire.setClock(400000);
  oled.begin();
  oled.setContrast(BRIGHT_NORMAL);

  printHelp();
  Serial.println("Touch: interrupt ready on GPIO4 (falling/rising edges, 8 ms debounce)");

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
}

// =====================================
// MAIN LOOP
// =====================================
void loop() {
  unsigned long now = millis();

  handleSerial();
  handleTouch();

  // clock cache + event auto detection (once a second)
  if (lastTimeRefresh == 0 || now - lastTimeRefresh >= 1000) {
    lastTimeRefresh = now;
    refreshTimeCache();
  }

  maintainWiFi();
  updateAnimation(now);

  // weather overlay (reaction icon + temp) expires after its 6 s window
  if (weatherOverlayUntil != 0 && now >= weatherOverlayUntil) {
    weatherOverlayUntil = 0;
    weatherIcon = realWeatherIcon;
  }

  // weather refresh every 15 min
  if (WiFi.status() == WL_CONNECTED && now - lastWeatherUpdate >= WEATHER_INTERVAL) {
    lastWeatherUpdate = now;
    updateWeather(true);
  }

  // auto night mode: dim moon+stars screen after 20 s idle at night
  if (!sleeping && !nightScreen && !nightForced && isNightHour() &&
      screenMode == SCREEN_FACE && (now - lastActivity) >= NIGHT_IDLE_MS) {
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
      Serial.printf("Mood decay -> %d\n", mood);
    }
  }
  if (stateDirty && now - lastStateSave >= 60000UL) saveState();

  // OLED refresh
  if (!sleeping) {
    unsigned long interval = nightScreen ? FRAME_MS_NIGHT
                            : (screenMode == SCREEN_INFO ? FRAME_MS_INFO : FRAME_MS_FACE);
    if (now - lastFrame >= interval) {
      lastFrame = now;
      if (nightScreen) {
        int ox = (int)lroundf(1.2f * sinf((float)now / 19000.0f));
        int oy = (int)lroundf(0.8f * sinf((float)now / 27000.0f + 0.7f));
        renderNight(now, clockStr.c_str(), ox, oy);
      } else if (screenMode == SCREEN_INFO) {
        drawInfoScreen();
      } else {
        drawFaceScreen(now);
      }
    }
  }

  delay(2);
}
