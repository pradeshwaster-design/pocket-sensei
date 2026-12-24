// =====================================================
// Pocket Sensei - background network worker
// =====================================================
#include "net_worker.h"

#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include <stdio.h>
#include <string.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <freertos/queue.h>

static QueueHandle_t s_reqQ = nullptr;
static QueueHandle_t s_resQ = nullptr;
static TaskHandle_t s_task = nullptr;

// HTTPS weather fetch (Open-Meteo current temperature + weather code).
// Everything here runs in the worker task; no app state is touched.
static void weatherFetch(const NetRequest& req, NetResult& res) {
  res.ok = 0;
  if (WiFi.status() != WL_CONNECTED) {
    snprintf(res.error, sizeof(res.error), "Weather: no WiFi connection");
    return;
  }

  WiFiClientSecure client;
  client.setInsecure();            // same trust model as the Phase 1 fetch
  client.setHandshakeTimeout(8);   // seconds; bound a stalled TLS handshake
  HTTPClient https;

  String url =
    "https://api.open-meteo.com/v1/forecast"
    "?latitude=" + String(req.lat, 4) +
    "&longitude=" + String(req.lon, 4) +
    "&current=temperature_2m,weather_code";

  if (!https.begin(client, url)) {
    snprintf(res.error, sizeof(res.error), "Weather request failed: begin");
    return;
  }
  https.setConnectTimeout(5000);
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
      res.temp = doc["current"]["temperature_2m"].as<float>();
      res.code = (int16_t)doc["current"]["weather_code"].as<int>();
      res.ok = 1;
    } else {
      snprintf(res.error, sizeof(res.error), "Weather parse error: %s",
               error ? error.c_str() : "missing fields");
    }
  } else {
    snprintf(res.error, sizeof(res.error), "Weather request failed: HTTP %d", code);
  }
  https.end();
}

// Background worker: handles one network request at a time.
static void netTask(void*) {
  NetRequest req;
  for (;;) {
    if (xQueueReceive(s_reqQ, &req, portMAX_DELAY) != pdTRUE) continue;

    NetResult res;
    memset(&res, 0, sizeof(res));
    res.type = req.type;
    res.triggerReaction = req.triggerReaction;
    res.manual = req.manual;

    if (req.type == NET_TASK_WEATHER) {
      weatherFetch(req, res);
    } else if (req.type == NET_TASK_SCAN) {
      // Results stay in the WiFi driver until the loop copies them and calls
      // WiFi.scanDelete(); the queue only carries the count.
      int n = WiFi.scanNetworks(false, false, false, 120);
      if (n >= 0) {
        res.ok = 1;
        res.scanCount = (uint8_t)(n > NET_SCAN_READ_MAX ? NET_SCAN_READ_MAX : n);
      } else {
        snprintf(res.error, sizeof(res.error), "WiFi scan failed (%d)", n);
      }
    }

    // The result queue is drained every loop; block if the loop is behind.
    xQueueSend(s_resQ, &res, portMAX_DELAY);
  }
}

bool netWorkerBegin() {
  if (s_task) return true;
  s_reqQ = xQueueCreate(1, sizeof(NetRequest));
  s_resQ = xQueueCreate(1, sizeof(NetResult));
  if (!s_reqQ || !s_resQ) return false;
  // Same priority as the Arduino loop task: round-robin, and blocking socket
  // reads yield so the loop keeps running at full frame rate.
  if (xTaskCreate(netTask, "netTask", 10240, nullptr, 1, &s_task) != pdPASS) {
    s_task = nullptr;
    return false;
  }
  return true;
}

bool netWorkerSend(const NetRequest& req) {
  if (!s_reqQ) return false;
  return xQueueSend(s_reqQ, &req, 0) == pdTRUE;
}

bool netWorkerPoll(NetResult& out) {
  if (!s_resQ) return false;
  return xQueueReceive(s_resQ, &out, 0) == pdTRUE;
}

uint32_t netWorkerStackFree() {
  if (!s_task) return 0;
  return (uint32_t)uxTaskGetStackHighWaterMark(s_task);
}
