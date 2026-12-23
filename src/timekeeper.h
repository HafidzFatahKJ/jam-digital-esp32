#pragma once
#include <Arduino.h>
#include <time.h>

enum SumberWaktu : uint8_t { SUMBER_NONE, SUMBER_RTC, SUMBER_NTP, SUMBER_MANUAL };

void        timeBegin();
void        timeLoop();
bool        timeSetEpoch(time_t epoch, SumberWaktu sumber);
bool        timeSetLocal(int y, int m, int d, int h, int i, int s);
bool        timeRequestNtp();
void        timeApplyZone();
bool        timeLocal(struct tm* out);
const char* timeSource();
bool        timeHasRtc();
float       timeGetTempC();          // suhu dari sensor internal DS3231, -99.0f jika tak ada RTC
time_t      timeLastSync();          // epoch sinkron NTP terakhir, 0 jika belum pernah

