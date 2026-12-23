#include "display.h"
#include "config.h"
#include "settings.h"
#include "timekeeper.h"
#include "wifi_manager.h"
#include "security.h"

static uint32_t terakhirGambar = 0;

static const char* const NAMA_HARI[]  = {"MINGGU", "SENIN", "SELASA", "RABU", "KAMIS", "JUMAT", "SABTU"};
static const char* const NAMA_BULAN[] = {"JAN", "FEB", "MAR", "APR", "MEI", "JUN",
                                         "JUL", "AGU", "SEP", "OKT", "NOV", "DES"};

// ---------- Bantuan umum (dipakai mode OLED maupun Serial) ----------
static int jamTampil(const struct tm& t) {
  if (settings.format24h) return t.tm_hour;
  int h = t.tm_hour % 12;
  return h == 0 ? 12 : h;
}

static const char* penandaAmPm(const struct tm& t) {
  if (settings.format24h) return "";
  return t.tm_hour >= 12 ? "PM " : "AM ";
}

#if !USE_OLED
// =================== Mode tanpa OLED: Serial Monitor ===================
constexpr uint8_t PENGINGAT_SETUP_TIAP = 10;     // detik


static uint8_t hitungPengingat = 0;

void displayBegin() {
  Serial.println("Mode tanpa OLED: tampilan dicetak ke Serial Monitor");
}

void displayLoop() {
  if (millis() - terakhirGambar < SERIAL_PRINT_MS) return;
  terakhirGambar = millis();

  if (!authIsConfigured()) {
    if (hitungPengingat++ % PENGINGAT_SETUP_TIAP == 0) {
      Serial.printf("SETUP AWAL: kode aktivasi %s, buka http://%s\n", authSetupCode(), wifiIp().c_str());
    }
    return;
  }

  struct tm t;
  if (!timeLocal(&t)) {
    Serial.printf("Waktu belum diatur. Buka http://%s\n", wifiIp().c_str());
    return;
  }
  Serial.printf("%s, %02d %s %04d  %02d:%02d:%02d %s[%s]\n",
                NAMA_HARI[t.tm_wday], t.tm_mday, NAMA_BULAN[t.tm_mon], t.tm_year + 1900,
                jamTampil(t), t.tm_min, t.tm_sec, penandaAmPm(t), timeSource());
}

void displayNextMode() {}
DisplayMode displayGetMode() { return DISP_MOCHI; }
void displaySetMode(DisplayMode) {}

#else
// ============================= Mode OLED =============================
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include "marquee.h"
#include "mochi.h"          // diperlukan untuk MochiType enum di layarSplit()

static bool dalamJamMalam(int jam) {
  if (!settings.malamAktif) return false;
  const uint8_t a = settings.malamMulai;
  const uint8_t b = settings.malamSelesai;
  if (a == b) return false;
  return (a < b) ? (jam >= a && jam < b) : (jam >= a || jam < b);
}

// Tata letak (piksel)
constexpr uint8_t UKURAN_JAM      = 3;
constexpr uint8_t UKURAN_DETIK    = 2;
constexpr uint8_t LEBAR_HURUF     = 6;
constexpr uint8_t TINGGI_HURUF    = 8;
constexpr uint8_t Y_HEADER        = 1;
constexpr uint8_t Y_GARIS_ATAS    = 10;
constexpr uint8_t Y_JAM           = 14;
constexpr uint8_t Y_BAR           = 40;
constexpr uint8_t TINGGI_BAR      = 4;
constexpr uint8_t Y_TANGGAL       = 50;
constexpr uint8_t JARAK_JAM_DETIK = 4;
constexpr uint8_t MARGIN_X        = 2;
constexpr uint8_t DETIK_MAKS      = 59;
constexpr uint8_t ROTASI_NORMAL   = 0;
constexpr uint8_t ROTASI_BALIK    = 2;

// Non-static agar bisa di-extern dari web_server.cpp untuk /api/oled/frame
Adafruit_SSD1306 oled(OLED_WIDTH, OLED_HEIGHT, &Wire, OLED_RESET);
static bool    oledOk           = false;
static bool    layarMati        = false;
static int16_t kontrasTerpasang = -1;
static int8_t  rotasiTerpasang  = -1;

static void cetakTengah(const char* teks, int16_t y, uint8_t ukuran) {
  oled.setTextSize(ukuran);
  oled.setTextColor(SSD1306_WHITE);
  int16_t len = (int16_t)strlen(teks);
  int16_t x = (OLED_WIDTH - (len * 6 * ukuran)) / 2;
  if (x < 0) x = 0;
  oled.setCursor(x, y);
  oled.print(teks);
}

static void cetakKanan(const char* teks, int16_t y) {
  oled.setTextSize(1);
  oled.setTextColor(SSD1306_WHITE);
  int16_t len = (int16_t)strlen(teks);
  int16_t x = OLED_WIDTH - (len * 6) - MARGIN_X;
  if (x < 0) x = 0;
  oled.setCursor(x, y);
  oled.print(teks);
}

// Terapkan kontras, putar layar, dan hidup/mati hanya saat nilainya berubah
static void terapkanPengaturanLayar(bool malam) {
  const bool matikan = malam && settings.malamAktif && settings.malamAksi == 1;
  const uint8_t kontras = (malam && settings.malamAktif && settings.malamAksi == 0)
                          ? NIGHT_DIM_CONTRAST
                          : settings.kontras;
  const uint8_t rotasi  = settings.balik ? ROTASI_BALIK : ROTASI_NORMAL;

  if (matikan != layarMati) {
    oled.ssd1306_command(matikan ? SSD1306_DISPLAYOFF : SSD1306_DISPLAYON);
    layarMati = matikan;
  }

  if (kontras != (uint8_t)kontrasTerpasang) {
    // 1. Set Contrast command
    oled.ssd1306_command(SSD1306_SETCONTRAST);
    oled.ssd1306_command(kontras);

    // 2. Sesuaikan Precharge & VCOM detect agar kontras rendah benar-benar redup (dim) pada modul OLED SSD1306
    oled.ssd1306_command(SSD1306_SETPRECHARGE);
    if (kontras <= 10) {
      oled.ssd1306_command(0x22); // Precharge minimal untuk kecerahan sangat rendah
    } else {
      oled.ssd1306_command(0xF1); // Nilai default charge pump bawaan
    }

    oled.ssd1306_command(SSD1306_SETVCOMDETECT);
    if (kontras <= 10) {
      oled.ssd1306_command(0x00); // 0.65 x Vcc (redup)
    } else {
      oled.ssd1306_command(0x40); // 0.77 x Vcc (default)
    }

    kontrasTerpasang = kontras;
    Serial.printf("[OLED] Kontras diperbarui: %d\n", kontras);
  }

  if (rotasi != (uint8_t)rotasiTerpasang) {
    oled.setRotation(rotasi);
    rotasiTerpasang = rotasi;
  }
}

// ---------- Layar-layar ----------
static void layarSetup() {
  cetakTengah("SETUP AWAL", 0, 1);
  cetakTengah("Kode aktivasi:", 10, 1);
  cetakTengah(authSetupCode(), 20, 2);

  oled.setTextSize(1);
  if (wifiIsSta()) {
    oled.setCursor(MARGIN_X, 44);
    oled.print("Buka:");
    oled.setCursor(MARGIN_X, 54);
    oled.print(wifiIp());
  } else {
    oled.setCursor(MARGIN_X, 40);
    oled.print("WiFi:");
    oled.print(wifiApSsid());
    oled.setCursor(MARGIN_X, 48);
    oled.print("Sandi:");
    oled.print(wifiApPass());
    oled.setCursor(MARGIN_X, 56);
    oled.print(wifiIp());
  }
}

static void layarAturWaktu() {
  oled.drawRect(0, 0, OLED_WIDTH, OLED_HEIGHT, SSD1306_WHITE);
  cetakTengah("JAM DIGITAL", 4, 1);
  oled.drawFastHLine(0, 15, OLED_WIDTH, SSD1306_WHITE);
  cetakTengah("ATUR WAKTU", 20, 1);
  cetakTengah("Sambungkan WiFi:", 32, 1);
  char buf[32];
  snprintf(buf, sizeof(buf), "%s", wifiApSsid().c_str());
  cetakTengah(buf, 42, 1);
  snprintf(buf, sizeof(buf), "http://%s", wifiIp().c_str());
  cetakTengah(buf, 52, 1);
}

static void gambarHeader(const struct tm& t) {
  oled.setTextSize(1);
  oled.setTextColor(SSD1306_WHITE);
  oled.setCursor(MARGIN_X, Y_HEADER);
  oled.print(NAMA_HARI[t.tm_wday]);

  // Kanan: Suhu (jika valid) + penanda/sumber waktu, misal: "30.5C NTP"
  char kanan[20];
  float suhu = timeGetTempC();
  if (suhu > -50.0f) {
    snprintf(kanan, sizeof(kanan), "%.1fC %s%s", suhu, penandaAmPm(t), timeSource());
  } else {
    snprintf(kanan, sizeof(kanan), "%s%s", penandaAmPm(t), timeSource());
  }
  cetakKanan(kanan, Y_HEADER);
  oled.drawFastHLine(0, Y_GARIS_ATAS, OLED_WIDTH, SSD1306_WHITE);
}

static void gambarWaktu(const struct tm& t) {
  const uint8_t lebarJam   = 5 * LEBAR_HURUF * UKURAN_JAM;
  const uint8_t lebarDtk   = 2 * LEBAR_HURUF * UKURAN_DETIK;
  const uint8_t tinggiJam  = TINGGI_HURUF * UKURAN_JAM;
  const uint8_t tinggiDtk  = TINGGI_HURUF * UKURAN_DETIK;
  const uint8_t totalLebar = lebarJam + JARAK_JAM_DETIK + lebarDtk;
  const uint8_t xAwal      = (OLED_WIDTH - totalLebar) / 2;
  const uint8_t lebarDua   = 2 * LEBAR_HURUF * UKURAN_JAM;

  char jam[3], menit[3], detik[3];
  snprintf(jam,   sizeof(jam),   "%02d", jamTampil(t));
  snprintf(menit, sizeof(menit), "%02d", t.tm_min);
  snprintf(detik, sizeof(detik), "%02d", t.tm_sec);

  oled.setTextSize(UKURAN_JAM);
  oled.setCursor(xAwal, Y_JAM);
  oled.print(jam);
  if (t.tm_sec % 2 == 0) {                        // titik dua berkedip
    oled.setCursor(xAwal + lebarDua, Y_JAM);
    oled.print(":");
  }
  oled.setCursor(xAwal + lebarDua + LEBAR_HURUF * UKURAN_JAM, Y_JAM);
  oled.print(menit);

  oled.setTextSize(UKURAN_DETIK);
  oled.setCursor(xAwal + lebarJam + JARAK_JAM_DETIK, Y_JAM + tinggiJam - tinggiDtk);
  oled.print(detik);
}

static void gambarProgresDetik(const struct tm& t) {
  const uint8_t lebarBar = OLED_WIDTH - 2 * MARGIN_X;
  const uint8_t lebarIsi = lebarBar - 4;
  const uint8_t terisi   = (t.tm_sec * lebarIsi) / DETIK_MAKS;
  oled.drawRect(MARGIN_X, Y_BAR, lebarBar, TINGGI_BAR, SSD1306_WHITE);
  oled.fillRect(MARGIN_X + 2, Y_BAR + 1, terisi, TINGGI_BAR - 2, SSD1306_WHITE);
}

static void gambarTanggal(const struct tm& t) {
  if (marqueeHasText()) {
    // Teks pesan berjalan di baris bawah tanpa tabrakan dengan elemen mana pun
    marqueeRenderLine(&oled, Y_TANGGAL);
  } else {
    // Tanggal lengkap terpusat rapi dan bersih di baris bawah
    char tgl[24];
    snprintf(tgl, sizeof(tgl), "%02d %s %04d", t.tm_mday, NAMA_BULAN[t.tm_mon], t.tm_year + 1900);
    cetakTengah(tgl, Y_TANGGAL, 1);
  }
}

// ===== Mode Split: Mochi Kompak (kiri) + Jam Digital (kanan) =====
static void layarSplit(const struct tm& t, uint32_t nowMs) {
  // Garis pemisah vertikal di tengah
  oled.drawFastVLine(63, 0, 64, SSD1306_WHITE);

  // --- SISI KIRI: Mochi kompak ---
  MochiType mType = mochiGetType();
  if (mType == MOCHI_AUTO) {
    int jam = t.tm_hour;
    if      (jam >= 6  && jam < 11) mType = MOCHI_CLASSIC;
    else if (jam >= 11 && jam < 18) mType = MOCHI_COOL;
    else if (jam >= 18 && jam < 21) mType = MOCHI_NEKO;
    else                            mType = MOCHI_SLEEPY;
  }

  // Animasi untuk split mode
  uint32_t cycle = nowMs % 1200;
  float phase = (float)cycle / 1200.0f;
  int8_t bounceY = 0, squashX = 0, squashY = 0;
  if (mType != MOCHI_SLEEPY) {
    if (phase < 0.5f) bounceY = -(int8_t)(sin(phase * 2.0f * 3.14159f) * 4.0f);
    else if (phase > 0.85f) { squashX = 1; squashY = -1; }
  } else {
    bounceY = (int8_t)(sin(phase * 6.28318f) * 1.5f);
  }
  static bool blink = false;
  static uint32_t lastBlink = 0;
  if (!blink && nowMs - lastBlink > 3500) { blink = true; lastBlink = nowMs; }
  else if (blink && nowMs - lastBlink > 150) { blink = false; lastBlink = nowMs; }

  int16_t cx = 31, cy = 34 + bounceY, rx = 21 + squashX, ry = 17 + squashY;

  // Bayangan di lantai split (tetap di y=58)
  int16_t sw = (int16_t)(rx * 0.70f - abs(bounceY) * 1.0f);
  if (sw < 4) sw = 4;
  oled.fillRoundRect(cx - sw, 58, sw * 2, 2, 1, SSD1306_WHITE);

  // Telinga Neko sebelum badan
  if (mType == MOCHI_NEKO) {
    oled.fillTriangle(cx - rx + 1, cy - ry + 3, cx - rx + 7, cy - ry - 7, cx - rx + 13, cy - ry + 1, SSD1306_WHITE);
    oled.fillTriangle(cx - rx + 3, cy - ry + 2, cx - rx + 7, cy - ry - 4, cx - rx + 11, cy - ry + 1, SSD1306_BLACK);
    oled.fillTriangle(cx + rx - 13, cy - ry + 1, cx + rx - 7, cy - ry - 7, cx + rx - 1, cy - ry + 3, SSD1306_WHITE);
    oled.fillTriangle(cx + rx - 11, cy - ry + 1, cx + rx - 7, cy - ry - 4, cx + rx - 3, cy - ry + 2, SSD1306_BLACK);
  }
  // Badan putih kompak
  oled.fillRoundRect(cx - rx, cy - ry, rx * 2, ry * 2, 10, SSD1306_WHITE);

  // Mata dan mulut — ukuran pas untuk split
  int16_t eyeLx = cx - (int16_t)(rx * 0.38f);
  int16_t eyeRx = cx + (int16_t)(rx * 0.38f);
  int16_t eyeY  = cy - (int16_t)(ry * 0.1f);
  int16_t mouthY = cy + (int16_t)(ry * 0.45f);

  switch (mType) {
    case MOCHI_CLASSIC:
    default:
      if (blink) {
        oled.drawLine(eyeLx - 3, eyeY, eyeLx + 3, eyeY, SSD1306_BLACK);
        oled.drawLine(eyeRx - 3, eyeY, eyeRx + 3, eyeY, SSD1306_BLACK);
      } else {
        oled.fillCircle(eyeLx, eyeY, 4, SSD1306_BLACK);
        oled.fillCircle(eyeRx, eyeY, 4, SSD1306_BLACK);
        oled.fillCircle(eyeLx + 1, eyeY - 1, 1, SSD1306_WHITE);
        oled.fillCircle(eyeRx + 1, eyeY - 1, 1, SSD1306_WHITE);
      }
      oled.drawPixel(cx - 2, mouthY, SSD1306_BLACK);
      oled.drawPixel(cx,     mouthY + 1, SSD1306_BLACK);
      oled.drawPixel(cx + 2, mouthY, SSD1306_BLACK);
      break;
    case MOCHI_COOL:
      oled.fillRoundRect(eyeLx - 5, eyeY - 3, 10, 7, 2, SSD1306_BLACK);
      oled.fillRoundRect(eyeRx - 5, eyeY - 3, 10, 7, 2, SSD1306_BLACK);
      oled.drawLine(eyeLx + 5, eyeY, eyeRx - 5, eyeY, SSD1306_BLACK);
      oled.drawLine(cx - 3, mouthY + 1, cx + 4, mouthY - 1, SSD1306_BLACK);
      break;
    case MOCHI_SLEEPY:
      oled.drawCircle(eyeLx, eyeY + 1, 3, SSD1306_BLACK);
      oled.fillRect(eyeLx - 4, eyeY - 3, 8, 4, SSD1306_WHITE);
      oled.drawCircle(eyeRx, eyeY + 1, 3, SSD1306_BLACK);
      oled.fillRect(eyeRx - 4, eyeY - 3, 8, 4, SSD1306_WHITE);
      oled.drawCircle(cx, mouthY, 2, SSD1306_BLACK);
      if ((nowMs / 600) % 2 == 0) {
        oled.setTextSize(1); oled.setTextColor(SSD1306_BLACK);
        oled.setCursor(cx + rx - 2, cy - ry); oled.print("z");
      }
      break;
    case MOCHI_NEKO:
      oled.drawCircle(eyeLx, eyeY + 1, 3, SSD1306_BLACK);
      oled.fillRect(eyeLx - 4, eyeY + 1, 8, 4, SSD1306_WHITE);
      oled.drawCircle(eyeRx, eyeY + 1, 3, SSD1306_BLACK);
      oled.fillRect(eyeRx - 4, eyeY + 1, 8, 4, SSD1306_WHITE);
      oled.drawPixel(cx - 2, mouthY - 1, SSD1306_BLACK);
      oled.drawPixel(cx,     mouthY, SSD1306_BLACK);
      oled.drawPixel(cx + 2, mouthY - 1, SSD1306_BLACK);
      break;
  }

  // --- SISI KANAN: Jam digital rapi & terstruktur (x = 64..127) ---
  oled.setTextColor(SSD1306_WHITE);

  // 1. Hari di baris atas (y=3..10): font size 1, terpusat rapi
  const char* hariStr = NAMA_HARI[t.tm_wday];
  int16_t wHari = (int16_t)strlen(hariStr) * 6;
  oled.setTextSize(1);
  oled.setCursor(64 + (64 - wHari) / 2, 3);
  oled.print(hariStr);

  // Garis pemisah horizontal atas (y=13)
  oled.drawFastHLine(64, 13, 64, SSD1306_WHITE);

  // 2. Jam digital besar HH:MM (y=17..32): font size 2, terpusat
  char jamStr[6];
  snprintf(jamStr, sizeof(jamStr), "%02d:%02d", jamTampil(t), t.tm_min);
  oled.setTextSize(2);
  oled.setCursor(66, 17);
  oled.print(jamStr);

  // Garis pemisah horizontal bawah (y=35)
  oled.drawFastHLine(64, 35, 64, SSD1306_WHITE);

  // 3. Tanggal (y=39..46): font size 1, terpusat rapi
  char tglStr[16];
  snprintf(tglStr, sizeof(tglStr), "%02d %s %02d", t.tm_mday, NAMA_BULAN[t.tm_mon], (t.tm_year + 1900) % 100);
  int16_t wTgl = (int16_t)strlen(tglStr) * 6;
  oled.setTextSize(1);
  oled.setCursor(64 + (64 - wTgl) / 2, 39);
  oled.print(tglStr);

  // 4. Suhu & Sumber Sinkron (y=51..58): font size 1, terpusat di baris bawah
  float suhu = timeGetTempC();
  const char* src = timeSource();
  if (strcmp(src, "MANUAL") == 0) src = "MAN";

  char infoStr[16];
  if (suhu > -50.0f) {
    snprintf(infoStr, sizeof(infoStr), "%.1fC %s", suhu, src);
  } else {
    snprintf(infoStr, sizeof(infoStr), "%s", src);
  }
  int16_t wInfo = (int16_t)strlen(infoStr) * 6;
  oled.setCursor(64 + (64 - wInfo) / 2, 51);
  oled.print(infoStr);
}

#include <Preferences.h>

constexpr char DISP_NS[] = "disp_mode";
constexpr char KEY_MODE[] = "mode";

static volatile DisplayMode s_dispMode = DISP_MOCHI;

void displayNextMode() {
  s_dispMode = (DisplayMode)((s_dispMode + 1) % DISP_COUNT);
  Preferences p;
  p.begin(DISP_NS, false);
  p.putUChar(KEY_MODE, (uint8_t)s_dispMode);
  p.end();
  Serial.printf("[DISPLAY] Ganti mode layar: %d\n", s_dispMode);
}

DisplayMode displayGetMode() {
  return (DisplayMode)s_dispMode;
}

void displaySetMode(DisplayMode m) {
  if (m < DISP_COUNT) {
    s_dispMode = m;
    Preferences p;
    p.begin(DISP_NS, false);
    p.putUChar(KEY_MODE, (uint8_t)s_dispMode);
    p.end();
    Serial.printf("[DISPLAY] Set mode layar: %d\n", s_dispMode);
  }
}

void displayBegin() {
  Serial.printf("[I2C] Pin SDA=%d, SCL=%d\n", PIN_SDA, PIN_SCL);
  Serial.printf("[I2C] Status level pin: SDA=%s, SCL=%s\n",
                digitalRead(PIN_SDA) ? "HIGH (3.3V)" : "LOW (0V / Short GND)",
                digitalRead(PIN_SCL) ? "HIGH (3.3V)" : "LOW (0V / Short GND)");
  Serial.println("[I2C] Memindai perangkat di bus I2C (0x01 - 0x7E)...");

  uint8_t jumlahDitemukan = 0;
  bool oledDitemukan = false;
  uint8_t oledAddr = 0;
  bool rtcDitemukan = false;

  for (uint8_t addr = 1; addr < 127; addr++) {
    Wire.beginTransmission(addr);
    uint8_t err = Wire.endTransmission();
    if (err == 0) {
      Serial.printf("[I2C] Perangkat ditemukan di alamat 0x%02X", addr);
      if (addr == 0x3C || addr == 0x3D) {
        Serial.printf(" -> LAYAR OLED SSD1306 (0x%02X)\n", addr);
        oledDitemukan = true;
        oledAddr = addr;
      } else if (addr == 0x68) {
        Serial.println(" -> REAL TIME CLOCK DS3231 (0x68)");
        rtcDitemukan = true;
      } else if (addr == 0x57) {
        Serial.println(" -> EEPROM AT24C32 (Modul DS3231)");
      } else {
        Serial.println();
      }
      jumlahDitemukan++;
    } else if (err != 2 && (addr == 0x3C || addr == 0x68)) {
      // err 2 = NACK (normal jika perangkat tidak ada)
      // err 4/5 = bus error/timeout (indikasi masalah fisik)
      Serial.printf("[I2C] Error pada alamat 0x%02X: kode error %d\n", addr, err);
    }
  }

  if (jumlahDitemukan == 0) {
    Serial.println("[I2C] PERINGATAN: TIDAK ADA perangkat I2C yang terdeteksi!");
    Serial.println("      Periksa pemasangan kabel:");
    Serial.println("      1. VCC modul ke 3.3V atau 5V ESP32");
    Serial.println("      2. GND modul ke GND ESP32");
    Serial.println("      3. SDA modul ke GPIO 21 ESP32");
    Serial.println("      4. SCL modul ke GPIO 22 ESP32");
  } else {
    Serial.printf("[I2C] Total %d perangkat terdeteksi.\n", jumlahDitemukan);
  }

  Serial.printf("[STATUS PERANGKAT] OLED (0x3C/0x3D): %s | DS3231 (0x68): %s\n",
                oledDitemukan ? "TERHUBUNG (OK)" : "TIDAK TERDETEKSI (PUTUS/SALAH PIN)",
                rtcDitemukan ? "TERHUBUNG (OK)" : "TIDAK TERDETEKSI (PUTUS/SALAH PIN)");

  if (!oledDitemukan) {
    Serial.println("[OLED] Inisialisasi dilewati karena modul OLED tidak merespons di bus I2C.");
    oledOk = false;
    return;
  }

  delay(50);
  oledOk = oled.begin(SSD1306_SWITCHCAPVCC, oledAddr);

  if (!oledOk) {
    Serial.println("[OLED] Gagal inisialisasi SSD1306.");
    return;
  }
  Serial.println("[OLED] Berhasil terhubung ke SSD1306!");

  // Baca mode tampilan tersimpan (default DISP_MOCHI)
  Preferences p;
  p.begin(DISP_NS, true);
  s_dispMode = (DisplayMode)(p.getUChar(KEY_MODE, (uint8_t)DISP_MOCHI) % DISP_COUNT);
  p.end();

  mochiInit();

  // Flash putih singkat sebagai konfirmasi fisik layar menyala
  oled.clearDisplay();
  oled.fillScreen(SSD1306_WHITE);
  oled.display();
  delay(80);

  oled.clearDisplay();
  oled.setTextColor(SSD1306_WHITE);
  terapkanPengaturanLayar(false);
  cetakTengah("ESP32", 28, 1);
  oled.display();
}

void displayLoop() {
  if (!oledOk) return;
  if (millis() - terakhirGambar < DISPLAY_REFRESH_MS) return;
  terakhirGambar = millis();

  struct tm t;
  const bool waktuValid = timeLocal(&t);
  terapkanPengaturanLayar(waktuValid && dalamJamMalam(t.tm_hour));
  if (layarMati) return;

  oled.clearDisplay();
  oled.setTextColor(SSD1306_WHITE);

  if (!authIsConfigured()) {
    layarSetup();
  } else if (s_dispMode == DISP_MOCHI) {
    mochiRender(oled, millis());
  } else if (s_dispMode == DISP_SPLIT) {
    if (!waktuValid) {
      layarAturWaktu();
    } else {
      layarSplit(t, millis());
    }
  } else {
    // DISP_CLOCK
    if (!waktuValid) {
      layarAturWaktu();
    } else {
      gambarHeader(t);
      gambarWaktu(t);
      gambarProgresDetik(t);
      gambarTanggal(t);
    }
  }
  oled.display();

  static uint32_t logTerakhir = 0;
  if (millis() - logTerakhir > 5000) {
    logTerakhir = millis();
    Serial.printf("[DISPLAY] Loop aktif - Mode: %d, Valid: %d, IP: %s\n", (int)s_dispMode, waktuValid, wifiIp().c_str());
  }
}
#endif
