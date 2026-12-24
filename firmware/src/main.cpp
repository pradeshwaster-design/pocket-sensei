// =====================================================
// Pocket Sensei
// ESP32-C3 desk companion
//
// Hardware:
//   OLED  : 0.96" SSD1306 128x64 I2C  SDA=GPIO5  SCL=GPIO6
//   Touch : TTP223 (momentary, active HIGH, A/B open) -> GPIO4
// =====================================================

#include <Arduino.h>
#include <Wire.h>
#include <U8g2lib.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include <ArduinoJson.h>
#include <time.h>

#include "secrets.h"

// =====================================
// PIN CONFIGURATION
// =====================================
#define OLED_SDA  5
#define OLED_SCL  6
#define TOUCH_PIN 4

const float LATITUDE  = 9.9252;
const float LONGITUDE = 78.1198;

// =====================================
// OLED (0.96" SSD1306 128x64)
// =====================================
U8G2_SSD1306_128X64_NONAME_F_HW_I2C oled(
  U8G2_R0,
  U8X8_PIN_NONE,
  OLED_SCL,
  OLED_SDA
);

// =====================================
// SCREEN MODE
// =====================================
enum ScreenMode {
  EMOJI_MODE,
  INFO_MODE
};

ScreenMode screenMode = EMOJI_MODE;

// =====================================
// PET FACE
// =====================================
enum Face {
  SMILE,
  LOOK_LEFT,
  LOOK_RIGHT,
  BLINK,
  CUTE,
  ANGRY
};

Face face = SMILE;

bool sleeping = false;
bool touchWasPressed = false;
bool longPressHandled = false;

unsigned long touchStartTime = 0;
unsigned long lastActivity = 0;
unsigned long lastFrame = 0;
unsigned long lastAnimation = 0;
unsigned long lastWeatherUpdate = 0;
unsigned long longPressStart = 0;
unsigned long expressionUntil = 0;

const unsigned long LONG_PRESS_TIME = 700;
const unsigned long SLEEP_TIME = 120000;
const unsigned long WEATHER_INTERVAL = 900000;
const unsigned long WIFI_RETRY_INTERVAL = 30000;

float temperature = 0;
int weatherCode = -1;
bool weatherAvailable = false;

int animationStep = 0;

// =====================================
// WIFI STATE
// =====================================
bool wifiWasConnected = false;
unsigned long lastWiFiAttempt = 0;

void startWiFi() {
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  lastWiFiAttempt = millis();
}

// =====================================
// WEATHER
// =====================================
const char* getWeatherText() {
  if (weatherCode == 0) return "Clear";
  if (weatherCode >= 1 && weatherCode <= 3) return "Cloudy";
  if (weatherCode >= 45 && weatherCode <= 48) return "Fog";
  if (weatherCode >= 51 && weatherCode <= 67) return "Rain";
  if (weatherCode >= 71 && weatherCode <= 77) return "Snow";
  if (weatherCode >= 80 && weatherCode <= 82) return "Showers";
  if (weatherCode >= 95) return "Storm";

  return "Weather";
}

void updateWeather() {
  if (WiFi.status() != WL_CONNECTED) return;

  WiFiClientSecure client;
  client.setInsecure();

  HTTPClient https;

  String url =
    "https://api.open-meteo.com/v1/forecast"
    "?latitude=" + String(LATITUDE, 4) +
    "&longitude=" + String(LONGITUDE, 4) +
    "&current=temperature_2m,weather_code";

  if (https.begin(client, url)) {
    https.setTimeout(8000);

    int responseCode = https.GET();

    if (responseCode == HTTP_CODE_OK) {
      // getString() decodes the chunked transfer encoding used by the API;
      // passing the raw stream to ArduinoJson fails with InvalidInput
      String payload = https.getString();

      JsonDocument doc;

      DeserializationError error =
        deserializeJson(doc, payload);

      if (!error &&
          !doc["current"]["temperature_2m"].isNull() &&
          !doc["current"]["weather_code"].isNull()) {
        temperature =
          doc["current"]["temperature_2m"].as<float>();

        weatherCode =
          doc["current"]["weather_code"].as<int>();

        weatherAvailable = true;

        Serial.printf("Weather updated: %.1f C, code %d (%s)\n",
                      temperature, weatherCode, getWeatherText());
      } else {
        Serial.printf("Weather parse error: %s\n", error.c_str());
      }
    } else {
      Serial.printf("Weather request failed: HTTP %d\n", responseCode);
    }

    https.end();
  }
}

// =====================================
// TIME
// =====================================
String getClock() {
  struct tm t;

  if (!getLocalTime(&t, 10)) return "--:--";

  char buffer[12];

  strftime(buffer, sizeof(buffer), "%I:%M %p", &t);

  return String(buffer);
}

String getDate() {
  struct tm t;

  if (!getLocalTime(&t, 10)) return "--/--/----";

  char buffer[16];

  strftime(buffer, sizeof(buffer), "%d-%m-%Y", &t);

  return String(buffer);
}

// =====================================
// DRAW EYES
// =====================================
void drawFace() {
  int leftX = 42;
  int rightX = 86;
  int eyeY = 27;

  int lookOffset = 0;

  if (face == LOOK_LEFT) lookOffset = -5;
  if (face == LOOK_RIGHT) lookOffset = 5;

  // Blink
  if (face == BLINK) {
    oled.drawLine(leftX - 12, eyeY, leftX + 12, eyeY);
    oled.drawLine(rightX - 12, eyeY, rightX + 12, eyeY);
  }

  // Normal smile
  else if (face == SMILE ||
           face == LOOK_LEFT ||
           face == LOOK_RIGHT) {

    oled.drawRBox(leftX - 10, eyeY - 12, 20, 25, 8);
    oled.drawRBox(rightX - 10, eyeY - 12, 20, 25, 8);

    // Eye highlights
    oled.setDrawColor(0);
    oled.drawDisc(leftX + lookOffset - 3, eyeY - 5, 3);
    oled.drawDisc(rightX + lookOffset - 3, eyeY - 5, 3);
    oled.setDrawColor(1);
  }

  // Cute expression
  else if (face == CUTE) {
    oled.drawDisc(leftX, eyeY, 11);
    oled.drawDisc(rightX, eyeY, 11);

    oled.setDrawColor(0);
    oled.drawDisc(leftX - 3, eyeY - 4, 3);
    oled.drawDisc(rightX - 3, eyeY - 4, 3);
    oled.setDrawColor(1);

    // Cute cheeks
    oled.drawDisc(22, 43, 3);
    oled.drawDisc(106, 43, 3);
  }

  // Angry expression
  else if (face == ANGRY) {
    oled.drawLine(leftX - 12, 12, leftX + 10, 20);
    oled.drawLine(rightX - 10, 20, rightX + 12, 12);

    oled.drawDisc(leftX, eyeY + 3, 9);
    oled.drawDisc(rightX, eyeY + 3, 9);
  }

  // Mouth
  if (face == ANGRY) {
    oled.drawLine(56, 53, 64, 48);
    oled.drawLine(64, 48, 72, 53);
  } else {
    oled.drawLine(56, 46, 64, 52);
    oled.drawLine(64, 52, 72, 46);
  }
}

// =====================================
// EMOJI ANIMATION
// =====================================
void updateAnimation() {
  unsigned long now = millis();

  if (now - lastAnimation < 1100) return;

  lastAnimation = now;

  animationStep++;

  // Long press expression loop
  if (expressionUntil != 0 && now < expressionUntil) {
    switch (animationStep % 8) {
      case 0:
      case 1:
        face = CUTE;
        break;

      case 2:
        face = LOOK_LEFT;
        break;

      case 3:
        face = CUTE;
        break;

      case 4:
        face = ANGRY;
        break;

      case 5:
        face = LOOK_RIGHT;
        break;

      case 6:
      case 7:
        face = CUTE;
        break;
    }
    return;
  }

  // Normal automatic expressions
  expressionUntil = 0;

  switch (animationStep % 8) {
    case 0:
    case 1:
    case 2:
      face = SMILE;
      break;

    case 3:
      face = LOOK_LEFT;
      break;

    case 4:
      face = SMILE;
      break;

    case 5:
      face = LOOK_RIGHT;
      break;

    case 6:
      face = BLINK;
      break;

    case 7:
      face = SMILE;
      break;
  }
}

// =====================================
// INFORMATION SCREEN
// =====================================
void drawInfoScreen() {
  oled.clearBuffer();

  oled.setFont(u8g2_font_5x8_tf);

  if (WiFi.status() == WL_CONNECTED) {
    oled.drawStr(2, 8, "WiFi OK");
  } else {
    oled.drawStr(2, 8, "WiFi OFF");
  }

  String clockText = getClock();

  // Large clock
  oled.setFont(u8g2_font_10x20_tf);

  int clockWidth = oled.getStrWidth(clockText.c_str());

  oled.drawStr(
    (128 - clockWidth) / 2,
    34,
    clockText.c_str()
  );

  // Date
  oled.setFont(u8g2_font_5x8_tf);

  String dateText = getDate();

  int dateWidth = oled.getStrWidth(dateText.c_str());

  oled.drawStr(
    (128 - dateWidth) / 2,
    45,
    dateText.c_str()
  );

  oled.drawHLine(0, 49, 128);

  // Weather
  if (weatherAvailable) {
    String weatherText =
      String(temperature, 1) + "C " + getWeatherText();

    oled.drawStr(2, 62, weatherText.c_str());
  } else {
    oled.drawStr(2, 62, "Weather unavailable");
  }

  oled.sendBuffer();
}

// =====================================
// SCREEN DRAWING
// =====================================
void drawScreen() {
  if (screenMode == INFO_MODE) {
    drawInfoScreen();
    return;
  }

  oled.clearBuffer();
  drawFace();
  oled.sendBuffer();
}

// =====================================
// TOUCH CONTROL
// =====================================
void handleTouch() {
  bool pressed = digitalRead(TOUCH_PIN) == HIGH;
  unsigned long now = millis();

  // Touch started
  if (pressed && !touchWasPressed) {
    bool wasSleeping = sleeping;

    touchStartTime = now;
    touchWasPressed = true;
    // The tap that wakes the display must not also switch screens
    // or trigger the long-press expression
    longPressHandled = wasSleeping;

    lastActivity = now;

    if (sleeping) {
      sleeping = false;
      oled.setPowerSave(0);
      Serial.println("Touched - woke from sleep");
    }
  }

  // Long press
  if (pressed && touchWasPressed && !longPressHandled) {
    if (now - touchStartTime >= LONG_PRESS_TIME) {
      longPressHandled = true;

      screenMode = EMOJI_MODE;

      face = CUTE;
      animationStep = 0;

      expressionUntil = now + 20000;

      lastActivity = now;

      Serial.println("Long press - cute expression loop");
    }
  }

  // Touch released
  if (!pressed && touchWasPressed) {
    unsigned long duration = now - touchStartTime;

    if (!longPressHandled && duration < LONG_PRESS_TIME) {
      // Short touch toggles modes
      if (screenMode == EMOJI_MODE) {
        screenMode = INFO_MODE;
        Serial.println("Short touch - info screen");
      } else {
        screenMode = EMOJI_MODE;
        face = SMILE;
        Serial.println("Short touch - emoji face");
      }

      lastActivity = now;
    }

    touchWasPressed = false;
  }
}

// =====================================
// WIFI MAINTENANCE
// =====================================
void maintainWiFi() {
  unsigned long now = millis();

  if (WiFi.status() == WL_CONNECTED) {
    if (!wifiWasConnected) {
      wifiWasConnected = true;

      Serial.printf("WiFi connected: IP=%s  RSSI=%d dBm\n",
                    WiFi.localIP().toString().c_str(), WiFi.RSSI());

      configTime(19800, 0, "pool.ntp.org", "time.google.com");

      updateWeather();
      lastWeatherUpdate = now;
    }
    return;
  }

  if (wifiWasConnected) {
    wifiWasConnected = false;
    Serial.println("WiFi connection lost");
  }

  // Retry periodically (e.g. hotspot was off at boot)
  if (now - lastWiFiAttempt >= WIFI_RETRY_INTERVAL) {
    lastWiFiAttempt = now;
    Serial.println("WiFi retry...");
    WiFi.disconnect();
    WiFi.begin(WIFI_SSID, WIFI_PASS);
  }
}

// =====================================
// SETUP
// =====================================
void setup() {
  Serial.begin(115200);
  delay(300);

  Serial.println();
  Serial.println("Pocket Sensei starting...");

  pinMode(TOUCH_PIN, INPUT_PULLDOWN);

  Wire.begin(OLED_SDA, OLED_SCL);
  Wire.setClock(100000);

  oled.begin();
  oled.setContrast(180);

  oled.clearBuffer();
  oled.setFont(u8g2_font_6x12_tf);
  oled.drawStr(14, 22, "POCKET SENSEI");
  oled.drawStr(20, 40, "Hello friend!");
  oled.sendBuffer();

  startWiFi();

  lastActivity = millis();
  lastFrame = millis();
  lastAnimation = millis();
  lastWiFiAttempt = millis();

  delay(900);
}

// =====================================
// MAIN LOOP
// =====================================
void loop() {
  unsigned long now = millis();

  handleTouch();
  maintainWiFi();

  // Emoji animation only in Emoji Mode
  if (screenMode == EMOJI_MODE) {
    updateAnimation();
  }

  // Weather refresh
  if (WiFi.status() == WL_CONNECTED &&
      now - lastWeatherUpdate >= WEATHER_INTERVAL) {

    updateWeather();
    lastWeatherUpdate = millis();
  }

  // Sleep after inactivity
  if (!sleeping &&
      now - lastActivity >= SLEEP_TIME) {

    sleeping = true;
    oled.setPowerSave(1);
    Serial.println("Inactivity - sleeping");
  }

  // OLED refresh
  if (!sleeping && now - lastFrame >= 100) {
    lastFrame = now;
    drawScreen();
  }

  delay(10);
}
