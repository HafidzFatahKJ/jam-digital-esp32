#pragma once
#include <Arduino.h>
#include <ArduinoJson.h>

void logBegin();
void logEvent(const char* format, ...);       // printf-style, aman dipanggil dari task mana pun
void logToJson(JsonArray arr);                 // terbaru lebih dulu

