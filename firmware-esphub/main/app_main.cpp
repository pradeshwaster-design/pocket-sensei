// =====================================================
// Pocket Sensei - EspHub app entry point
//
// ESP-IDF owns app_main(); the Pocket Sensei sources in ../firmware/src are
// compiled in place with ESPHUB_APP=1. Boot order:
//   1. eh_agent_start()  EspHub agent: NVS, netif, default event loop, Hub link
//   2. initArduino()     Arduino core runtime (NVS already initialised, so its
//                        erase-on-error path never runs)
//   3. pocketSenseiTask  the original setup() + loop() from firmware/src/main.cpp
//
// Wi-Fi stays app-managed (no eh_manage_wifi()): Pocket Sensei's own station,
// setup portal and web server drive WiFi; the agent shares credentials via
// eh_wifi_list() and learns the joined network for the Bootloader.
// =====================================================
#include <Arduino.h>
#include <string.h>

#include "esp_err.h"
#include "esp_log.h"
#include "esp_system.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "eh_agent.h"

// Pocket Sensei's Arduino entry points (firmware/src/main.cpp).
extern void setup();
extern void loop();

static const char* TAG = "pocket-sensei";
// 8 KB in the Arduino/PlatformIO build; 12 KB leaves headroom for the web
// server, JSON documents and DNS portal on the loop task.
static const uint32_t kLoopStackBytes = 12288;

static void pocketSenseiTask(void*) {
  setup();
  for (;;) {
    loop();
  }
}

extern "C" void app_main(void) {
  // EspHub agent first: it must return ESP_OK before the Arduino runtime runs.
  esp_err_t err = eh_agent_start();
  if (err != ESP_OK) {
    ESP_LOGE(TAG, "eh_agent_start failed: %s; Pocket Sensei not started", esp_err_to_name(err));
    return;
  }

  // Arduino core runtime. CONFIG_AUTOSTART_ARDUINO is off, so the core does
  // not provide app_main() or its own loop task.
  initArduino();

  BaseType_t ok = xTaskCreate(pocketSenseiTask, "pocket_sensei", kLoopStackBytes, NULL, 1, NULL);
  if (ok != pdPASS) {
    ESP_LOGE(TAG, "failed to create Pocket Sensei task (free heap %lu)", (unsigned long)esp_get_free_heap_size());
    esp_restart();
  }
}
