#include "ota.h"
#include "config.h"
#include "eventlog.h"
#include "util.h"
#include <ArduinoOTA.h>

static bool     aktif = false;
static uint32_t habisPada = 0;

String otaEnable() {
  if (aktif) ArduinoOTA.end();

  String sandi = randomPassword(OTA_PASS_LEN);        // hanya ada di RAM, tidak pernah disimpan
  ArduinoOTA.setHostname(MDNS_NAME);
  ArduinoOTA.setMdnsEnabled(false);                   // mDNS sudah dikelola wifi_manager
  ArduinoOTA.setPassword(sandi.c_str());
  ArduinoOTA.onStart([]()  { logEvent("OTA dimulai"); });
  ArduinoOTA.onEnd([]()    { logEvent("OTA selesai"); });
  ArduinoOTA.onError([](ota_error_t e) { logEvent("OTA error %u", (unsigned)e); });
  ArduinoOTA.begin();

  aktif = true;
  habisPada = millis() + OTA_WINDOW_MS;
  logEvent("Jendela OTA dibuka %lu menit", (unsigned long)(OTA_WINDOW_MS / 60000UL));
  return sandi;
}

void otaDisable() {
  if (!aktif) return;
  ArduinoOTA.end();
  aktif = false;
  logEvent("Jendela OTA ditutup");
}

void otaLoop() {
  if (!aktif) return;
  ArduinoOTA.handle();
  if ((int32_t)(millis() - habisPada) >= 0) otaDisable();
}

bool otaActive() { return aktif; }

uint32_t otaRemainingSec() {
  if (!aktif) return 0;
  int32_t sisa = (int32_t)(habisPada - millis());
  return sisa > 0 ? (uint32_t)sisa / 1000 : 0;
}

