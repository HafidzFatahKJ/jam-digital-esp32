#include "marquee.h"
#include <Adafruit_SSD1306.h>
#include <Preferences.h>

constexpr uint8_t  MARQUEE_MAX_LEN     = 80;
constexpr uint16_t MARQUEE_DEFAULT_SPD = 50;   // ms per 1 pixel geser (default normal)
constexpr uint16_t MARQUEE_MIN_SPD     = 10;   // sangat cepat (10ms)
constexpr uint16_t MARQUEE_MAX_SPD     = 200;  // sangat lambat (200ms)

static String   s_text     = "";
static uint16_t s_speedMs  = MARQUEE_DEFAULT_SPD;
static uint32_t s_offset   = 0;
static uint32_t s_lastMove = 0;

constexpr char MARQUEE_NS[]   = "marquee";
constexpr char KEY_MQ_TEXT[]  = "text";
constexpr char KEY_MQ_SPEED[] = "speed";

void marqueeInit() {
  Preferences p;
  p.begin(MARQUEE_NS, true);
  s_text    = p.getString(KEY_MQ_TEXT, "");
  s_speedMs = p.getUShort(KEY_MQ_SPEED, MARQUEE_DEFAULT_SPD);
  p.end();

  if (s_speedMs < MARQUEE_MIN_SPD || s_speedMs > MARQUEE_MAX_SPD) {
    s_speedMs = MARQUEE_DEFAULT_SPD;
  }
  s_offset = 0;
  s_lastMove = millis();
}

void marqueeSetText(const String& txt) {
  s_text   = txt.substring(0, MARQUEE_MAX_LEN);
  s_offset = 0;
  s_lastMove = millis();

  Preferences p;
  p.begin(MARQUEE_NS, false);
  p.putString(KEY_MQ_TEXT, s_text);
  p.end();
}

String marqueeGetText() {
  return s_text;
}

void marqueeSetSpeed(uint16_t speedMs) {
  if (speedMs < MARQUEE_MIN_SPD) speedMs = MARQUEE_MIN_SPD;
  if (speedMs > MARQUEE_MAX_SPD) speedMs = MARQUEE_MAX_SPD;
  s_speedMs = speedMs;

  Preferences p;
  p.begin(MARQUEE_NS, false);
  p.putUShort(KEY_MQ_SPEED, s_speedMs);
  p.end();
}

uint16_t marqueeGetSpeed() {
  return s_speedMs;
}

bool marqueeHasText() {
  return s_text.length() > 0;
}

void marqueeRenderLine(void* dp, uint8_t y) {
  if (s_text.length() == 0) return;
  Adafruit_SSD1306* d = (Adafruit_SSD1306*)dp;

  uint32_t now = millis();
  if (s_lastMove == 0) s_lastMove = now;
  uint32_t elapsed = now - s_lastMove;
  if (elapsed >= s_speedMs) {
    uint32_t steps = elapsed / s_speedMs;
    s_offset += steps;
    s_lastMove += steps * s_speedMs;
    uint32_t totalWidth = (uint32_t)s_text.length() * 6 + 128;
    if (s_offset >= totalWidth) s_offset %= totalWidth;
  }

  d->setTextSize(1);
  d->setTextColor(SSD1306_WHITE);
  d->setTextWrap(false);   // cegah teks wrap ke pojok kiri saat selesai satu putaran
  int16_t x = (int16_t)128 - (int32_t)s_offset;
  d->setCursor(x, y);
  d->print(s_text);
  d->setTextWrap(true);    // kembalikan default agar teks lain tidak terpengaruh
}

// Overload untuk area terbatas (mode split): teks berjalan dalam area xStart..(xStart+lebar-1)
// Menggunakan offset terpisah agar independen dari marqueeRenderLine penuh
void marqueeRenderLine(void* dp, uint8_t y, uint8_t xStart, uint8_t lebar) {
  if (s_text.length() == 0) return;
  Adafruit_SSD1306* d = (Adafruit_SSD1306*)dp;

  uint32_t now = millis();
  if (s_lastMove == 0) s_lastMove = now;
  uint32_t elapsed = now - s_lastMove;
  if (elapsed >= s_speedMs) {
    uint32_t steps = elapsed / s_speedMs;
    s_offset += steps;
    s_lastMove += steps * s_speedMs;
    uint32_t totalWidth = (uint32_t)s_text.length() * 6 + lebar;
    if (s_offset >= totalWidth) s_offset %= totalWidth;
  }

  d->setTextSize(1);
  d->setTextColor(SSD1306_WHITE);
  d->setTextWrap(false);   // cegah wrap ke pojok kiri
  // x dimulai dari xStart, bergerak dari kanan ke kiri dalam area lebar
  int16_t x = xStart + (int16_t)lebar - (int32_t)s_offset;
  d->setCursor(x, y);
  d->print(s_text);
  d->setTextWrap(true);
}


