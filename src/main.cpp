#include <Arduino.h>
#include <Wire.h>
#include "config.h"
#include "eventlog.h"
#include "settings.h"
#include "timekeeper.h"
#include "wifi_manager.h"
#include "security.h"
#include "web_server.h"
#include "ota.h"
#include "display.h"
#include "mochi.h"
#include "marquee.h"

static uint32_t tekanMulai = 0;
static bool     sudahReset = false;

// Klik singkat tombol BOOT: beralih varian Dasai Mochi (atau beralih mode jika di clock)
// Tahan tombol BOOT selama 10 detik: reset password admin
static void tombolResetLoop() {
  const bool ditekan = (digitalRead(PIN_RESET_BUTTON) == LOW);
  if (!ditekan) {
    if (tekanMulai > 0 && !sudahReset) {
      uint32_t durasi = millis() - tekanMulai;
      if (durasi >= 50 && durasi < 1500) {
        if (displayGetMode() == DISP_MOCHI) {
          mochiNextType();
        } else {
          displayNextMode();
        }
      }
    }
    tekanMulai = 0;
    sudahReset = false;
    return;
  }

  if (tekanMulai == 0) tekanMulai = millis();
  if (!sudahReset && millis() - tekanMulai >= RESET_HOLD_MS) {
    sudahReset = true;
    logEvent("Password admin direset lewat tombol BOOT");
    authReset();
    delay(300);
    ESP.restart();
  }
}

void setup() {
  Serial.begin(SERIAL_BAUD);
  delay(50);
  logBegin();
  logEvent("%s v%s mulai", DEVICE_NAME, FW_VERSION);

  pinMode(PIN_RESET_BUTTON, INPUT_PULLUP);
  settingsLoad();
  authBegin();
  mochiInit();
  marqueeInit();

#if USE_OLED || USE_RTC
  Wire.begin(PIN_SDA, PIN_SCL);
  Wire.setClock(400000);
  delay(50);
#endif

  displayBegin();
  timeBegin();
  if (wifiBegin()) timeRequestNtp();
  webBegin();
}

void loop() {
  wifiLoop();
  timeLoop();
  displayLoop();
  webLoop();
  otaLoop();
  tombolResetLoop();
}
