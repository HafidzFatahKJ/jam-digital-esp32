<img src="docs/gambar/kepala.png" width="100%" alt="Jam Digital, jam meja OLED dengan karakter animasi dan panel web">

Jam meja berbasis ESP32 dengan layar OLED, karakter animasi Dasai Mochi, dan panel web untuk mengatur semuanya dari HP atau laptop.

## Tampilan

<table>
  <tr>
    <td width="50%" align="center"><img src="docs/gambar/panel-mochi.png" alt="Dasai Mochi"><br><b>Dasai Mochi</b></td>
    <td width="50%" align="center"><img src="docs/gambar/panel-waktu.png" alt="Waktu"><br><b>Waktu</b></td>
  </tr>
  <tr>
    <td width="50%" align="center"><img src="docs/gambar/panel-tampilan.png" alt="Layar OLED"><br><b>Layar OLED</b></td>
    <td width="50%" align="center"><img src="docs/gambar/panel-perangkat.png" alt="Perangkat"><br><b>Perangkat</b></td>
  </tr>
</table>

> Gambar panel diambil dari mode simulasi dengan data contoh, bukan dari perangkat asli.

## Fitur

- **Waktu:** sinkron lewat NTP, tetap berjalan saat listrik mati berkat RTC DS3231, dan mendukung WIB, WITA, serta WIT.
- **Layar OLED:** tiga mode, yaitu Dasai Mochi, jam penuh, atau keduanya. Ada teks berjalan dan mode malam yang meredupkan layar.
- **Dasai Mochi:** lima ekspresi, diganti dari panel atau dengan menekan singkat tombol BOOT.
- **Panel web:** mengatur waktu, tampilan, WiFi, dan akun, serta melihat isi layar OLED secara langsung.
- **Pembaruan lewat WiFi (OTA):** dinyalakan dari panel hanya saat diperlukan.

## Teknologi

| Bagian | Dipakai |
|---|---|
| Firmware | C++ (Arduino, PlatformIO) |
| Web server | ESPAsyncWebServer, LittleFS |
| Panel web | Alpine.js, Tailwind CSS |

## Perangkat keras

| Komponen | Keterangan |
|---|---|
| ESP32 DevKit V1 | 30 pin |
| OLED 0,96 inci SSD1306 | 128 x 64 piksel, I2C alamat `0x3C` |
| RTC DS3231 | I2C alamat `0x68`, baterai CR2032 |

OLED dan RTC memakai jalur I2C yang sama:

| ESP32 | OLED | RTC |
|---|---|---|
| 3V3 | VCC | VCC |
| GND | GND | GND |
| GPIO 21 | SDA | SDA |
| GPIO 22 | SCL | SCL |

## Memasang ke ESP32

Butuh [PlatformIO](https://platformio.org) dan Node.js.

1. Ganti kata sandi bawaan `ganti-password-ini` di `include/config.h` (hotspot) dan `src/security.cpp` (admin).
2. Bangun panel web, lalu unggah:

```sh
npm install
npm run build:web
pio run -t uploadfs
pio run -t upload
```

3. Sambungkan HP ke hotspot jam, buka `http://192.168.4.1`, lalu masuk sebagai admin.

Pilihan rakitan ada di `platformio.ini`: `esp32_only` (tanpa layar dan RTC), `esp32_oled`, dan `esp32_full`.

## Mencoba panel tanpa perangkat

```sh
npm install
npm run build:web
node scripts/simulasi.mjs
```

Buka `http://localhost:8080`. Data waktu dan status di mode ini hanya contoh.

## Keamanan

- Kata sandi admin disimpan sebagai hash PBKDF2-HMAC-SHA256 dengan salt acak.
- Sesi memakai cookie `HttpOnly` dan token CSRF, dengan pembatasan percobaan masuk.
- Panel memakai Content Security Policy tanpa skrip inline.

Keterbatasan: panel memakai HTTP, jadi gunakan hanya di jaringan yang dipercaya. Kata sandi admin juga kembali ke nilai di `src/security.cpp` setiap kali perangkat menyala ulang.

## Struktur

```
include/config.h   pin, jaringan, dan nilai bawaan
src/               firmware C++ (waktu, layar, WiFi, web server, keamanan)
web/               sumber panel (Alpine.js, Tailwind CSS)
scripts/           build panel dan simulasi
```

## Tentang

Dibuat oleh Hafidz Fatah Kamaluddin Jabbar untuk UTS Organisasi dan Arsitektur Komputer, semester 3.
