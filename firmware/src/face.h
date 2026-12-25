// =====================================================
// Pocket Sensei - FaceEngine
// Vector face drawing for 0.96" SSD1306 128x64 OLED
// =====================================================
#pragma once

#include <Arduino.h>
#include <U8g2lib.h>

extern U8G2_SSD1306_128X64_NONAME_F_HW_I2C oled;

// 37 expressions (indices 0..32 are stable; new levels are appended)
enum Expression : uint8_t {
  EXPR_NEUTRAL = 0,
  EXPR_SMILE,
  EXPR_HAPPY,
  EXPR_EXCITED,
  EXPR_LAUGH,
  EXPR_WINK,
  EXPR_LOVE,
  EXPR_KISS,
  EXPR_CUTE,
  EXPR_SHY,
  EXPR_SAD,
  EXPR_CRY,
  EXPR_ANGRY,
  EXPR_FURIOUS,
  EXPR_SURPRISED,
  EXPR_CURIOUS,
  EXPR_SUSPICIOUS,
  EXPR_CONFUSED,
  EXPR_THINKING,
  EXPR_BORED,
  EXPR_SLEEPY,
  EXPR_ASLEEP,
  EXPR_WAKING,
  EXPR_DIZZY,
  EXPR_KO,
  EXPR_SICK,
  EXPR_COLD,
  EXPR_HOT,
  EXPR_SCARED,
  EXPR_MISCHIEF,
  EXPR_PROUD,
  EXPR_ZEN,
  EXPR_ROBOT,
  EXPR_ENRAGED,
  EXPR_LIVID,
  EXPR_BLISS,
  EXPR_EUPHORIC,
  EXPR_COUNT
};

const char* expressionName(Expression e);
bool expressionFromName(const char* name, Expression& out);

// Calendar events / skins
enum EventType : uint8_t {
  EVT_NONE = 0,
  EVT_CHRISTMAS,
  EVT_NEWYEAR,
  EVT_FRIDAY,
  EVT_MONDAY
};

// Weather icons for the small weather overlay
enum WeatherIcon : uint8_t {
  WI_NONE = 0,
  WI_CLEAR,
  WI_CLOUDY,
  WI_RAIN,
  WI_SNOW,
  WI_STORM,
  WI_FOG
};

struct FaceContext {
  Expression expr = EXPR_NEUTRAL;
  int gazeX = 0;          // -5..5 px
  int gazeY = 0;          // -3..3 px
  int blink = 0;          // 0 open .. 100 closed
  int bob = 0;            // micro-bob in px (-2..2)
  int ox = 0;             // anti-burn-in drift
  int oy = 0;
  uint32_t now = 0;       // millis for animation phases
  WeatherIcon weatherIcon = WI_NONE;
  float temp = 0;
  bool hasWeather = false;
  EventType event = EVT_NONE;
  // sleep combo armed: fixed countdown + progress bar while the finger is held
  bool sleepArm = false;
  int sleepTenthsLeft = 0;      // tenths of a second remaining until sleep
  float sleepProgress = 0.0f;   // 0..1 progress toward the 6.5 s hold
};

// Draws the whole face (clears buffer + sends it to the OLED).
void renderFace(const FaceContext& ctx);

// Night screen: crescent moon, twinkling stars, floating Zzz and clock.
void renderNight(uint32_t now, const char* clockText, int ox, int oy);

// Animated boot splash: title, greeting, bouncy mini face, status text with
// animated dots and a progress bar (percent 0..100).
void renderBootSplash(uint32_t now, int percent, const char* status);
