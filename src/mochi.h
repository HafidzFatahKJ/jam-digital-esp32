#pragma once
#include <Arduino.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

enum MochiType : uint8_t {
  MOCHI_CLASSIC = 0,  // Mochi Klasik (mata bulat, senyum)
  MOCHI_NEKO    = 1,  // Neko Mochi (Telinga kucing, kumis, ekspresi imut)
  MOCHI_COOL    = 2,  // Cool Mochi (Kacamata hitam shades JDM)
  MOCHI_SLEEPY  = 3,  // Sleepy Mochi (Mata tidur, partikel Zzz melayang)
  MOCHI_AUTO    = 4,  // Auto: pilih ekspresi berdasarkan jam
  MOCHI_COUNT   = 5
};

void      mochiInit();
void      mochiSetType(MochiType t);
MochiType mochiGetType();
void      mochiNextType();
const char* mochiGetTypeName(MochiType t);
void      mochiRender(Adafruit_SSD1306& display, uint32_t nowMs);
