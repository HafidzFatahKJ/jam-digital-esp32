#pragma once
#include <Arduino.h>

struct Settings {
  bool    format24h;
  uint8_t zona;
  String  ntpServer;
  uint8_t kontras;
  bool    balik;
  bool    malamAktif;
  uint8_t malamMulai;
  uint8_t malamSelesai;
  uint8_t malamAksi;     // 0 = redup, 1 = mati
};

extern Settings settings;

void settingsLoad();
void settingsSave();
void settingsClear();
bool settingsNtpValid(const String& host);

