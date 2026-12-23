#pragma once
#include <Arduino.h>

// ===== Mode tampilan OLED =====
enum DisplayMode : uint8_t {
  DISP_MOCHI = 0,   // Dasai Mochi + jam kecil (default)
  DISP_CLOCK = 1,   // Jam digital penuh
  DISP_SPLIT = 2,   // Split: Mochi kiri + Jam kanan
  DISP_COUNT = 3,
};

void displayBegin();
void displayLoop();
void displayNextMode();
DisplayMode displayGetMode();
void displaySetMode(DisplayMode m);
