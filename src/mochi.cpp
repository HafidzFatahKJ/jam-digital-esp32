#include "mochi.h"
#include "timekeeper.h"
#include "marquee.h"
#include <Preferences.h>
#include <Arduino.h>

constexpr char MOCHI_NS[] = "mochi";
constexpr char KEY_TYPE[] = "type";

static volatile MochiType s_type = MOCHI_CLASSIC;
static uint32_t           s_lastBlink  = 0;
static bool               s_isBlinking = false;

void mochiInit() {
  Preferences p;
  p.begin(MOCHI_NS, false);
  s_type = (MochiType)(p.getUChar(KEY_TYPE, (uint8_t)MOCHI_CLASSIC) % MOCHI_COUNT);
  p.end();
  s_lastBlink = millis();
}

void mochiSetType(MochiType t) {
  if (t < MOCHI_COUNT) {
    s_type = t;
    Preferences p;
    p.begin(MOCHI_NS, false);
    p.putUChar(KEY_TYPE, (uint8_t)s_type);
    p.end();
  }
}

MochiType mochiGetType() {
  return (MochiType)s_type;
}

void mochiNextType() {
  mochiSetType((MochiType)((s_type + 1) % MOCHI_COUNT));
}

const char* mochiGetTypeName(MochiType t) {
  switch (t) {
    case MOCHI_CLASSIC: return "Mochi Klasik";
    case MOCHI_NEKO:    return "Neko Mochi";
    case MOCHI_COOL:    return "Cool Mochi";
    case MOCHI_SLEEPY:  return "Sleepy Mochi";
    case MOCHI_AUTO:    return "Mochi Auto";
    default:            return "Mochi";
  }
}

// Fungsi render internal — ekspresi tertentu pada posisi yang diberikan
static void renderEkspresi(Adafruit_SSD1306& display, MochiType ekspresi,
                           int16_t cx, int16_t cy, int16_t rx, int16_t ry,
                           int8_t bounceY, bool isBlinking, uint32_t nowMs) {

  // Bayangan di lantai: tetap di y=59, mengecil dinamis saat melompat
  int16_t floorY = 59;
  int16_t shadowW = (int16_t)(rx * 0.70f - abs(bounceY) * 1.5f);
  if (shadowW < 6) shadowW = 6;
  display.fillRoundRect(cx - shadowW, floorY, shadowW * 2, 2, 1, SSD1306_WHITE);

  // Telinga kucing Neko (di luar badan, digambar sebelum badan)
  if (ekspresi == MOCHI_NEKO) {
    display.fillTriangle(cx - rx + 2, cy - ry + 4, cx - rx + 10, cy - ry - 10, cx - rx + 18, cy - ry + 2, SSD1306_WHITE);
    display.fillTriangle(cx - rx + 4, cy - ry + 3, cx - rx + 10, cy - ry - 6, cx - rx + 16, cy - ry + 2, SSD1306_BLACK);
    display.fillTriangle(cx + rx - 18, cy - ry + 2, cx + rx - 10, cy - ry - 10, cx + rx - 2, cy - ry + 4, SSD1306_WHITE);
    display.fillTriangle(cx + rx - 16, cy - ry + 2, cx + rx - 10, cy - ry - 6, cx + rx - 4, cy - ry + 3, SSD1306_BLACK);
  }

  // Badan penuh — putih bulat bersih, TANPA outline luar
  display.fillRoundRect(cx - rx, cy - ry, rx * 2, ry * 2, 12, SSD1306_WHITE);

  // ===== EKSPRESI WAJAH (digambar dengan warna HITAM di atas badan putih) =====
  int16_t eyeLx = cx - (int16_t)(rx * 0.35f);
  int16_t eyeRx = cx + (int16_t)(rx * 0.35f);
  int16_t eyeY  = cy - (int16_t)(ry * 0.12f);

  switch (ekspresi) {

    case MOCHI_CLASSIC:
    default: {
      if (isBlinking) {
        // Mata tertutup - garis melengkung hitam
        display.drawLine(eyeLx - 5, eyeY, eyeLx + 5, eyeY, SSD1306_BLACK);
        display.drawLine(eyeRx - 5, eyeY, eyeRx + 5, eyeY, SSD1306_BLACK);
      } else {
        // Mata bulat hitam besar dengan kilau putih kecil
        display.fillCircle(eyeLx, eyeY, 6, SSD1306_BLACK);
        display.fillCircle(eyeRx, eyeY, 6, SSD1306_BLACK);
        // Kilau pupil putih di dalam
        display.fillCircle(eyeLx + 2, eyeY - 2, 2, SSD1306_WHITE);
        display.fillCircle(eyeRx + 2, eyeY - 2, 2, SSD1306_WHITE);
        display.drawPixel(eyeLx - 2, eyeY + 2, SSD1306_WHITE);
        display.drawPixel(eyeRx - 2, eyeY + 2, SSD1306_WHITE);
      }
      // Pipi blush (3 titik per sisi)
      int16_t blushY = eyeY + 8;
      display.drawPixel(eyeLx - 7, blushY,     SSD1306_BLACK);
      display.drawPixel(eyeLx - 6, blushY + 1, SSD1306_BLACK);
      display.drawPixel(eyeLx - 8, blushY + 1, SSD1306_BLACK);
      display.drawPixel(eyeRx + 7, blushY,     SSD1306_BLACK);
      display.drawPixel(eyeRx + 6, blushY + 1, SSD1306_BLACK);
      display.drawPixel(eyeRx + 8, blushY + 1, SSD1306_BLACK);
      // Mulut senyum hitam
      int16_t mouthY = cy + (int16_t)(ry * 0.42f);
      if (bounceY < -3) {
        display.fillCircle(cx, mouthY, 3, SSD1306_BLACK); // mulut buka 'O' saat melompat
      } else {
        display.drawPixel(cx - 3, mouthY - 1, SSD1306_BLACK);
        display.drawPixel(cx - 2, mouthY,     SSD1306_BLACK);
        display.drawPixel(cx,     mouthY + 1, SSD1306_BLACK);
        display.drawPixel(cx + 2, mouthY,     SSD1306_BLACK);
        display.drawPixel(cx + 3, mouthY - 1, SSD1306_BLACK);
      }
      break;
    }

    case MOCHI_COOL: {
      // Kacamata hitam besar — dua kotak hitam + bridge
      display.fillRoundRect(eyeLx - 8, eyeY - 5, 16, 10, 3, SSD1306_BLACK);
      display.fillRoundRect(eyeRx - 8, eyeY - 5, 16, 10, 3, SSD1306_BLACK);
      display.drawLine(eyeLx + 8, eyeY - 1, eyeRx - 8, eyeY - 1, SSD1306_BLACK); // bridge
      // Kilau lensa
      display.drawPixel(eyeLx - 5, eyeY - 3, SSD1306_WHITE);
      display.drawPixel(eyeRx - 5, eyeY - 3, SSD1306_WHITE);
      // Senyum miring keren
      int16_t mouthY = cy + (int16_t)(ry * 0.42f);
      display.drawLine(cx - 4, mouthY + 1, cx + 5, mouthY - 1, SSD1306_BLACK);
      break;
    }

    case MOCHI_SLEEPY: {
      // Mata tertutup - arc lengkung bawah (tidur)
      display.drawCircle(eyeLx, eyeY + 1, 5, SSD1306_BLACK);
      display.fillRect(eyeLx - 6, eyeY - 5, 12, 5, SSD1306_WHITE); // hapus setengah atas → efek mata tidur
      display.drawCircle(eyeRx, eyeY + 1, 5, SSD1306_BLACK);
      display.fillRect(eyeRx - 6, eyeY - 5, 12, 5, SSD1306_WHITE);
      // Pipi blush tidur
      display.drawPixel(eyeLx - 7, eyeY + 7, SSD1306_BLACK);
      display.drawPixel(eyeRx + 7, eyeY + 7, SSD1306_BLACK);
      // Mulut kecil 'o'
      int16_t mouthY = cy + (int16_t)(ry * 0.42f);
      display.drawCircle(cx, mouthY, 2, SSD1306_BLACK);
      // Partikel Zzz melayang
      uint8_t zFrame = (nowMs / 500) % 3;
      display.setTextSize(1);
      display.setTextColor(SSD1306_BLACK);
      if (zFrame >= 0) { display.setCursor(cx + rx - 4, cy - ry + 2);  display.print("z"); }
      if (zFrame >= 1) { display.setCursor(cx + rx + 4, cy - ry - 4);  display.print("z"); }
      if (zFrame >= 2) { display.setCursor(cx + rx + 12, cy - ry - 10); display.print("Z"); }
      break;
    }

    case MOCHI_NEKO: {
      // Mata melengkung kucing (^ ^)
      if (isBlinking) {
        display.drawLine(eyeLx - 5, eyeY, eyeLx + 5, eyeY, SSD1306_BLACK);
        display.drawLine(eyeRx - 5, eyeY, eyeRx + 5, eyeY, SSD1306_BLACK);
      } else {
        display.drawCircle(eyeLx, eyeY + 2, 5, SSD1306_BLACK);
        display.fillRect(eyeLx - 6, eyeY + 2, 12, 6, SSD1306_WHITE); // hapus setengah bawah → ^ shape
        display.drawCircle(eyeRx, eyeY + 2, 5, SSD1306_BLACK);
        display.fillRect(eyeRx - 6, eyeY + 2, 12, 6, SSD1306_WHITE);
      }
      // Kumis kucing (4 garis per sisi)
      display.drawLine(eyeLx - 6, eyeY + 4, eyeLx - 12, eyeY + 3, SSD1306_BLACK);
      display.drawLine(eyeLx - 6, eyeY + 7, eyeLx - 12, eyeY + 8, SSD1306_BLACK);
      display.drawLine(eyeRx + 6, eyeY + 4, eyeRx + 12, eyeY + 3, SSD1306_BLACK);
      display.drawLine(eyeRx + 6, eyeY + 7, eyeRx + 12, eyeY + 8, SSD1306_BLACK);
      // Mulut 'w' kucing
      int16_t mouthY = cy + (int16_t)(ry * 0.42f);
      display.drawPixel(cx - 4, mouthY - 1, SSD1306_BLACK);
      display.drawPixel(cx - 3, mouthY,     SSD1306_BLACK);
      display.drawPixel(cx - 2, mouthY - 1, SSD1306_BLACK);
      display.drawPixel(cx - 1, mouthY - 2, SSD1306_BLACK);
      display.drawPixel(cx,     mouthY - 1, SSD1306_BLACK);
      display.drawPixel(cx + 1, mouthY,     SSD1306_BLACK);
      display.drawPixel(cx + 2, mouthY - 1, SSD1306_BLACK);
      break;
    }
  }
}

void mochiRender(Adafruit_SSD1306& display, uint32_t nowMs) {
  struct tm t;
  const bool adaWaktu = timeLocal(&t);

  // 1. Indikator di Baris Atas: Suhu di pojok kiri atas & Jam di pojok kanan atas
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);
  float suhu = timeGetTempC();
  if (suhu > -50.0f) {
    char suhuStr[10];
    snprintf(suhuStr, sizeof(suhuStr), "%.1fC", suhu);
    display.setCursor(2, 2);
    display.print(suhuStr);
  }

  if (adaWaktu) {
    char jamStr[10];
    snprintf(jamStr, sizeof(jamStr), "%02d:%02d", t.tm_hour, t.tm_min);
    display.setCursor(96, 2);
    display.print(jamStr);
  }

  // Tentukan ekspresi yang aktif (bisa auto berdasarkan jam)
  MochiType ekspresi = (MochiType)s_type;
  if (ekspresi == MOCHI_AUTO) {
    if (adaWaktu) {
      int jam = t.tm_hour;
      if (jam >= 6  && jam < 11) ekspresi = MOCHI_CLASSIC;
      else if (jam >= 11 && jam < 18) ekspresi = MOCHI_COOL;
      else if (jam >= 18 && jam < 21) ekspresi = MOCHI_NEKO;
      else                            ekspresi = MOCHI_SLEEPY;
    } else {
      ekspresi = MOCHI_CLASSIC;
    }
  }

  // 2. KALKULASI ANIMASI BOUNCING & SQUASH
  uint32_t cycle = nowMs % 1200;
  float phase = (float)cycle / 1200.0f;

  int8_t bounceY = 0;
  int8_t squashX = 0;
  int8_t squashY = 0;

  if (ekspresi != MOCHI_SLEEPY) {
    if (phase < 0.5f) {
      float jumpPhase = phase * 2.0f;
      bounceY = -(int8_t)(sin(jumpPhase * 3.14159f) * 6.0f);
    } else if (phase > 0.85f) {
      squashX = 2;
      squashY = -2;
    }
  } else {
    bounceY = (int8_t)(sin(phase * 6.28318f) * 2.0f); // nafas pelan
  }

  // Animasi kedipan mata setiap 3.5 detik
  if (!s_isBlinking && (nowMs - s_lastBlink > 3500)) {
    s_isBlinking = true;
    s_lastBlink = nowMs;
  } else if (s_isBlinking && (nowMs - s_lastBlink > 150)) {
    s_isBlinking = false;
    s_lastBlink = nowMs;
  }

  // Posisi tengah Dasai Mochi (simetris di cx=64)
  int16_t cx = 64;
  int16_t cy = 34 + bounceY;
  int16_t rx = 27 + squashX;
  int16_t ry = 21 + squashY;

  renderEkspresi(display, ekspresi, cx, cy, rx, ry, bounceY, s_isBlinking, nowMs);
}
