#pragma once
#include <Arduino.h>

bool   wifiBegin();                 // true jika tersambung sebagai klien (STA)
void   wifiLoop();                  // tangani sambung ulang otomatis & deteksi status
bool   wifiIsSta();
String wifiIp();
int    wifiRssi();                  // dBm, 0 jika tidak tersambung
String wifiApSsid();
String wifiApPass();
String wifiSavedSsid();
void   wifiSaveCredentials(const String& ssid, const String& pass);
void   wifiSaveApCredentials(const String& ssid, const String& pass);
void   wifiForget();
void   wifiWipe();                  // hapus semua data WiFi (reset pabrik)

