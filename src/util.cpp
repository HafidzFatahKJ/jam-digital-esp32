#include "util.h"
#include <esp_system.h>

constexpr size_t   RANDOM_MAX_BYTES = 32;
constexpr char     KARAKTER_SANDI[] = "abcdefghjkmnpqrstuvwxyz23456789";

String randomHex(size_t nBytes) {
  uint8_t buf[RANDOM_MAX_BYTES];
  if (nBytes > RANDOM_MAX_BYTES) nBytes = RANDOM_MAX_BYTES;
  esp_fill_random(buf, nBytes);
  String hasil;
  hasil.reserve(nBytes * 2);
  char dua[3];
  for (size_t i = 0; i < nBytes; i++) {
    snprintf(dua, sizeof(dua), "%02x", buf[i]);
    hasil += dua;
  }
  return hasil;
}

String randomPassword(size_t panjang) {
  String hasil;
  hasil.reserve(panjang);
  const size_t n = sizeof(KARAKTER_SANDI) - 1;
  for (size_t i = 0; i < panjang; i++) {
    hasil += KARAKTER_SANDI[esp_random() % n];
  }
  return hasil;
}

bool samaKonstan(const char* a, const char* b) {
  const size_t la = strlen(a);
  const size_t lb = strlen(b);
  if (la != lb) return false;
  uint8_t selisih = 0;
  for (size_t i = 0; i < la; i++) selisih |= (uint8_t)(a[i] ^ b[i]);
  return selisih == 0;
}

