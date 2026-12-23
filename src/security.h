#pragma once
#include <Arduino.h>
#include <ESPAsyncWebServer.h>

enum AuthHasil : uint8_t { AUTH_OK, AUTH_BELUM_LOGIN, AUTH_CSRF_SALAH };

// --- Password admin ---
void        authBegin();
bool        authIsConfigured();
const char* authSetupCode();                    // kosong jika sudah dikonfigurasi
bool        authCheckSetupCode(const String& kode);
bool        authSetPassword(const String& pass);
bool        authVerify(const String& pass);
void        authReset();                        // hapus password, kembali ke setup awal
void        authWipe();                         // hapus seluruh data auth (reset pabrik)

// --- Sesi ---
bool        sessionCreate(IPAddress ip, String& sid, String& csrf);
AuthHasil   sessionCheck(AsyncWebServerRequest* r, bool wajibCsrf);
bool        sessionCsrf(AsyncWebServerRequest* r, String& csrf);
void        sessionDestroy(AsyncWebServerRequest* r);
void        sessionDestroyAll();
String      sessionCookie(const String& sid);
String      sessionCookieHapus();

// --- Pembatasan login ---
bool        loginBoleh(uint32_t* tungguMs);
void        loginGagal();
void        loginBerhasil();

// --- Rate limit ---
bool        rateAllow(IPAddress ip);

