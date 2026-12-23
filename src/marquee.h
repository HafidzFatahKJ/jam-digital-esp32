#pragma once
#include <Arduino.h>

void     marqueeInit();
void     marqueeSetText(const String& txt);   // set teks berjalan, maks 80 karakter
String   marqueeGetText();
void     marqueeSetSpeed(uint16_t speedMs);   // atur kecepatan dalam ms per pixel (10..200 ms)
uint16_t marqueeGetSpeed();
// render 1 baris marquee pada posisi y di seluruh lebar layar (0..127)
void     marqueeRenderLine(void* dp, uint8_t y);
// render 1 baris marquee pada area tertentu (xStart, lebar); untuk mode split
void     marqueeRenderLine(void* dp, uint8_t y, uint8_t xStart, uint8_t lebar);
bool     marqueeHasText();

