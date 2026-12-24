// =====================================================
// Pocket Sensei - background network worker
// =====================================================
// Runs blocking network work (HTTPS weather fetch, WiFi scan) in its own
// FreeRTOS task and hands results back to the main loop through a queue. The
// face animation, touch handling and web server never stall on TLS or scans.
#pragma once

#include <Arduino.h>

enum NetTaskType : uint8_t {
  NET_TASK_NONE = 0,
  NET_TASK_WEATHER = 1,
  NET_TASK_SCAN = 2
};

// Maximum number of scan entries the loop will read back from the WiFi driver.
const uint8_t NET_SCAN_READ_MAX = 32;

struct NetRequest {
  uint8_t type;
  uint8_t triggerReaction;
  uint8_t manual;
  float lat;
  float lon;
};

struct NetResult {
  uint8_t type;
  uint8_t ok;
  uint8_t triggerReaction;
  uint8_t manual;
  float temp;
  int16_t code;
  uint8_t scanCount;
  char error[72];
};

// Creates the worker task and queues. Returns false if creation failed.
bool netWorkerBegin();

// Queues a request without blocking. Returns false when the worker is not
// ready or the single-slot request queue is full.
bool netWorkerSend(const NetRequest& req);

// Non-blocking poll for a completed request. Returns true when a result was read.
bool netWorkerPoll(NetResult& out);

// Remaining stack of the worker task in bytes (0 when the task is not running).
uint32_t netWorkerStackFree();
