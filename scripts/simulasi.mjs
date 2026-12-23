// Menjalankan panel web tanpa ESP32: node scripts/simulasi.mjs, lalu buka http://localhost:8080
// Semua data di sini contoh. Perubahan dari panel hanya disimpan selama server berjalan.
import { createServer } from "node:http";
import { readFileSync, existsSync } from "node:fs";

const PORT = Number(process.env.PORT || 8080);
const JENIS = { html: "text/html; charset=utf-8", js: "text/javascript", css: "text/css" };
const NAMA_MOCHI = ["Mochi Klasik", "Neko Mochi", "Cool Mochi", "Sleepy Mochi", "Mochi Auto"];
const mochi = { type: 1, mode: 2 };
const marquee = { text: "Selamat datang", speed: 50 };
const pengaturan = { format24h: true, zona: 0, ntp: "id.pool.ntp.org", kontras: 207, balik: false,
  malamAktif: true, malamMulai: 22, malamSelesai: 5, malamAksi: 0 };

function jam() {
  const w = new Date();
  return { valid: true, zonaNama: "WIB", sumber: "NTP", format24h: pengaturan.format24h, hari: w.getDay(),
    tanggal: w.getDate(), bulan: w.getMonth() + 1, tahun: w.getFullYear(),
    jam: w.getHours(), menit: w.getMinutes(), detik: w.getSeconds() };
}

const API = {
  "/api/public/clock": jam,
  "/api/auth/state": () => ({ configured: true, authenticated: true, csrf: "simulasi" }),
  "/api/status": () => ({ pengaturan, wifi: "STA", ssid: "WiFi-Contoh", ip: "192.168.1.50", rssi: -52,
    oled: true, rtc: true, sinkronTerakhir: Math.floor(Date.now() / 1000) - 600, apSsid: "JAM-DIGITAL", apPass: "" }),
  "/api/device": () => ({ chip: "ESP32-D0WD-V3", cpuMHz: 240, firmware: 1048576, flashTotal: 4194304,
    fw: "simulasi", rev: 3, cores: 2, heapBebas: 182000, heapMin: 164000, fsPakai: 57344, fsTotal: 131072,
    mac: "00:00:00:00:00:00", rssi: -52, alasanReset: "Daya dinyalakan", otaAktif: false, uptimeDetik: Math.floor(process.uptime()) + 7200 }),
  "/api/log": () => ({ log: [] }),
  "/api/mochi": (d) => {
    if (d.has("type")) mochi.type = Number(d.get("type"));
    if (d.has("mode")) mochi.mode = Number(d.get("mode"));
    return { ...mochi, typeName: NAMA_MOCHI[mochi.type] };
  },
  "/api/marquee": (d) => {
    if (d.has("text")) marquee.text = d.get("text");
    if (d.has("speed")) marquee.speed = Number(d.get("speed"));
    return marquee;
  },
};

createServer(async (req, res) => {
  const jalur = new URL(req.url, "http://localhost").pathname;
  let isi = "";
  for await (const potong of req) isi += potong;
  if (API[jalur]) {
    res.writeHead(200, { "Content-Type": "application/json" });
    return res.end(JSON.stringify(API[jalur](new URLSearchParams(isi))));
  }
  const nama = jalur === "/" ? "index.html" : jalur.slice(1);
  const berkas = `data/${nama}.gz`;
  if (/^[\w.]+$/.test(nama) && existsSync(berkas)) {
    res.writeHead(200, { "Content-Type": JENIS[nama.split(".").pop()] || "text/plain", "Content-Encoding": "gzip" });
    return res.end(readFileSync(berkas));
  }
  res.writeHead(404, { "Content-Type": "application/json" });
  res.end(JSON.stringify({ pesan: "Tidak tersedia di simulasi" }));
}).listen(PORT, "127.0.0.1", () => console.log(`Simulasi panel: http://localhost:${PORT}`));
