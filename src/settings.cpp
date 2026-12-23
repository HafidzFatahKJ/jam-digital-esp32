#include "settings.h"
#include "config.h"
#include <Preferences.h>

Settings settings = {
  true, 0, NTP_DEFAULT_SERVER, CONTRAST_DEFAULT, false,
  false, NIGHT_START_DEFAULT, NIGHT_END_DEFAULT, 0
};

static Preferences prefs;

void settingsLoad() {
  prefs.begin(CFG_NS, false);
  settings.format24h    = prefs.getBool(KEY_FORMAT24, true);
  settings.zona         = prefs.getUChar(KEY_ZONA, 0);
  settings.ntpServer    = prefs.getString(KEY_NTP, NTP_DEFAULT_SERVER);
  settings.kontras      = prefs.getUChar(KEY_KONTRAS, CONTRAST_DEFAULT);
  settings.balik        = prefs.getBool(KEY_BALIK, false);
  settings.malamAktif   = prefs.getBool(KEY_MALAM_ON, false);
  settings.malamMulai   = prefs.getUChar(KEY_MALAM_DARI, NIGHT_START_DEFAULT);
  settings.malamSelesai = prefs.getUChar(KEY_MALAM_KE, NIGHT_END_DEFAULT);
  settings.malamAksi    = prefs.getUChar(KEY_MALAM_AKSI, 0);
  prefs.end();

  // Pulihkan nilai yang rusak atau di luar batas ke nilai aman
  if (settings.zona >= JUMLAH_ZONA)       settings.zona = 0;
  if (!settingsNtpValid(settings.ntpServer)) settings.ntpServer = NTP_DEFAULT_SERVER;
  if (settings.malamMulai > 23)           settings.malamMulai = NIGHT_START_DEFAULT;
  if (settings.malamSelesai > 23)         settings.malamSelesai = NIGHT_END_DEFAULT;
  if (settings.malamAksi > 1)             settings.malamAksi = 0;
}

void settingsSave() {
  prefs.begin(CFG_NS, false);
  prefs.putBool(KEY_FORMAT24, settings.format24h);
  prefs.putUChar(KEY_ZONA, settings.zona);
  prefs.putString(KEY_NTP, settings.ntpServer);
  prefs.putUChar(KEY_KONTRAS, settings.kontras);
  prefs.putBool(KEY_BALIK, settings.balik);
  prefs.putBool(KEY_MALAM_ON, settings.malamAktif);
  prefs.putUChar(KEY_MALAM_DARI, settings.malamMulai);
  prefs.putUChar(KEY_MALAM_KE, settings.malamSelesai);
  prefs.putUChar(KEY_MALAM_AKSI, settings.malamAksi);
  prefs.end();
}

void settingsClear() {
  prefs.begin(CFG_NS, false);
  prefs.clear();
  prefs.end();
}

bool settingsNtpValid(const String& host) {
  if (host.length() < NTP_HOST_MIN || host.length() > NTP_HOST_MAX) return false;
  for (size_t i = 0; i < host.length(); i++) {
    char c = host[i];
    bool ok = isAlphaNumeric(c) || c == '.' || c == '-';
    if (!ok) return false;
  }
  return true;
}

