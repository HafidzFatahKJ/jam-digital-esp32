#include "security.h"
#include "config.h"
#include "eventlog.h"
#include "util.h"
#include <Preferences.h>
#include <esp_system.h>
#include "mbedtls/md.h"

// ======================= Password admin =======================
static Preferences prefs;
static bool        terkonfigurasi = false;
static char        kodeSetup[SETUP_CODE_LEN + 1] = {0};

static void buatKodeSetup() {
  uint32_t maks = 1;
  for (uint8_t i = 0; i < SETUP_CODE_LEN; i++) maks *= 10;
  snprintf(kodeSetup, sizeof(kodeSetup), "%0*lu", SETUP_CODE_LEN, (unsigned long)(esp_random() % maks));
}

// PBKDF2-HMAC-SHA256, satu blok keluaran (32 byte). RFC 8018 bagian 5.2.
static bool pbkdf2(const char* pass, size_t panjangPass, const uint8_t* salt, uint8_t* keluaran) {
  mbedtls_md_context_t ctx;
  mbedtls_md_init(&ctx);
  const mbedtls_md_info_t* info = mbedtls_md_info_from_type(MBEDTLS_MD_SHA256);
  bool ok = false;

  if (mbedtls_md_setup(&ctx, info, 1) == 0) {
    uint8_t u[HASH_LEN];
    uint8_t t[HASH_LEN];
    uint8_t blok1[SALT_LEN + 4];
    memcpy(blok1, salt, SALT_LEN);
    blok1[SALT_LEN]     = 0;
    blok1[SALT_LEN + 1] = 0;
    blok1[SALT_LEN + 2] = 0;
    blok1[SALT_LEN + 3] = 1;                       // nomor blok = 1

    mbedtls_md_hmac_starts(&ctx, (const uint8_t*)pass, panjangPass);
    mbedtls_md_hmac_update(&ctx, blok1, sizeof(blok1));
    mbedtls_md_hmac_finish(&ctx, u);
    memcpy(t, u, HASH_LEN);

    for (uint32_t i = 1; i < PBKDF2_ITER; i++) {
      mbedtls_md_hmac_reset(&ctx);
      mbedtls_md_hmac_update(&ctx, u, HASH_LEN);
      mbedtls_md_hmac_finish(&ctx, u);
      for (uint8_t j = 0; j < HASH_LEN; j++) t[j] ^= u[j];
    }
    memcpy(keluaran, t, HASH_LEN);
    ok = true;
  }
  mbedtls_md_free(&ctx);
  return ok;
}

static bool samaBytes(const uint8_t* a, const uint8_t* b, size_t n) {
  uint8_t selisih = 0;
  for (size_t i = 0; i < n; i++) selisih |= a[i] ^ b[i];
  return selisih == 0;
}

void authBegin() {
  authSetPassword("ganti-password-ini");
  Serial.println("Password admin web disetel ke: ganti-password-ini");
}

bool        authIsConfigured() { return terkonfigurasi; }
const char* authSetupCode()    { return terkonfigurasi ? "" : kodeSetup; }

bool authCheckSetupCode(const String& kode) {
  if (terkonfigurasi || kodeSetup[0] == 0) return false;
  return samaKonstan(kodeSetup, kode.c_str());
}

bool authSetPassword(const String& pass) {
  if (pass.length() < ADMIN_PASS_MIN || pass.length() > ADMIN_PASS_MAX) return false;
  uint8_t salt[SALT_LEN];
  uint8_t hash[HASH_LEN];
  esp_fill_random(salt, SALT_LEN);
  if (!pbkdf2(pass.c_str(), pass.length(), salt, hash)) return false;

  prefs.begin(AUTH_NS, false);
  prefs.putBytes(KEY_SALT, salt, SALT_LEN);
  prefs.putBytes(KEY_HASH, hash, HASH_LEN);
  prefs.end();

  terkonfigurasi = true;
  kodeSetup[0] = 0;
  sessionDestroyAll();
  return true;
}

bool authVerify(const String& pass) {
  if (!terkonfigurasi || pass.length() > ADMIN_PASS_MAX) return false;
  uint8_t salt[SALT_LEN];
  uint8_t tersimpan[HASH_LEN];
  uint8_t hitung[HASH_LEN];

  prefs.begin(AUTH_NS, true);
  size_t a = prefs.getBytes(KEY_SALT, salt, SALT_LEN);
  size_t b = prefs.getBytes(KEY_HASH, tersimpan, HASH_LEN);
  prefs.end();
  if (a != SALT_LEN || b != HASH_LEN) return false;

  if (!pbkdf2(pass.c_str(), pass.length(), salt, hitung)) return false;
  return samaBytes(tersimpan, hitung, HASH_LEN);
}

void authReset() {
  prefs.begin(AUTH_NS, false);
  prefs.remove(KEY_SALT);
  prefs.remove(KEY_HASH);
  prefs.end();
  terkonfigurasi = false;
  buatKodeSetup();
  sessionDestroyAll();
}

void authWipe() {
  prefs.begin(AUTH_NS, false);
  prefs.clear();
  prefs.end();
  terkonfigurasi = false;
  sessionDestroyAll();
}

// ============================ Sesi ============================
struct Sesi {
  bool     dipakai;
  char     sid[TOKEN_BYTES * 2 + 1];
  char     csrf[TOKEN_BYTES * 2 + 1];
  uint32_t dibuat;
  uint32_t terakhir;
};

static Sesi sesi[MAX_SESSIONS];

static bool ambilCookie(AsyncWebServerRequest* r, const char* nama, String& hasil) {
  if (!r->hasHeader("Cookie")) return false;
  String c = r->header("Cookie");
  String kunci = String(nama) + "=";
  int mulai = 0;
  while (mulai < (int)c.length()) {
    int akhir = c.indexOf(';', mulai);
    if (akhir < 0) akhir = c.length();
    String bagian = c.substring(mulai, akhir);
    bagian.trim();
    if (bagian.startsWith(kunci)) {
      hasil = bagian.substring(kunci.length());
      return true;
    }
    mulai = akhir + 1;
  }
  return false;
}

static int cariSesi(AsyncWebServerRequest* r) {
  String sid;
  if (!ambilCookie(r, "sid", sid)) return -1;
  const uint32_t now = millis();
  int ketemu = -1;
  for (uint8_t i = 0; i < MAX_SESSIONS; i++) {
    Sesi& s = sesi[i];
    if (!s.dipakai) continue;
    if (now - s.dibuat > SESSION_ABSOLUTE_MS || now - s.terakhir > SESSION_IDLE_MS) {
      s.dipakai = false;                         // kedaluwarsa
      continue;
    }
    if (samaKonstan(s.sid, sid.c_str())) ketemu = i;   // tidak berhenti awal agar waktu seragam
  }
  return ketemu;
}

bool sessionCreate(IPAddress ip, String& sid, String& csrf) {
  // Pilih slot kosong; jika penuh, ganti sesi yang paling lama tidak aktif
  int slot = -1;
  uint32_t paling = 0;
  const uint32_t now = millis();
  for (uint8_t i = 0; i < MAX_SESSIONS; i++) {
    if (!sesi[i].dipakai) { slot = i; break; }
    uint32_t umur = now - sesi[i].terakhir;
    if (slot < 0 || umur > paling) { slot = i; paling = umur; }
  }
  if (slot < 0) return false;

  Sesi& s = sesi[slot];
  s.dipakai  = true;
  s.dibuat   = now;
  s.terakhir = now;
  sid  = randomHex(TOKEN_BYTES);
  csrf = randomHex(TOKEN_BYTES);
  strlcpy(s.sid,  sid.c_str(),  sizeof(s.sid));
  strlcpy(s.csrf, csrf.c_str(), sizeof(s.csrf));
  return true;
}

AuthHasil sessionCheck(AsyncWebServerRequest* r, bool wajibCsrf) {
  int i = cariSesi(r);
  if (i < 0) return AUTH_BELUM_LOGIN;
  if (wajibCsrf) {
    if (!r->hasHeader("X-CSRF-Token")) return AUTH_CSRF_SALAH;
    String token = r->header("X-CSRF-Token");
    if (!samaKonstan(sesi[i].csrf, token.c_str())) return AUTH_CSRF_SALAH;
  }
  sesi[i].terakhir = millis();
  return AUTH_OK;
}

bool sessionCsrf(AsyncWebServerRequest* r, String& csrf) {
  int i = cariSesi(r);
  if (i < 0) return false;
  csrf = sesi[i].csrf;
  return true;
}

void sessionDestroy(AsyncWebServerRequest* r) {
  int i = cariSesi(r);
  if (i >= 0) sesi[i].dipakai = false;
}

void sessionDestroyAll() {
  for (uint8_t i = 0; i < MAX_SESSIONS; i++) sesi[i].dipakai = false;
}

String sessionCookie(const String& sid) {
  return "sid=" + sid + "; Path=/; HttpOnly; SameSite=Strict; Max-Age=" +
         String(SESSION_ABSOLUTE_MS / 1000);
}

String sessionCookieHapus() {
  return "sid=; Path=/; HttpOnly; SameSite=Strict; Max-Age=0";
}

// ================== Pembatasan percobaan login ==================
static uint8_t  jumlahGagal  = 0;
static uint8_t  levelKunci   = 0;
static uint32_t kunciSampai  = 0;
static bool     sedangKunci  = false;

bool loginBoleh(uint32_t* tungguMs) {
  if (!sedangKunci) { *tungguMs = 0; return true; }
  int32_t sisa = (int32_t)(kunciSampai - millis());
  if (sisa <= 0) { sedangKunci = false; *tungguMs = 0; return true; }
  *tungguMs = (uint32_t)sisa;
  return false;
}

void loginGagal() {
  jumlahGagal++;
  if (jumlahGagal < LOGIN_FAIL_LIMIT) return;
  jumlahGagal = 0;
  uint32_t jeda = LOCKOUT_BASE_MS << levelKunci;
  if (jeda > LOCKOUT_MAX_MS || jeda < LOCKOUT_BASE_MS) jeda = LOCKOUT_MAX_MS;
  if (levelKunci < 8) levelKunci++;
  kunciSampai = millis() + jeda;
  sedangKunci = true;
  logEvent("Login dikunci %lu detik (terlalu banyak percobaan)", (unsigned long)(jeda / 1000));
}

void loginBerhasil() {
  jumlahGagal = 0;
  levelKunci  = 0;
  sedangKunci = false;
}

// ========================== Rate limit ==========================
struct SlotRate {
  uint32_t ip;
  uint32_t mulaiJendela;
  uint16_t jumlah;
};

static SlotRate slotRate[RATE_SLOTS];

bool rateAllow(IPAddress ip) {
  const uint32_t kunci = (uint32_t)ip;
  const uint32_t now   = millis();
  int slot = -1;
  int tertua = 0;

  for (uint8_t i = 0; i < RATE_SLOTS; i++) {
    if (slotRate[i].ip == kunci) { slot = i; break; }
    if (slotRate[i].mulaiJendela < slotRate[tertua].mulaiJendela) tertua = i;
  }
  if (slot < 0) {
    slot = tertua;
    slotRate[slot] = { kunci, now, 0 };
  }
  if (now - slotRate[slot].mulaiJendela >= RATE_WINDOW_MS) {
    slotRate[slot].mulaiJendela = now;
    slotRate[slot].jumlah = 0;
  }
  slotRate[slot].jumlah++;
  return slotRate[slot].jumlah <= RATE_MAX_REQ;
}

