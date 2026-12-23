#pragma once
#include <Arduino.h>

String   otaEnable();            // buka jendela OTA, mengembalikan password sekali pakai
void     otaDisable();
void     otaLoop();
bool     otaActive();
uint32_t otaRemainingSec();

