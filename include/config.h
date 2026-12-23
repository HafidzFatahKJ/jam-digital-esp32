#pragma once
#include <Arduino.h>
#include <time.h>

// Penanda perangkat (diatur dari platformio.ini)
#ifndef USE_OLED
#define USE_OLED 0
#endif
#ifndef USE_RTC
#define USE_RTC 0
#endif

// ===== Identitas =====
constexpr char     FW_VERSION[]  = "1.0.0";
constexpr char     DEVICE_NAME[] = "Jam Digital";
constexpr char     MDNS_NAME[]   = "jam";

// ===== Perangkat =====
constexpr uint8_t  PIN_SDA          = 21;
constexpr uint8_t  PIN_SCL          = 22;
constexpr uint8_t  PIN_RESET_BUTTON = 0;        // tombol BOOT
constexpr uint32_t SERIAL_BAUD      = 115200;
constexpr uint32_t RESET_HOLD_MS    = 10000;    // tahan 10 detik untuk reset password admin

// ===== OLED dan tampilan =====
constexpr uint8_t  OLED_WIDTH         = 128;
constexpr uint8_t  OLED_HEIGHT        = 64;
constexpr uint8_t  OLED_ADDR          = 0x3C;
constexpr int8_t   OLED_RESET         = -1;
constexpr uint32_t DISPLAY_REFRESH_MS = 33;
constexpr uint32_t SERIAL_PRINT_MS    = 1000;
constexpr uint8_t  CONTRAST_DEFAULT   = 207;
constexpr uint8_t  NIGHT_DIM_CONTRAST = 1;
constexpr uint8_t  NIGHT_START_DEFAULT = 22;
constexpr uint8_t  NIGHT_END_DEFAULT   = 5;

// ===== WiFi dan HTTP =====
constexpr char     AP_SSID[]          = "JOSJIS";
constexpr char     AP_PASS[]          = "ganti-password-ini";
constexpr char     AP_SSID_PREFIX[]   = "JOSJIS";
constexpr uint8_t  AP_PASS_LEN        = 10;
constexpr uint8_t  AP_CHANNEL         = 1;
constexpr bool     AP_HIDDEN          = false;
constexpr uint8_t  AP_MAX_CLIENTS     = 4;
constexpr uint32_t WIFI_TIMEOUT_MS    = 2500;
constexpr uint8_t  SCAN_MAX_RESULTS   = 15;
constexpr size_t   SSID_MAX_LEN       = 32;
constexpr size_t   WIFI_PASS_MIN_LEN  = 8;
constexpr size_t   WIFI_PASS_MAX_LEN  = 63;
constexpr uint16_t HTTP_PORT          = 80;
constexpr uint32_t RESTART_DELAY_MS   = 1500;

// ===== NTP =====
constexpr char     NTP_DEFAULT_SERVER[] = "pool.ntp.org";
constexpr char     NTP_SERVER_2[]       = "time.google.com";
constexpr size_t   NTP_HOST_MIN         = 3;
constexpr size_t   NTP_HOST_MAX         = 60;

// ===== Zona waktu =====
struct ZonaWaktu { const char* nama; const char* posix; };
constexpr ZonaWaktu ZONA[] = {
  {"WIB",  "WIB-7"},
  {"WITA", "WITA-8"},
  {"WIT",  "WIT-9"},
};
constexpr uint8_t  JUMLAH_ZONA     = 3;

// ===== Validasi waktu =====
constexpr int      TAHUN_MIN       = 2024;
constexpr int      TAHUN_MAX       = 2099;
constexpr time_t   EPOCH_VALID_MIN = 1704067200;   // 1 Jan 2024 00:00 UTC

// ===== Penyimpanan (Preferences) =====
constexpr char     CFG_NS[]        = "cfg";
constexpr char     AUTH_NS[]       = "auth";
constexpr char     WIFI_NS[]       = "wifi";
constexpr char     KEY_FORMAT24[]  = "fmt24";
constexpr char     KEY_ZONA[]      = "zona";
constexpr char     KEY_NTP[]       = "ntp";
constexpr char     KEY_KONTRAS[]   = "kontras";
constexpr char     KEY_BALIK[]     = "balik";
constexpr char     KEY_MALAM_ON[]  = "malamOn";
constexpr char     KEY_MALAM_DARI[] = "malamDari";
constexpr char     KEY_MALAM_KE[]  = "malamKe";
constexpr char     KEY_MALAM_AKSI[] = "malamAksi";
constexpr char     KEY_SALT[]      = "salt";
constexpr char     KEY_HASH[]      = "hash";
constexpr char     KEY_SSID[]      = "ssid";
constexpr char     KEY_PASS[]      = "pass";
constexpr char     KEY_APSSID[]    = "apssid";
constexpr char     KEY_APPASS[]    = "appass";

// ===== Keamanan =====
constexpr uint8_t  SALT_LEN            = 16;
constexpr uint8_t  HASH_LEN            = 32;
constexpr uint32_t PBKDF2_ITER         = 10000;
constexpr size_t   ADMIN_PASS_MIN      = 10;
constexpr size_t   ADMIN_PASS_MAX      = 64;
constexpr uint8_t  SETUP_CODE_LEN      = 6;
constexpr uint8_t  MAX_SESSIONS        = 3;
constexpr uint8_t  TOKEN_BYTES         = 16;
constexpr uint32_t SESSION_IDLE_MS     = 15UL * 60UL * 1000UL;
constexpr uint32_t SESSION_ABSOLUTE_MS = 8UL * 3600UL * 1000UL;
constexpr uint8_t  LOGIN_FAIL_LIMIT    = 5;
constexpr uint32_t LOCKOUT_BASE_MS     = 30000UL;
constexpr uint32_t LOCKOUT_MAX_MS      = 900000UL;
constexpr uint8_t  RATE_SLOTS          = 8;
constexpr uint32_t RATE_WINDOW_MS      = 1000;
constexpr uint16_t RATE_MAX_REQ        = 25;
constexpr uint32_t MIN_FREE_HEAP       = 25000;
constexpr char     CSP_POLICY[] =
    "default-src 'none'; script-src 'self'; style-src 'self'; "
    "connect-src 'self'; img-src 'self' data:; base-uri 'none'; "
    "form-action 'self'; frame-ancestors 'none'";

// ===== Log kejadian =====
constexpr uint8_t  LOG_CAPACITY    = 40;
constexpr uint8_t  LOG_MSG_LEN     = 80;

// ===== OTA =====
constexpr uint8_t  OTA_PASS_LEN    = 12;
constexpr uint32_t OTA_WINDOW_MS   = 10UL * 60UL * 1000UL;

