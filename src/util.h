#pragma once
#include <Arduino.h>

String randomHex(size_t nBytes);                 // token acak, hasil 2 x nBytes karakter hex
String randomPassword(size_t panjang);           // karakter yang mudah dibaca (tanpa 0/O/1/l/i)
bool   samaKonstan(const char* a, const char* b);   // perbandingan waktu-konstan

