// =====================================================
// Pocket Sensei - non-blocking serial output
// =====================================================
#include "serial_out.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

#ifdef ESPHUB_APP
// EspHub build: log lines go through ESP_LOGI("pocket-sensei", ...) instead of
// the USB CDC port, so EspHub's logs_read captures them (the SDK hooks vprintf
// while a logs_read is running). Complete lines are emitted as soon as the
// newline arrives; a trailing partial line is flushed by flush().
#include <esp_log.h>

static const char* const kLogTag = "pocket-sensei";
static char logLine[384];
static size_t logLineLen = 0;
static portMUX_TYPE logMux = portMUX_INITIALIZER_UNLOCKED;

SerialOut Log;

static void logPush(const char* data, size_t len) {
  if (!data || len == 0) return;
  for (size_t i = 0; i < len; i++) {
    char c = data[i];
    if (c == '\r') continue;
    if (c == '\n') {
      char line[sizeof(logLine)];
      taskENTER_CRITICAL(&logMux);
      logLine[logLineLen] = 0;
      memcpy(line, logLine, logLineLen + 1);
      logLineLen = 0;
      taskEXIT_CRITICAL(&logMux);
      ESP_LOGI(kLogTag, "%s", line);
      continue;
    }
    taskENTER_CRITICAL(&logMux);
    if (logLineLen < sizeof(logLine) - 1) logLine[logLineLen++] = c;
    taskEXIT_CRITICAL(&logMux);
  }
}

void serialOutBegin() {
  logLineLen = 0;
}

void SerialOut::print(const char* s) {
  if (s) logPush(s, strlen(s));
}

void SerialOut::println(const char* s) {
  print(s);
  logPush("\n", 1);
}

void SerialOut::println(const String& s) {
  println(s.c_str());
}

void SerialOut::printf(const char* fmt, ...) {
  char buf[384];
  va_list ap;
  va_start(ap, fmt);
  int n = vsnprintf(buf, sizeof(buf), fmt, ap);
  va_end(ap);
  if (n <= 0) return;
  size_t len = (size_t)n < sizeof(buf) ? (size_t)n : sizeof(buf) - 1;
  logPush(buf, len);
}

void SerialOut::flush() {
  // Emit a trailing partial line so pre-reboot messages are never lost.
  bool pending = false;
  taskENTER_CRITICAL(&logMux);
  pending = logLineLen > 0;
  taskEXIT_CRITICAL(&logMux);
  if (pending) logPush("\n", 1);
}

#else  // !ESPHUB_APP: original Arduino / PlatformIO USB CDC path

static const size_t kTxBufSize = 4096;
static uint8_t txBuf[kTxBufSize];
static size_t txHead = 0, txTail = 0, txCount = 0;
static portMUX_TYPE txMux = portMUX_INITIALIZER_UNLOCKED;
static TaskHandle_t txTask = NULL;
static volatile uint32_t txDropped = 0;

SerialOut Log;

// Writer task: the only place that talks to the USB CDC port. A blocked
// write (host not reading) only parks this task, never the main loop.
static void serialTxTask(void*) {
  uint8_t chunk[128];
  for (;;) {
    ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(100));
    for (;;) {
      size_t n = 0;
      portENTER_CRITICAL(&txMux);
      while (n < sizeof(chunk) && txCount > 0) {
        chunk[n++] = txBuf[txTail];
        txTail = (txTail + 1) % kTxBufSize;
        txCount--;
      }
      portEXIT_CRITICAL(&txMux);
      if (n == 0) break;
      Serial.write(chunk, n);
    }
  }
}

void serialOutBegin() {
  if (txTask) return;
  txHead = txTail = txCount = 0;
  txDropped = 0;
  // Priority 2 (above loopTask): replies are drained promptly when a host is
  // reading; when the host is gone the task just sleeps in the USB driver.
  xTaskCreate(serialTxTask, "serial_tx", 3072, NULL, 2, &txTask);
}

static void txPush(const uint8_t* data, size_t len) {
  if (!txTask || !data || len == 0) return;
  portENTER_CRITICAL(&txMux);
  for (size_t i = 0; i < len; i++) {
    if (txCount >= kTxBufSize) {
      txDropped += (uint32_t)(len - i);
      break;
    }
    txBuf[txHead] = data[i];
    txHead = (txHead + 1) % kTxBufSize;
    txCount++;
  }
  portEXIT_CRITICAL(&txMux);
  xTaskNotifyGive(txTask);
}

void SerialOut::print(const char* s) {
  if (s) txPush((const uint8_t*)s, strlen(s));
}

void SerialOut::println(const char* s) {
  print(s);
  txPush((const uint8_t*)"\n", 1);
}

void SerialOut::println(const String& s) {
  println(s.c_str());
}

void SerialOut::printf(const char* fmt, ...) {
  char buf[384];
  va_list ap;
  va_start(ap, fmt);
  int n = vsnprintf(buf, sizeof(buf), fmt, ap);
  va_end(ap);
  if (n <= 0) return;
  size_t len = (size_t)n < sizeof(buf) ? (size_t)n : sizeof(buf) - 1;
  txPush((const uint8_t*)buf, len);
}

void SerialOut::flush() {
  unsigned long start = millis();
  while (millis() - start < 300) {
    portENTER_CRITICAL(&txMux);
    size_t pending = txCount;
    portEXIT_CRITICAL(&txMux);
    if (pending == 0) break;
    delay(5);
  }
  delay(50);   // let the writer task hand its last chunk to the USB FIFO
}

#endif  // ESPHUB_APP
