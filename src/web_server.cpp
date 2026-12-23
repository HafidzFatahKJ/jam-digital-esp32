#include "web_server.h"
#include "config.h"
#include "settings.h"
#include "timekeeper.h"
#include "wifi_manager.h"
#include "security.h"
#include "eventlog.h"
#include "ota.h"
#include "marquee.h"
#include <ESPAsyncWebServer.h>
#include <LittleFS.h>
#include <ArduinoJson.h>
#include <WiFi.h>
#include <esp_system.h>
#include <functional>

enum Akses : uint8_t { AKSES_PUBLIK, AKSES_ADMIN };
using Penangan = std::function<void(AsyncWebServerRequest*)>;

static AsyncWebServer server(HTTP_PORT);
static bool     restartTertunda = false;
static uint32_t restartPada     = 0;

// ============================ Utilitas ============================
static String ipKlien(AsyncWebServerRequest* r) {
  return r->client()->remoteIP().toString();
}

static void kirimJson(AsyncWebServerRequest* r, int kode, const JsonDocument& doc,
                      const String& cookie = "", uint32_t retryDetik = 0) {
  String isi;
  serializeJson(doc, isi);
  AsyncWebServerResponse* resp = r->beginResponse(kode, "application/json", isi);
  resp->addHeader("Cache-Control", "no-store");
  if (cookie.length()) resp->addHeader("Set-Cookie", cookie);
  if (retryDetik)      resp->addHeader("Retry-After", String(retryDetik));
  r->send(resp);
}

static void kirimPesan(AsyncWebServerRequest* r, int kode, const char* pesan,
                       const String& cookie = "") {
  JsonDocument doc;
  doc["pesan"] = pesan;
  kirimJson(r, kode, doc, cookie);
}

static void kirimTerkunci(AsyncWebServerRequest* r, uint32_t tungguMs) {
  JsonDocument doc;
  uint32_t detik = tungguMs / 1000 + 1;
  doc["pesan"] = "Terlalu banyak percobaan. Coba lagi nanti";
  doc["tungguDetik"] = detik;
  kirimJson(r, 429, doc, "", detik);
}

static bool adaParam(AsyncWebServerRequest* r, const char* kunci) {
  return r->hasParam(kunci, true);
}

static String param(AsyncWebServerRequest* r, const char* kunci) {
  return adaParam(r, kunci) ? r->getParam(kunci, true)->value() : String();
}

static bool parseLong(const String& s, long& hasil) {
  if (s.length() == 0 || s.length() > 11) return false;
  size_t i = (s[0] == '-') ? 1 : 0;
  if (i >= s.length()) return false;
  for (; i < s.length(); i++) if (!isDigit(s[i])) return false;
  hasil = s.toInt();
  return true;
}

// Mengembalikan true jika parameter ada dan valid. Menandai `salah` jika ada tapi tidak valid.
static bool bacaRentang(AsyncWebServerRequest* r, const char* kunci, long mn, long mx,
                        long& hasil, bool& salah) {
  if (!adaParam(r, kunci)) return false;
  long v;
  if (!parseLong(param(r, kunci), v) || v < mn || v > mx) { salah = true; return false; }
  hasil = v;
  return true;
}

static bool bacaBool(AsyncWebServerRequest* r, const char* kunci, bool& hasil, bool& salah) {
  if (!adaParam(r, kunci)) return false;
  String v = param(r, kunci);
  if (v == "1" || v == "true")  { hasil = true;  return true; }
  if (v == "0" || v == "false") { hasil = false; return true; }
  salah = true;
  return false;
}

static void jadwalkanRestart() {
  restartTertunda = true;
  restartPada = millis() + RESTART_DELAY_MS;
}

// Gerbang keamanan: dilewati SEMUA permintaan API sebelum penangan dijalankan.
static bool gerbang(AsyncWebServerRequest* r, Akses akses, bool ubahData) {
  if (!rateAllow(r->client()->remoteIP())) {
    JsonDocument doc;
    doc["pesan"] = "Terlalu banyak permintaan";
    kirimJson(r, 429, doc, "", 1);
    return false;
  }
  if (ESP.getFreeHeap() < MIN_FREE_HEAP) {
    kirimPesan(r, 503, "Perangkat sedang sibuk");
    return false;
  }
  if (akses == AKSES_ADMIN) {
    AuthHasil h = sessionCheck(r, ubahData);
    if (h == AUTH_BELUM_LOGIN) { kirimPesan(r, 401, "Perlu login"); return false; }
    if (h == AUTH_CSRF_SALAH) {
      logEvent("Token CSRF ditolak dari %s", ipKlien(r).c_str());
      kirimPesan(r, 403, "Token keamanan tidak valid");
      return false;
    }
  }
  return true;
}

static void rute(const char* path, WebRequestMethodComposite metode, Akses akses, Penangan fn) {
  const bool ubahData = (metode != HTTP_GET);
  server.on(path, metode, [akses, ubahData, fn](AsyncWebServerRequest* r) {
    if (!gerbang(r, akses, ubahData)) return;
    fn(r);
  });
}

// Verifikasi ulang password untuk tindakan sensitif, dengan pembatasan percobaan yang sama dengan login
static bool verifikasiPassword(AsyncWebServerRequest* r, const char* kunci) {
  uint32_t tunggu;
  if (!loginBoleh(&tunggu)) { kirimTerkunci(r, tunggu); return false; }
  if (!authVerify(param(r, kunci))) {
    loginGagal();
    logEvent("Verifikasi password gagal dari %s", ipKlien(r).c_str());
    kirimPesan(r, 401, "Password salah");
    return false;
  }
  loginBerhasil();
  return true;
}

static void mulaiSesi(AsyncWebServerRequest* r, const char* pesan) {
  String sid, csrf;
  if (!sessionCreate(r->client()->remoteIP(), sid, csrf)) {
    kirimPesan(r, 500, "Gagal membuat sesi");
    return;
  }
  JsonDocument doc;
  doc["pesan"] = pesan;
  doc["csrf"]  = csrf;
  kirimJson(r, 200, doc, sessionCookie(sid));
}

static void isiWaktu(JsonDocument& doc) {
  struct tm t;
  bool valid = timeLocal(&t);
  doc["valid"] = valid;
  if (valid) {
    doc["tahun"]   = t.tm_year + 1900;
    doc["bulan"]   = t.tm_mon + 1;
    doc["tanggal"] = t.tm_mday;
    doc["jam"]     = t.tm_hour;
    doc["menit"]   = t.tm_min;
    doc["detik"]   = t.tm_sec;
    doc["hari"]    = t.tm_wday;
  }
  doc["format24h"] = settings.format24h;
  doc["zonaNama"]  = ZONA[settings.zona].nama;
  doc["sumber"]    = timeSource();
}

static const char* namaAlasanReset() {
  switch (esp_reset_reason()) {
    case ESP_RST_POWERON:   return "Dinyalakan";
    case ESP_RST_SW:        return "Restart perangkat lunak";
    case ESP_RST_PANIC:     return "Crash (panic)";
    case ESP_RST_INT_WDT:
    case ESP_RST_TASK_WDT:
    case ESP_RST_WDT:       return "Watchdog";
    case ESP_RST_BROWNOUT:  return "Tegangan rendah";
    default:                return "Lainnya";
  }
}

// ========================== Autentikasi ===========================
static void handleClockPublik(AsyncWebServerRequest* r) {
  JsonDocument doc;
  isiWaktu(doc);
  kirimJson(r, 200, doc);
}

static void handleAuthState(AsyncWebServerRequest* r) {
  JsonDocument doc;
  doc["configured"] = authIsConfigured();
  String csrf;
  bool login = sessionCsrf(r, csrf);
  doc["authenticated"] = login;
  if (login) doc["csrf"] = csrf;
  kirimJson(r, 200, doc);
}

static void handleSetup(AsyncWebServerRequest* r) {
  if (authIsConfigured()) { kirimPesan(r, 409, "Perangkat sudah disetel"); return; }

  uint32_t tunggu;
  if (!loginBoleh(&tunggu)) { kirimTerkunci(r, tunggu); return; }

  if (!authCheckSetupCode(param(r, "kode"))) {
    loginGagal();
    logEvent("Kode aktivasi salah dari %s", ipKlien(r).c_str());
    kirimPesan(r, 401, "Kode aktivasi salah");
    return;
  }
  String pw = param(r, "password");
  if (pw.length() < ADMIN_PASS_MIN || pw.length() > ADMIN_PASS_MAX) {
    kirimPesan(r, 400, "Password harus 10 sampai 64 karakter");
    return;
  }
  if (!authSetPassword(pw)) { kirimPesan(r, 500, "Gagal menyimpan password"); return; }

  loginBerhasil();
  logEvent("Password admin dibuat dari %s", ipKlien(r).c_str());
  mulaiSesi(r, "Setup selesai");
}

static void handleLogin(AsyncWebServerRequest* r) {
  if (!authIsConfigured()) { kirimPesan(r, 409, "Setup awal belum dilakukan"); return; }

  uint32_t tunggu;
  if (!loginBoleh(&tunggu)) { kirimTerkunci(r, tunggu); return; }

  if (!authVerify(param(r, "password"))) {
    loginGagal();
    logEvent("Login GAGAL dari %s", ipKlien(r).c_str());
    kirimPesan(r, 401, "Password salah");
    return;
  }
  loginBerhasil();
  logEvent("Login berhasil dari %s", ipKlien(r).c_str());
  mulaiSesi(r, "Login berhasil");
}

static void handleLogout(AsyncWebServerRequest* r) {
  sessionDestroy(r);
  logEvent("Logout dari %s", ipKlien(r).c_str());
  kirimPesan(r, 200, "Logout berhasil", sessionCookieHapus());
}

static void handlePassword(AsyncWebServerRequest* r) {
  if (!verifikasiPassword(r, "current")) return;
  String baru = param(r, "new");
  if (baru.length() < ADMIN_PASS_MIN || baru.length() > ADMIN_PASS_MAX) {
    kirimPesan(r, 400, "Password baru harus 10 sampai 64 karakter");
    return;
  }
  if (!authSetPassword(baru)) { kirimPesan(r, 500, "Gagal menyimpan password"); return; }
  logEvent("Password admin diganti dari %s", ipKlien(r).c_str());
  kirimPesan(r, 200, "Password diganti. Silakan login lagi", sessionCookieHapus());
}

// ============================= Waktu ==============================
static void handleStatus(AsyncWebServerRequest* r) {
  JsonDocument doc;
  isiWaktu(doc);
  doc["sinkronTerakhir"] = (uint32_t)timeLastSync();

  JsonObject p = doc["pengaturan"].to<JsonObject>();
  p["format24h"]    = settings.format24h;
  p["zona"]         = settings.zona;
  p["ntp"]          = settings.ntpServer;
  p["kontras"]      = settings.kontras;
  p["balik"]        = settings.balik;
  p["malamAktif"]   = settings.malamAktif;
  p["malamMulai"]   = settings.malamMulai;
  p["malamSelesai"] = settings.malamSelesai;
  p["malamAksi"]    = settings.malamAksi;

  doc["wifi"]   = wifiIsSta() ? "STA" : "AP";
  doc["ssid"]   = wifiIsSta() ? wifiSavedSsid() : wifiApSsid();
  doc["apSsid"] = wifiApSsid();
  doc["apPass"] = wifiApPass();
  doc["ip"]     = wifiIp();
  doc["rssi"]   = wifiRssi();
  doc["oled"]   = (bool)USE_OLED;
  doc["rtc"]    = timeHasRtc();
  kirimJson(r, 200, doc);
}

static void handleTime(AsyncWebServerRequest* r) {
  long epoch;
  bool salah = false;
  if (adaParam(r, "epoch")) {
    if (!parseLong(param(r, "epoch"), epoch) || !timeSetEpoch((time_t)epoch, SUMBER_MANUAL)) {
      kirimPesan(r, 400, "Waktu tidak valid");
      return;
    }
    logEvent("Waktu diatur dari HP oleh %s", ipKlien(r).c_str());
    kirimPesan(r, 200, "Waktu berhasil diatur");
    return;
  }

  long y, m, d, h, i, s;
  if (bacaRentang(r, "y", TAHUN_MIN, TAHUN_MAX, y, salah) &&
      bacaRentang(r, "m", 1, 12, m, salah) &&
      bacaRentang(r, "d", 1, 31, d, salah) &&
      bacaRentang(r, "h", 0, 23, h, salah) &&
      bacaRentang(r, "i", 0, 59, i, salah) &&
      bacaRentang(r, "s", 0, 59, s, salah)) {
    if (timeSetLocal(y, m, d, h, i, s)) {
      logEvent("Waktu diatur manual oleh %s", ipKlien(r).c_str());
      kirimPesan(r, 200, "Waktu berhasil diatur");
    } else {
      kirimPesan(r, 400, "Tanggal atau jam tidak valid");
    }
    return;
  }
  kirimPesan(r, 400, salah ? "Nilai di luar batas" : "Parameter kurang");
}

static void handleSettings(AsyncWebServerRequest* r) {
  Settings baru = settings;
  bool salah = false;
  long v;

  bacaBool(r, "format24h",  baru.format24h,  salah);
  bacaBool(r, "balik",      baru.balik,      salah);
  bacaBool(r, "malamAktif", baru.malamAktif, salah);
  if (bacaRentang(r, "zona",         0, JUMLAH_ZONA - 1, v, salah)) baru.zona         = (uint8_t)v;
  if (bacaRentang(r, "kontras",      0, 255,             v, salah)) baru.kontras      = (uint8_t)v;
  if (bacaRentang(r, "malamMulai",   0, 23,              v, salah)) baru.malamMulai   = (uint8_t)v;
  if (bacaRentang(r, "malamSelesai", 0, 23,              v, salah)) baru.malamSelesai = (uint8_t)v;
  if (bacaRentang(r, "malamAksi",    0, 1,               v, salah)) baru.malamAksi    = (uint8_t)v;

  if (adaParam(r, "ntp")) {
    String host = param(r, "ntp");
    host.trim();
    if (settingsNtpValid(host)) baru.ntpServer = host;
    else salah = true;
  }

  if (salah) { kirimPesan(r, 400, "Ada nilai yang tidak valid"); return; }

  settings = baru;
  settingsSave();
  timeApplyZone();
  logEvent("Pengaturan diubah oleh %s", ipKlien(r).c_str());
  kirimPesan(r, 200, "Pengaturan disimpan");
}

static void handleSync(AsyncWebServerRequest* r) {
  if (timeRequestNtp()) {
    logEvent("Sinkron NTP diminta oleh %s", ipKlien(r).c_str());
    kirimPesan(r, 200, "Sinkron NTP dimulai");
  } else {
    kirimPesan(r, 409, "ESP32 belum tersambung ke WiFi");
  }
}

// ============================= WiFi ===============================
static void handleWifiScan(AsyncWebServerRequest* r) {
  JsonDocument doc;
  int16_t n = WiFi.scanComplete();

  bool mintaScanBaru = r->hasParam("start") || (r->method() == HTTP_POST);

  if (mintaScanBaru || n == WIFI_SCAN_FAILED) {
    if (n != WIFI_SCAN_RUNNING) {
      // Hentikan percobaan sambungan STA yang macet agar radio WiFi bebas memindai
      if (WiFi.status() != WL_CONNECTED) {
        WiFi.disconnect(false);
      }
      WiFi.mode(WIFI_AP_STA);
      delay(20);
      WiFi.scanDelete();

      int16_t res = WiFi.scanNetworks(true, false, false, 100, 0);
      if (res == WIFI_SCAN_FAILED) {
        WiFi.disconnect(true);
        delay(50);
        WiFi.mode(WIFI_AP_STA);
        res = WiFi.scanNetworks(true, false, false, 100, 0);
      }
      Serial.printf("[WIFI SCAN] Mulai pemindaian asinkron, status: %d\n", res);
    }
    doc["status"] = "scanning";
    kirimJson(r, 200, doc);
    return;
  }

  if (n == WIFI_SCAN_RUNNING) {
    doc["status"] = "scanning";
    kirimJson(r, 200, doc);
    return;
  }

  if (n >= 0) {
    doc["status"] = "done";
    JsonArray arr = doc["jaringan"].to<JsonArray>();
    for (int i = 0; i < n && arr.size() < SCAN_MAX_RESULTS; i++) {
      String nama = WiFi.SSID(i);
      if (nama.length() == 0) continue;
      JsonObject o = arr.add<JsonObject>();
      o["ssid"] = nama;
      o["rssi"] = WiFi.RSSI(i);
      o["aman"] = (WiFi.encryptionType(i) != WIFI_AUTH_OPEN);
    }
    Serial.printf("[WIFI SCAN] Selesai, ditemukan %d jaringan WiFi\n", n);
    kirimJson(r, 200, doc);
    return;
  }

  doc["status"] = "failed";
  kirimJson(r, 200, doc);
}

static void handleWifiSet(AsyncWebServerRequest* r) {
  String ssid = param(r, "ssid");
  String pass = param(r, "pass");
  if (ssid.length() == 0 || ssid.length() > SSID_MAX_LEN) {
    kirimPesan(r, 400, "Nama WiFi tidak valid");
    return;
  }
  if (pass.length() > 0 && (pass.length() < WIFI_PASS_MIN_LEN || pass.length() > WIFI_PASS_MAX_LEN)) {
    kirimPesan(r, 400, "Password WiFi harus 8 sampai 63 karakter");
    return;
  }
  wifiSaveCredentials(ssid, pass);
  logEvent("WiFi diubah ke '%s' oleh %s", ssid.c_str(), ipKlien(r).c_str());   // password tidak dicatat
  kirimPesan(r, 200, "WiFi disimpan. ESP32 restart...");
  jadwalkanRestart();
}

static void handleWifiForget(AsyncWebServerRequest* r) {
  wifiForget();
  logEvent("WiFi tersimpan dihapus oleh %s", ipKlien(r).c_str());
  kirimPesan(r, 200, "WiFi dihapus. ESP32 restart...");
  jadwalkanRestart();
}

static void handleWifiApSet(AsyncWebServerRequest* r) {
  String ssid = param(r, "ssid");
  String pass = param(r, "pass");
  ssid.trim();
  if (ssid.length() == 0 || ssid.length() > SSID_MAX_LEN) {
    kirimPesan(r, 400, "Nama WiFi Hotspot tidak valid (1 sampai 32 karakter)");
    return;
  }
  if (pass.length() < 8 || pass.length() > 63) {
    kirimPesan(r, 400, "Password Hotspot harus 8 sampai 63 karakter");
    return;
  }
  wifiSaveApCredentials(ssid, pass);
  logEvent("Hotspot ESP32 diubah ke '%s' oleh %s", ssid.c_str(), ipKlien(r).c_str());
  kirimPesan(r, 200, "Hotspot ESP32 disimpan. ESP32 restart...");
  jadwalkanRestart();
}

// =========================== Perangkat ============================
static void handleDevice(AsyncWebServerRequest* r) {
  JsonDocument doc;
  doc["fw"]          = FW_VERSION;
  doc["chip"]        = ESP.getChipModel();
  doc["rev"]         = ESP.getChipRevision();
  doc["cores"]       = ESP.getChipCores();
  doc["cpuMHz"]      = ESP.getCpuFreqMHz();
  doc["uptimeDetik"] = millis() / 1000;
  doc["heapBebas"]   = ESP.getFreeHeap();
  doc["heapMin"]     = ESP.getMinFreeHeap();
  doc["flashTotal"]  = ESP.getFlashChipSize();
  doc["firmware"]    = ESP.getSketchSize();
  doc["fsTotal"]     = LittleFS.totalBytes();
  doc["fsPakai"]     = LittleFS.usedBytes();
  doc["mac"]         = WiFi.macAddress();
  doc["rssi"]        = wifiRssi();
  doc["alasanReset"] = namaAlasanReset();
  doc["otaAktif"]    = otaActive();
  doc["otaSisaDetik"] = otaRemainingSec();
  kirimJson(r, 200, doc);
}

static void handleLog(AsyncWebServerRequest* r) {
  JsonDocument doc;
  JsonArray arr = doc["log"].to<JsonArray>();
  logToJson(arr);
  kirimJson(r, 200, doc);
}

static void handleOtaEnable(AsyncWebServerRequest* r) {
  String sandi = otaEnable();
  logEvent("OTA diaktifkan oleh %s", ipKlien(r).c_str());
  JsonDocument doc;
  doc["pesan"]    = "OTA aktif";
  doc["password"] = sandi;                           // ditampilkan sekali, tidak disimpan
  doc["detik"]    = OTA_WINDOW_MS / 1000;
  doc["alamat"]   = wifiIp();
  kirimJson(r, 200, doc);
}

static void handleOtaDisable(AsyncWebServerRequest* r) {
  otaDisable();
  kirimPesan(r, 200, "OTA dimatikan");
}

static void handleReboot(AsyncWebServerRequest* r) {
  logEvent("Reboot diminta oleh %s", ipKlien(r).c_str());
  kirimPesan(r, 200, "ESP32 restart...");
  jadwalkanRestart();
}

static void handleFactoryReset(AsyncWebServerRequest* r) {
  if (!verifikasiPassword(r, "password")) return;
  logEvent("RESET PABRIK oleh %s", ipKlien(r).c_str());
  settingsClear();
  wifiWipe();
  authWipe();
  kirimPesan(r, 200, "Reset pabrik selesai. ESP32 restart...", sessionCookieHapus());
  jadwalkanRestart();
}

#include "mochi.h"
#include "display.h"

static void handleMochiGet(AsyncWebServerRequest* r) {
  JsonDocument doc;
  doc["type"]     = (int)mochiGetType();
  doc["typeName"] = mochiGetTypeName(mochiGetType());
  doc["mode"]     = (int)displayGetMode();
  kirimJson(r, 200, doc);
}

static void handleMochiSet(AsyncWebServerRequest* r) {
  if (adaParam(r, "type")) {
    int t = param(r, "type").toInt();
    if (t >= 0 && t < MOCHI_COUNT) {
      mochiSetType((MochiType)t);
    }
  }
  if (adaParam(r, "mode")) {
    int m = param(r, "mode").toInt();
    if (m >= 0 && m < DISP_COUNT) {
      displaySetMode((DisplayMode)m);
    }
  }
  JsonDocument doc;
  doc["pesan"]    = "Karakter Dasai Mochi diperbarui";
  doc["type"]     = (int)mochiGetType();
  doc["typeName"] = mochiGetTypeName(mochiGetType());
  doc["mode"]     = (int)displayGetMode();
  kirimJson(r, 200, doc);
}

static void handleDisplayMode(AsyncWebServerRequest* r) {
  if (!adaParam(r, "mode")) {
    kirimPesan(r, 400, "Parameter mode diperlukan");
    return;
  }
  int m = param(r, "mode").toInt();
  if (m >= 0 && m < DISP_COUNT) {
    displaySetMode((DisplayMode)m);
    kirimPesan(r, 200, "Mode layar diperbarui");
  } else {
    kirimPesan(r, 400, "Mode tidak valid");
  }
}

// ============================ Marquee ============================
static void handleMarqueeGet(AsyncWebServerRequest* r) {
  JsonDocument doc;
  doc["text"]  = marqueeGetText();
  doc["speed"] = marqueeGetSpeed();
  kirimJson(r, 200, doc);
}

static void handleMarqueeSet(AsyncWebServerRequest* r) {
  if (adaParam(r, "speed")) {
    int spd = param(r, "speed").toInt();
    if (spd >= 10 && spd <= 200) {
      marqueeSetSpeed((uint16_t)spd);
    }
  }

  if (adaParam(r, "text")) {
    String txt = param(r, "text");
    txt.trim();
    if (txt.length() > 80) txt = txt.substring(0, 80);
    marqueeSetText(txt);
    if (txt.length() > 0) logEvent("Marquee: '%.30s' (%d ms)", txt.c_str(), marqueeGetSpeed());
    else                  logEvent("Marquee dihapus");
    kirimPesan(r, 200, txt.length() > 0 ? "Teks & kecepatan marquee disimpan" : "Teks marquee dihapus");
    return;
  }

  kirimPesan(r, 200, "Kecepatan marquee disimpan");
}

// ============================ OLED Frame ============================
#if USE_OLED
#include <Adafruit_SSD1306.h>
extern Adafruit_SSD1306 oled;   // defined in display.cpp (non-static)

static void handleOledFrame(AsyncWebServerRequest* r) {
  const uint8_t* buf = oled.getBuffer();
  if (!buf) { kirimPesan(r, 503, "OLED tidak tersedia"); return; }
  // 128x64 / 8 = 1024 bytes framebuffer
  AsyncWebServerResponse* resp = r->beginResponse(200, "application/octet-stream", buf, 1024);
  resp->addHeader("Cache-Control", "no-cache, no-store");
  r->send(resp);
}
#endif

// ============================ Inisialisasi ========================
void webBegin() {
  if (!LittleFS.begin(false)) {
    Serial.println("LittleFS gagal. Jalankan: pio run -e esp32_only -t uploadfs");
  }

  // Header keamanan untuk semua respons (statis maupun API)
  DefaultHeaders::Instance().addHeader("Content-Security-Policy", CSP_POLICY);
  DefaultHeaders::Instance().addHeader("X-Content-Type-Options", "nosniff");
  DefaultHeaders::Instance().addHeader("X-Frame-Options", "DENY");
  DefaultHeaders::Instance().addHeader("Referrer-Policy", "no-referrer");
  DefaultHeaders::Instance().addHeader("Permissions-Policy", "geolocation=(), camera=(), microphone=()");

  rute("/api/public/clock",  HTTP_GET,  AKSES_PUBLIK, handleClockPublik);
  rute("/api/auth/state",    HTTP_GET,  AKSES_PUBLIK, handleAuthState);
  rute("/api/auth/setup",    HTTP_POST, AKSES_PUBLIK, handleSetup);
  rute("/api/auth/login",    HTTP_POST, AKSES_PUBLIK, handleLogin);
  rute("/api/auth/logout",   HTTP_POST, AKSES_ADMIN,  handleLogout);
  rute("/api/auth/password", HTTP_POST, AKSES_ADMIN,  handlePassword);

  rute("/api/status",        HTTP_GET,  AKSES_ADMIN,  handleStatus);
  rute("/api/time",          HTTP_POST, AKSES_ADMIN,  handleTime);
  rute("/api/settings",      HTTP_POST, AKSES_ADMIN,  handleSettings);
  rute("/api/sync",          HTTP_POST, AKSES_ADMIN,  handleSync);

  rute("/api/wifi/scan",     HTTP_GET,  AKSES_ADMIN,  handleWifiScan);
  rute("/api/wifi/scan",     HTTP_POST, AKSES_ADMIN,  handleWifiScan);
  rute("/api/wifi/forget",   HTTP_POST, AKSES_ADMIN,  handleWifiForget);
  rute("/api/wifi/ap",       HTTP_POST, AKSES_ADMIN,  handleWifiApSet);
  rute("/api/wifi",          HTTP_POST, AKSES_ADMIN,  handleWifiSet);

  rute("/api/mochi",         HTTP_GET,  AKSES_ADMIN,  handleMochiGet);
  rute("/api/mochi",         HTTP_POST, AKSES_ADMIN,  handleMochiSet);
  rute("/api/display/mode",  HTTP_POST, AKSES_ADMIN,  handleDisplayMode);

  rute("/api/marquee",       HTTP_GET,  AKSES_ADMIN,  handleMarqueeGet);
  rute("/api/marquee",       HTTP_POST, AKSES_ADMIN,  handleMarqueeSet);

#if USE_OLED
  rute("/api/oled/frame",    HTTP_GET,  AKSES_ADMIN,  handleOledFrame);
#endif

  rute("/api/device",        HTTP_GET,  AKSES_ADMIN,  handleDevice);
  rute("/api/log",           HTTP_GET,  AKSES_ADMIN,  handleLog);
  rute("/api/ota/enable",    HTTP_POST, AKSES_ADMIN,  handleOtaEnable);
  rute("/api/ota/disable",   HTTP_POST, AKSES_ADMIN,  handleOtaDisable);
  rute("/api/reboot",        HTTP_POST, AKSES_ADMIN,  handleReboot);
  rute("/api/factory-reset", HTTP_POST, AKSES_ADMIN,  handleFactoryReset);

  server.serveStatic("/", LittleFS, "/")
        .setDefaultFile("index.html")
        .setCacheControl("max-age=300");

  server.onNotFound([](AsyncWebServerRequest* r) {
    if (r->url().startsWith("/api/")) kirimPesan(r, 404, "Endpoint tidak ditemukan");
    else r->send(404, "text/plain", "Tidak ditemukan");
  });

  server.begin();
  Serial.printf("Web server aktif: http://%s\n", wifiIp().c_str());
}

void webLoop() {
  if (restartTertunda && (int32_t)(millis() - restartPada) >= 0) ESP.restart();
}
