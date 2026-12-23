#include "timekeeper.h"
#include "config.h"
#include "settings.h"
#include "eventlog.h"
#include <WiFi.h>
#include <sys/time.h>
#include "esp_sntp.h"

#if USE_RTC
#include <RTClib.h>
static RTC_DS3231 rtc;
static bool rtcOk = false;
#endif

static SumberWaktu   sumber        = SUMBER_NONE;
static volatile bool ntpSelesai    = false;
static time_t        sinkronTerakhir = 0;
static char          ntpHost[NTP_HOST_MAX + 1];   // harus permanen: library SNTP menyimpan pointer-nya

static void onNtpSync(struct timeval* tv) {
  ntpSelesai = true;     // hanya set penanda; diproses di timeLoop()
}

static void setSistem(time_t epoch) {
  struct timeval tv = { epoch, 0 };
  settimeofday(&tv, nullptr);
}

static void simpanKeRtc(time_t epoch) {
#if USE_RTC
  if (rtcOk) rtc.adjust(DateTime((uint32_t)epoch));
#endif
}

void timeApplyZone() {
  setenv("TZ", ZONA[settings.zona].posix, 1);
  tzset();
}

void timeBegin() {
  timeApplyZone();
  sntp_set_time_sync_notification_cb(onNtpSync);

#if USE_RTC
  rtcOk = rtc.begin();
  if (!rtcOk) {
    logEvent("RTC tidak terdeteksi");
  } else if (rtc.lostPower()) {
    logEvent("RTC kehilangan daya, waktu belum valid");
  } else {
    time_t e = (time_t)rtc.now().unixtime();
    if (e >= EPOCH_VALID_MIN) {
      setSistem(e);
      sumber = SUMBER_RTC;
      logEvent("Waktu diambil dari RTC");
    }
  }
#endif
}

// Sinkronisasi otomatis berkala setiap 1 jam jika terhubung ke internet
constexpr uint32_t NTP_AUTO_RESYNC_INTERVAL_MS = 3600UL * 1000UL;
static uint32_t lastPeriodicSync = 0;

void timeLoop() {
  if (ntpSelesai) {
    ntpSelesai = false;
    time_t now = time(nullptr);
    if (now >= EPOCH_VALID_MIN) {
      sumber = SUMBER_NTP;
      sinkronTerakhir = now;
      simpanKeRtc(now);  // Selalu kalibrasi ke RTC DS3231 agar offline selalu presisi
      logEvent("Waktu disinkronkan dari NTP & disimpan ke RTC");
    }
  }

  // Sinkronisasi berkala di latar belakang saat online (jika tidak dalam mode jam manual)
  if (WiFi.status() == WL_CONNECTED && sumber != SUMBER_MANUAL) {
    if (lastPeriodicSync == 0) lastPeriodicSync = millis();
    if (millis() - lastPeriodicSync >= NTP_AUTO_RESYNC_INTERVAL_MS) {
      lastPeriodicSync = millis();
      timeRequestNtp();
    }
  }

  // Ketika offline dan jam bersumber dari RTC, sinkronkan ulang jam internal ESP32 dari DS3231
  // setiap 10 menit agar presisi tinggi kristal TCXO DS3231 terjaga (mencegah drift ESP32)
  if (WiFi.status() != WL_CONNECTED && rtcOk && sumber == SUMBER_RTC) {
    static uint32_t lastRtcSync = 0;
    if (millis() - lastRtcSync >= 600000UL) {
      lastRtcSync = millis();
      time_t e = (time_t)rtc.now().unixtime();
      if (e >= EPOCH_VALID_MIN) {
        setSistem(e);
      }
    }
  }
}

bool timeSetEpoch(time_t epoch, SumberWaktu sumberBaru) {
  if (epoch < EPOCH_VALID_MIN) return false;
  setSistem(epoch);
  sumber = sumberBaru;
  simpanKeRtc(epoch);
  if (sumberBaru == SUMBER_MANUAL) esp_sntp_stop();    // jaga waktu manual agar tidak ditimpa NTP
  return true;
}

bool timeSetLocal(int y, int m, int d, int h, int i, int s) {
  if (y < TAHUN_MIN || y > TAHUN_MAX) return false;
  if (m < 1 || m > 12 || d < 1 || d > 31) return false;
  if (h < 0 || h > 23 || i < 0 || i > 59 || s < 0 || s > 59) return false;

  struct tm tm = {};
  tm.tm_year  = y - 1900;
  tm.tm_mon   = m - 1;
  tm.tm_mday  = d;
  tm.tm_hour  = h;
  tm.tm_min   = i;
  tm.tm_sec   = s;
  tm.tm_isdst = 0;

  time_t epoch = mktime(&tm);
  if (epoch == (time_t)-1) return false;

  struct tm cek;
  localtime_r(&epoch, &cek);
  if (cek.tm_mday != d || cek.tm_mon != m - 1) return false;   // tanggal tidak ada, mis. 31 Februari

  return timeSetEpoch(epoch, SUMBER_MANUAL);
}

bool timeRequestNtp() {
  if (WiFi.status() != WL_CONNECTED) return false;
  strlcpy(ntpHost, settings.ntpServer.c_str(), sizeof(ntpHost));
  ntpSelesai = false;
  configTzTime(ZONA[settings.zona].posix, ntpHost, NTP_SERVER_2);
  return true;
}

bool timeLocal(struct tm* out) {
  time_t now = time(nullptr);
  if (now < EPOCH_VALID_MIN) return false;
  localtime_r(&now, out);
  return true;
}

const char* timeSource() {
  switch (sumber) {
    case SUMBER_RTC:    return "RTC";
    case SUMBER_NTP:    return "NTP";
    case SUMBER_MANUAL: return "MANUAL";
    default:            return "--";
  }
}

bool timeHasRtc() {
#if USE_RTC
  return rtcOk;
#else
  return false;
#endif
}

time_t timeLastSync() {
  return sinkronTerakhir;
}

static float    s_cachedTemp   = -99.0f;
static uint32_t s_lastTempRead = 0;

float timeGetTempC() {
#if USE_RTC
  if (!rtcOk) return -99.0f;
  uint32_t now = millis();
  // DS3231 internal sensor updates every 64s; baca tiap 15 detik sangat hemat I2C bus & cegah lag OLED
  if (s_lastTempRead == 0 || (now - s_lastTempRead) >= 15000) {
    s_lastTempRead = now;
    s_cachedTemp   = rtc.getTemperature();
  }
  return s_cachedTemp;
#else
  return -99.0f;
#endif
}
