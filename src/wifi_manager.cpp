#include "wifi_manager.h"
#include "timekeeper.h"
#include "config.h"
#include "eventlog.h"
#include "util.h"
#include <WiFi.h>
#include <ESPmDNS.h>
#include <Preferences.h>

static bool   modeSta = false;
static String apSsid  = AP_SSID;
static String apPass  = AP_PASS;

static void siapkanApCredentials() {
  Preferences p;
  p.begin(WIFI_NS, false);
  if (!p.isKey("ap_init_v2")) {
    apSsid = AP_SSID;
    apPass = AP_PASS;
    p.putString(KEY_APSSID, apSsid);
    p.putString(KEY_APPASS, apPass);
    p.putBool("ap_init_v2", true);
  } else {
    apSsid = p.getString(KEY_APSSID, AP_SSID);
    apPass = p.getString(KEY_APPASS, AP_PASS);
  }
  p.end();
}

static void mulaiMdns() {
  if (MDNS.begin(MDNS_NAME)) MDNS.addService("http", "tcp", HTTP_PORT);
}

String wifiApSsid() { return apSsid; }
String wifiApPass() { return apPass; }

String wifiSavedSsid() {
  Preferences p;
  p.begin(WIFI_NS, true);
  String s = p.getString(KEY_SSID, "");
  p.end();
  return s;
}

void wifiSaveCredentials(const String& ssid, const String& pass) {
  Preferences p;
  p.begin(WIFI_NS, false);
  p.putString(KEY_SSID, ssid);
  p.putString(KEY_PASS, pass);
  p.end();
}

void wifiSaveApCredentials(const String& ssid, const String& pass) {
  Preferences p;
  p.begin(WIFI_NS, false);
  p.putString(KEY_APSSID, ssid);
  p.putString(KEY_APPASS, pass);
  p.putBool("ap_init_v2", true);
  p.end();
  apSsid = ssid;
  apPass = pass;
}

void wifiForget() {
  Preferences p;
  p.begin(WIFI_NS, false);
  p.remove(KEY_SSID);
  p.remove(KEY_PASS);
  p.end();

  // Hapus kredensial yang tersimpan di NVS internal driver WiFi ESP32
  WiFi.disconnect(true, true);
}

void wifiWipe() {
  Preferences p;
  p.begin(WIFI_NS, false);
  p.clear();
  p.end();
}

bool wifiBegin() {
  siapkanApCredentials();

  Preferences p;
  p.begin(WIFI_NS, true);
  String ssid = p.getString(KEY_SSID, "");
  String pass = p.getString(KEY_PASS, "");
  p.end();

  if (ssid.length() > 0) {
    // Mode Dual: Hotspot AP + Station (sambung router)
    WiFi.mode(WIFI_AP_STA);
    WiFi.softAP(wifiApSsid().c_str(), apPass.c_str(), AP_CHANNEL, AP_HIDDEN, AP_MAX_CLIENTS);

    logEvent("Menyambung ke WiFi: %s", ssid.c_str());
    WiFi.setHostname(MDNS_NAME);
    WiFi.begin(ssid.c_str(), pass.c_str());

    uint32_t mulai = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - mulai < WIFI_TIMEOUT_MS) delay(200);

    if (WiFi.status() == WL_CONNECTED) {
      modeSta = true;
      mulaiMdns();
      logEvent("WiFi tersambung, IP %s", WiFi.localIP().toString().c_str());
      Serial.println("=== KONEKSI DUAL AKTIF ===");
      Serial.printf("Hotspot ESP32: %s (http://%s)\n", wifiApSsid().c_str(), WiFi.softAPIP().toString().c_str());
      Serial.printf("WiFi Router  : %s (http://%s)\n", ssid.c_str(), WiFi.localIP().toString().c_str());
      return true;
    }
    logEvent("Gagal menyambung WiFi router, beralih ke mode Hotspot saja");
  }

  // Jika tidak ada WiFi tersimpan (setelah lupakan WiFi) atau gagal:
  // Masuk murni ke MODE HOTSPOT AP saja (Station radio dimatikan)
  WiFi.disconnect(true, true);
  WiFi.mode(WIFI_AP);
  WiFi.softAP(wifiApSsid().c_str(), apPass.c_str(), AP_CHANNEL, AP_HIDDEN, AP_MAX_CLIENTS);
  modeSta = false;

  Serial.println("=== MODE HOTSPOT AP SAJA ===");
  Serial.printf("WiFi     : %s\n", wifiApSsid().c_str());
  Serial.printf("Password : %s\n", apPass.c_str());
  Serial.printf("Alamat   : http://%s\n", WiFi.softAPIP().toString().c_str());
  return false;
}

bool wifiIsSta() {
  return modeSta && WiFi.status() == WL_CONNECTED;
}

String wifiIp() {
  return modeSta ? WiFi.localIP().toString() : WiFi.softAPIP().toString();
}

int wifiRssi() {
  return wifiIsSta() ? WiFi.RSSI() : 0;
}

void wifiLoop() {
  static bool wasConnected = false;
  static uint32_t lastReconnectTry = 0;
  static bool firstRun = true;

  bool isConnected = (WiFi.status() == WL_CONNECTED);

  if (firstRun) {
    wasConnected = isConnected;
    firstRun = false;
  }

  // Transisi: Offline -> Online (Internet terhubung kembali)
  if (isConnected && !wasConnected) {
    modeSta = true;
    mulaiMdns();
    logEvent("WiFi terhubung! IP %s", WiFi.localIP().toString().c_str());
    Serial.printf("[WIFI] Tersambung ke AP! IP: %s. Sinkronisasi jam internet (NTP)...\n", WiFi.localIP().toString().c_str());
    timeRequestNtp();
  }
  // Transisi: Online -> Offline (Internet terputus)
  else if (!isConnected && wasConnected) {
    modeSta = false;
    logEvent("WiFi terputus, beralih ke RTC");
    Serial.println("[WIFI] Koneksi router terputus. Jam beralih ke pewaktu RTC / internal.");
  }

  // Coba sambung ulang non-blocking setiap 30 detik jika ada SSID tersimpan
  if (!isConnected && wifiSavedSsid().length() > 0) {
    if (millis() - lastReconnectTry >= 30000) {
      lastReconnectTry = millis();
      WiFi.reconnect();
    }
  }

  wasConnected = isConnected;
}

