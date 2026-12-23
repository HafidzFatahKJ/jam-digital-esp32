#include "eventlog.h"
#include "config.h"
#include <stdarg.h>

struct Entri {
  uint32_t uptimeDetik;
  time_t   epoch;
  char     pesan[LOG_MSG_LEN];
};

static Entri             buffer[LOG_CAPACITY];
static uint8_t           kepala  = 0;
static uint8_t           jumlah  = 0;
static SemaphoreHandle_t kunci   = nullptr;

void logBegin() {
  kunci = xSemaphoreCreateMutex();
}

void logEvent(const char* format, ...) {
  char sementara[LOG_MSG_LEN];
  va_list args;
  va_start(args, format);
  vsnprintf(sementara, sizeof(sementara), format, args);
  va_end(args);

  Serial.printf("[LOG] %s\n", sementara);
  if (!kunci) return;

  xSemaphoreTake(kunci, portMAX_DELAY);
  Entri& e = buffer[kepala];
  e.uptimeDetik = millis() / 1000;
  e.epoch       = time(nullptr);
  strlcpy(e.pesan, sementara, sizeof(e.pesan));
  kepala = (kepala + 1) % LOG_CAPACITY;
  if (jumlah < LOG_CAPACITY) jumlah++;
  xSemaphoreGive(kunci);
}

void logToJson(JsonArray arr) {
  if (!kunci) return;
  xSemaphoreTake(kunci, portMAX_DELAY);
  for (uint8_t i = 0; i < jumlah; i++) {
    uint8_t idx = (kepala + LOG_CAPACITY - 1 - i) % LOG_CAPACITY;
    JsonObject o = arr.add<JsonObject>();
    o["up"]  = buffer[idx].uptimeDetik;
    o["t"]   = (buffer[idx].epoch >= EPOCH_VALID_MIN) ? (uint32_t)buffer[idx].epoch : 0;
    o["msg"] = buffer[idx].pesan;
  }
  xSemaphoreGive(kunci);
}

