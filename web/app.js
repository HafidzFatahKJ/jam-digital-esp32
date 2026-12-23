const HARI  = ["Minggu", "Senin", "Selasa", "Rabu", "Kamis", "Jumat", "Sabtu"];
const BULAN = ["Januari", "Februari", "Maret", "April", "Mei", "Juni",
               "Juli", "Agustus", "September", "Oktober", "November", "Desember"];

const POLL_MS          = 1000;
const STATUS_TIAP      = 10;   // detik
const PERANGKAT_TIAP   = 5;    // detik, hanya saat tab Perangkat terbuka
const AUTH_TIAP        = 30;   // detik
const MAKS_GAGAL       = 3;
const SCAN_POLL_MS     = 600;
const SCAN_MAKS_POLL   = 12;
const KODE_PANJANG     = 6;
const PASS_ADMIN_MIN   = 10;
const PASS_ADMIN_MAX   = 64;
const PASS_WIFI_MIN    = 8;
const SSID_MAKS        = 32;
const PESAN_MS         = 4000;   // durasi toast notifikasi (ms)

const dua    = (n) => String(n).padStart(2, "0");
const tunggu = (ms) => new Promise((ok) => setTimeout(ok, ms));
const kb     = (b) => `${(b / 1024).toFixed(1)} KB`;

function durasi(detik) {
  const h = Math.floor(detik / 86400);
  const j = Math.floor((detik % 86400) / 3600);
  const m = Math.floor((detik % 3600) / 60);
  const s = detik % 60;
  return (h ? `${h}h ` : "") + `${dua(j)}:${dua(m)}:${dua(s)}`;
}

const TAB = [
  { id: "mochi",     label: "Dasai Mochi" },
  { id: "waktu",     label: "Waktu" },
  { id: "tampilan",  label: "Layar OLED" },
  { id: "wifi",      label: "WiFi & Hotspot" },
  { id: "perangkat", label: "Perangkat" },
  { id: "log",       label: "Log Sistem" },
  { id: "akun",      label: "Keamanan Akun" },
];

const MOCHI_TYPES = [
  { id: 0, nama: "Mochi Klasik", deskripsi: "Mata bulat berkilau & senyum manis." },
  { id: 1, nama: "Neko Mochi",    deskripsi: "Telinga kucing manis, kumis imut (^ ^)." },
  { id: 2, nama: "Cool Mochi",    deskripsi: "Kacamata hitam retro wayfarer & senyum miring." },
  { id: 3, nama: "Sleepy Mochi",  deskripsi: "Mata terpejam santai (u u) dengan partikel Zzz." },
  { id: 4, nama: "Mochi Auto",    deskripsi: "Ekspresi berubah otomatis sesuai waktu hari 🌅→🌙." },
];

document.addEventListener("alpine:init", () => {
  Alpine.data("app", () => ({
    // ---------- state ----------
    clock: { valid: false, zonaNama: "", sumber: "--", format24h: true },
    auth: { configured: true, authenticated: false },
    status: { pengaturan: {}, wifi: "AP", ssid: "", ip: "", rssi: 0, oled: false, rtc: false, sinkronTerakhir: 0 },
    mochi: { type: 0, typeName: "Mochi Klasik", mode: 0 },
    menuBuka: false,
    device: null,
    logItems: [],
    jaringan: [],
    memindai: false,
    csrf: "",
    online: false,
    gagal: 0,
    detik: 0,
    formDiisi: false,
    tab: "mochi",
    pesan: "",
    pesanError: false,
    timerPesan: null,
    otaPass: "",
    otaInfo: "",
    formSetup: { kode: "", password: "", ulang: "" },
    formLogin: { password: "" },
    formAkun: { current: "", baru: "", ulang: "" },
    formAp: { ssid: "JOSJIS", pass: "ganti-password-ini" },
    form: {
      tanggal: "", waktu: "", format24h: true, zona: 0, ntp: "",
      kontras: 207, balik: false, malamAktif: false, malamMulai: 22, malamSelesai: 5, malamAksi: 0,
      ssid: "", pass: "", resetPass: "",
    },
    formMarquee: { text: "", speed: 50 },
    marqueeAktif: "",
    marqueeSpeed: 50,
    oledPreviewAktif: false,
    _oledPreviewTimer: null,

    // ---------- getter untuk template (build CSP: tanpa ekspresi rumit) ----------
    get perluSetup()  { return !this.auth.configured; },
    get perluLogin()  { return this.auth.configured && !this.auth.authenticated; },
    get sudahLogin()  { return this.auth.configured && this.auth.authenticated; },
    get adaPesan()    { return this.pesan !== ""; },
    get kelasPesan() {
      return this.pesanError
        ? "nb-alert nb-alert-error"
        : "nb-alert nb-alert-info";
    },
    get kelasOnline() { return this.online ? "text-emerald-400" : "text-rose-400"; },
    get teksOnline()  { return this.online ? "ONLINE" : "OFFLINE"; },

    get hariTeks()    { return this.clock.valid ? HARI[this.clock.hari] : "WAKTU BELUM DIATUR"; },
    get jamTeks() {
      if (!this.clock.valid) return "--:--:--";
      let h = this.clock.jam;
      let akhiran = "";
      if (!this.clock.format24h) {
        akhiran = h >= 12 ? " PM" : " AM";
        h = h % 12 === 0 ? 12 : h % 12;
      }
      return `${dua(h)}:${dua(this.clock.menit)}:${dua(this.clock.detik)}${akhiran}`;
    },
    get tanggalTeks() {
      if (!this.clock.valid) return this.sudahLogin ? "Atur lewat formulir waktu" : "Masuk sebagai admin";
      return `${this.clock.tanggal} ${BULAN[this.clock.bulan - 1]} ${this.clock.tahun}`;
    },
    get labelSumber() { return "SUMBER: " + this.clock.sumber; },

    get tabAktifLabel() {
      const lbl = {
        mochi: "Dasai Mochi", waktu: "Waktu", tampilan: "Layar OLED",
        wifi: "WiFi & Hotspot", perangkat: "Perangkat", log: "Log Sistem", akun: "Keamanan Akun"
      };
      return lbl[this.tab] || "Menu";
    },
    get daftarTab() {
      return TAB.map((t) => ({ ...t, aktif: t.id === this.tab }));
    },
    get daftarMochi() {
      return MOCHI_TYPES.map((m) => ({ ...m, aktif: m.id === this.mochi.type }));
    },
    get tabMochi()     { return this.tab === "mochi"; },
    get tabWaktu()     { return this.tab === "waktu"; },
    get tabTampilan()  { return this.tab === "tampilan"; },
    get tabWifi()      { return this.tab === "wifi"; },
    get tabPerangkat() { return this.tab === "perangkat"; },
    get tabLog()       { return this.tab === "log"; },
    get tabAkun()      { return this.tab === "akun"; },

    get modeOledMochi() { return this.mochi.mode === 0; },
    get modeOledClock() { return this.mochi.mode === 1; },
    get modeOledSplit() { return this.mochi.mode === 2; },
    get modeLayarTeks() {
      if (this.mochi.mode === 0) return "Dasai Mochi";
      if (this.mochi.mode === 1) return "Jam Digital";
      return "Split Mochi + Jam";
    },

    get tanpaOled()    { return !this.status.oled; },
    get tidakBisaSinkron() { return this.status.wifi !== "STA"; },
    get ketSinkron() {
      if (this.status.wifi !== "STA") return "NTP butuh ESP32 tersambung ke WiFi yang punya internet.";
      if (!this.status.sinkronTerakhir) return "Belum pernah sinkron NTP.";
      return "Sinkron NTP terakhir: " + new Date(this.status.sinkronTerakhir * 1000).toLocaleString("id-ID");
    },
    get wifiTeks() {
      return this.status.wifi === "STA"
        ? `Tersambung ke ${this.status.ssid} (${this.status.rssi} dBm), alamat ${this.status.ip}`
        : `Mode WiFi darurat: ${this.status.ssid}, alamat ${this.status.ip}`;
    },
    get ipTeks()         { return this.status.ip || "192.168.4.1"; },
    get ssidTeks()       { return this.status.ssid || "JOSJIS"; },
    get wifiModeBadge()  { return this.status.wifi === "STA" ? "STA (Internet)" : "AP (Hotspot)"; },
    get oledTeks()       { return this.status.oled ? "Terhubung" : "Tidak Ada"; },
    get rtcTeks()        { return this.status.rtc ? "DS3231 OK" : "Internal"; },
    get chipRingkas()    { return this.device ? `${this.device.chip} (${this.device.cpuMHz} MHz)` : "--"; },
    get heapRingkas()    { return this.device ? kb(this.device.heapBebas) : "--"; },
    get flashRingkas()   { return this.device ? `${kb(this.device.firmware)} / ${kb(this.device.flashTotal)}` : "--"; },
    get uptimeRingkas()  { return this.device ? durasi(this.device.uptimeDetik) : "--"; },
    get logCount()       { return this.logItems.length; },
    get teksPindai()   { return this.memindai ? "Memindai..." : "Pindai jaringan WiFi"; },
    get adaJaringan()  { return this.jaringan.length > 0; },
    get adaOtaPass()   { return this.otaPass !== ""; },

    get barisPerangkat() {
      const d = this.device;
      if (!d) return [];
      return [
        { k: "Firmware", v: d.fw },
        { k: "Chip", v: `${d.chip} rev ${d.rev}, ${d.cores} inti, ${d.cpuMHz} MHz` },
        { k: "Aktif sejak", v: durasi(d.uptimeDetik) },
        { k: "Memori bebas", v: `${kb(d.heapBebas)} (terendah ${kb(d.heapMin)})` },
        { k: "Flash", v: `firmware ${kb(d.firmware)} dari ${kb(d.flashTotal)}` },
        { k: "Penyimpanan web", v: `${kb(d.fsPakai)} dari ${kb(d.fsTotal)}` },
        { k: "MAC", v: d.mac },
        { k: "Sinyal WiFi", v: d.rssi ? `${d.rssi} dBm` : "-" },
        { k: "Alasan restart", v: d.alasanReset },
        { k: "OTA", v: d.otaAktif ? `aktif, ${durasi(d.otaSisaDetik)} lagi` : "mati" },
      ];
    },
    get logTampil() {
      return this.logItems.map((e, i) => ({
        id: i,
        waktu: e.t ? new Date(e.t * 1000).toLocaleTimeString("id-ID") : `+${durasi(e.up)}`,
        msg: e.msg,
      }));
    },
    get footerTeks() {
      return `Firmware ${this.device ? this.device.fw : ""} | OLED: ${this.status.oled ? "ada" : "tidak ada"} | RTC: ${this.status.rtc ? "ada" : "tidak ada"}`;
    },
    get marqueeSpeedLabel() {
      const s = parseInt(this.formMarquee.speed, 10) || 50;
      if (s <= 20) return `${s} ms (Sangat Cepat)`;
      if (s <= 35) return `${s} ms (Cepat)`;
      if (s <= 60) return `${s} ms (Normal)`;
      if (s <= 90) return `${s} ms (Santai)`;
      return `${s} ms (Lambat)`;
    },

    // ---------- inisialisasi dan polling ----------
    init() {
      this.muatAuth();
      this.ambilJam();
      setInterval(() => this.denyut(), POLL_MS);
    },

    async denyut() {
      this.detik++;
      await this.ambilJam();
      if (this.detik % AUTH_TIAP === 0) this.muatAuth();
      if (this.sudahLogin) {
        if (this.detik % STATUS_TIAP === 0) this.muatStatus();
        if (this.tabPerangkat && this.detik % PERANGKAT_TIAP === 0) this.muatPerangkat();
        if (this.tabMochi && this.detik % STATUS_TIAP === 0) this.muatMochi();
      }
    },

    // ---------- klien API ----------
    async api(metode, url, data) {
      const opsi = { method: metode, cache: "no-store", headers: {} };
      if (metode !== "GET") {
        if (this.csrf) opsi.headers["X-CSRF-Token"] = this.csrf;
        opsi.body = new URLSearchParams(data || {});
      }
      let r;
      try {
        r = await fetch(url, opsi);
      } catch (e) {
        return { ok: false, status: 0, data: { pesan: "Gagal menghubungi ESP32" } };
      }
      let j = {};
      try { j = await r.json(); } catch (e) { /* abaikan */ }
      if (r.status === 401 && this.auth.authenticated && url !== "/api/auth/login") {
        this.auth.authenticated = false;
        this.csrf = "";
        this.notif("Sesi berakhir, silakan masuk lagi", true);
      }
      return { ok: r.ok, status: r.status, data: j };
    },

    notif(teks, galat = false) {
      this.pesan = teks;
      this.pesanError = galat;
      clearTimeout(this.timerPesan);
      this.timerPesan = setTimeout(() => { this.pesan = ""; }, PESAN_MS);
    },

    // ---------- data ----------
    async ambilJam() {
      const r = await this.api("GET", "/api/public/clock");
      if (r.ok) {
        this.clock = r.data;
        this.online = true;
        this.gagal = 0;
      } else {
        this.gagal++;
        if (this.gagal >= MAKS_GAGAL) this.online = false;
      }
    },

    async muatAuth() {
      const r = await this.api("GET", "/api/auth/state");
      if (!r.ok) return;
      this.auth = { configured: r.data.configured, authenticated: r.data.authenticated };
      this.csrf = r.data.authenticated ? r.data.csrf : "";
      if (r.data.authenticated && !this.formDiisi) {
        this.muatStatus();
        this.muatMochi();
      }
    },

    async muatStatus() {
      const r = await this.api("GET", "/api/status");
      if (!r.ok) return;
      this.status = r.data;
      if (r.data.apSsid) this.formAp.ssid = r.data.apSsid;
      if (r.data.apPass) this.formAp.pass = r.data.apPass;
      if (!this.formDiisi) {
        const p = r.data.pengaturan;
        this.form.format24h    = p.format24h;
        this.form.zona         = p.zona;
        this.form.ntp          = p.ntp;
        this.form.kontras      = p.kontras;
        this.form.balik        = p.balik;
        this.form.malamAktif   = p.malamAktif;
        this.form.malamMulai   = p.malamMulai;
        this.form.malamSelesai = p.malamSelesai;
        this.form.malamAksi    = p.malamAksi;
        this.formDiisi = true;
      }
    },

    async muatPerangkat() {
      const r = await this.api("GET", "/api/device");
      if (r.ok) this.device = r.data;
    },

    async muatLog() {
      const r = await this.api("GET", "/api/log");
      if (r.ok) this.logItems = r.data.log;
    },

    toggleMenu() {
      this.menuBuka = !this.menuBuka;
    },

    tutupMenu() {
      this.menuBuka = false;
    },

    pilihTab(e) {
      const id = e.currentTarget.dataset.tab;
      if (!id) return;
      this.tab = id;
      this.menuBuka = false;
      if (id === "perangkat") this.muatPerangkat();
      if (id === "log") this.muatLog();
      if (id === "mochi") this.muatMochi();
    },

    // ---------- Dasai Mochi ----------
    async muatMochi() {
      const r = await this.api("GET", "/api/mochi");
      if (r.ok) {
        this.mochi = r.data;
      }
    },

    async pilihMochi(type) {
      const r = await this.api("POST", "/api/mochi", { type });
      this.notif(r.data.pesan || "Karakter Dasai Mochi diperbarui", !r.ok);
      if (r.ok) {
        this.mochi.type = r.data.type;
        this.mochi.typeName = r.data.typeName;
      }
    },

    async toggleModeLayar(mode) {
      const r = await this.api("POST", "/api/mochi", { mode });
      this.notif("Mode layar OLED diperbarui", !r.ok);
      if (r.ok) {
        this.mochi.mode = r.data.mode;
      }
    },

    // ---------- Marquee & Live OLED Preview ----------
    async muatMarquee() {
      const r = await this.api("GET", "/api/marquee");
      if (r.ok) {
        this.marqueeAktif = r.data.text || "";
        this.marqueeSpeed = r.data.speed || 50;
        this.formMarquee.text = this.marqueeAktif;
        this.formMarquee.speed = this.marqueeSpeed;
      }
    },

    async setMarqueeSpeed(val) {
      this.formMarquee.speed = val;
      await this.kirimKecepatan(val);
    },

    async ubahKecepatanSlider() {
      const spd = parseInt(this.formMarquee.speed, 10) || 50;
      await this.kirimKecepatan(spd);
    },

    async kirimKecepatan(spd) {
      const r = await this.api("POST", "/api/marquee", { speed: spd });
      if (r.ok) {
        this.marqueeSpeed = spd;
        this.notif(`Kecepatan teks diubah ke ${spd} ms`);
      }
    },

    async kirimMarquee() {
      const txt = this.formMarquee.text.trim();
      const spd = parseInt(this.formMarquee.speed, 10) || 50;
      const r = await this.api("POST", "/api/marquee", { text: txt, speed: spd });
      this.notif(r.data.pesan || "Pesan disimpan", !r.ok);
      if (r.ok) {
        this.marqueeAktif = txt;
        this.marqueeSpeed = spd;
      }
    },

    async hapusMarquee() {
      const r = await this.api("POST", "/api/marquee", { text: "" });
      this.notif("Teks marquee dihapus", !r.ok);
      if (r.ok) {
        this.marqueeAktif = "";
        this.formMarquee.text = "";
      }
    },

    toggleOledPreview() {
      this.oledPreviewAktif = !this.oledPreviewAktif;
      if (this.oledPreviewAktif) {
        this._fetchOledFrame();
        this._oledPreviewTimer = setInterval(() => this._fetchOledFrame(), 400);
      } else {
        if (this._oledPreviewTimer) {
          clearInterval(this._oledPreviewTimer);
          this._oledPreviewTimer = null;
        }
      }
    },

    async _fetchOledFrame() {
      if (!this.oledPreviewAktif) return;
      try {
        const resp = await fetch("/api/oled/frame", {
          headers: this.csrf ? { "X-CSRF-Token": this.csrf } : {}
        });
        if (!resp.ok) return;
        const buf = await resp.arrayBuffer();
        const canvas = document.getElementById("oled-canvas");
        if (!canvas) return;
        const ctx = canvas.getContext("2d");

        if (!this._offCanvas) {
          this._offCanvas = document.createElement("canvas");
          this._offCanvas.width = 128;
          this._offCanvas.height = 64;
          this._offCtx = this._offCanvas.getContext("2d");
          this._offImg = this._offCtx.createImageData(128, 64);
        }
        const offCanvas = this._offCanvas;
        const offCtx = this._offCtx;
        const img = this._offImg;
        const data = new Uint8Array(buf);

        for (let page = 0; page < 8; page++) {
          for (let col = 0; col < 128; col++) {
            const byte = data[page * 128 + col];
            for (let bit = 0; bit < 8; bit++) {
              const row = page * 8 + bit;
              const on = (byte >> bit) & 1;
              const idx = (row * 128 + col) * 4;
              img.data[idx]     = on ? 0xe0 : 0x0a;
              img.data[idx + 1] = on ? 0xf8 : 0x12;
              img.data[idx + 2] = on ? 0xff : 0x1a;
              img.data[idx + 3] = 255;
            }
          }
        }
        offCtx.putImageData(img, 0, 0);

        ctx.imageSmoothingEnabled = false;
        ctx.clearRect(0, 0, 384, 192);
        ctx.drawImage(offCanvas, 0, 0, 384, 192);
      } catch (e) {}
    },

    // ---------- akun ----------
    async setup() {
      const f = this.formSetup;
      if (f.kode.length !== KODE_PANJANG) return this.notif("Kode aktivasi harus 6 digit", true);
      if (f.password.length < PASS_ADMIN_MIN || f.password.length > PASS_ADMIN_MAX)
        return this.notif("Password harus 10 sampai 64 karakter", true);
      if (f.password !== f.ulang) return this.notif("Konfirmasi password tidak sama", true);

      const r = await this.api("POST", "/api/auth/setup", { kode: f.kode, password: f.password });
      if (!r.ok) return this.notif(r.data.pesan || "Setup gagal", true);
      this.formSetup = { kode: "", password: "", ulang: "" };
      this.csrf = r.data.csrf;
      this.auth = { configured: true, authenticated: true };
      this.notif("Setup selesai");
      this.muatStatus();
    },

    async login() {
      if (!this.formLogin.password) return this.notif("Isi password dulu", true);
      const r = await this.api("POST", "/api/auth/login", { password: this.formLogin.password });
      this.formLogin.password = "";
      if (!r.ok) return this.notif(r.data.pesan || "Login gagal", true);
      this.csrf = r.data.csrf;
      this.auth = { configured: true, authenticated: true };
      this.notif("Login berhasil");
      this.muatStatus();
    },

    async logout() {
      await this.api("POST", "/api/auth/logout", {});
      this.auth.authenticated = false;
      this.csrf = "";
      this.formDiisi = false;
      this.notif("Kamu sudah keluar");
    },

    async ubahPassword() {
      const f = this.formAkun;
      if (f.baru.length < PASS_ADMIN_MIN || f.baru.length > PASS_ADMIN_MAX)
        return this.notif("Password baru harus 10 sampai 64 karakter", true);
      if (f.baru !== f.ulang) return this.notif("Konfirmasi password tidak sama", true);
      const r = await this.api("POST", "/api/auth/password", { current: f.current, new: f.baru });
      this.formAkun = { current: "", baru: "", ulang: "" };
      if (!r.ok) return this.notif(r.data.pesan || "Gagal mengganti password", true);
      this.auth.authenticated = false;
      this.csrf = "";
      this.formDiisi = false;
      this.notif("Password diganti. Silakan masuk lagi");
    },

    // ---------- waktu dan tampilan ----------
    async kirimPengaturan(data) {
      const r = await this.api("POST", "/api/settings", data);
      this.notif(r.data.pesan || "Selesai", !r.ok);
      if (r.ok) this.muatStatus();
    },

    aturManual() {
      if (!this.form.tanggal || !this.form.waktu) return this.notif("Isi tanggal dan jam dulu", true);
      const [y, m, d] = this.form.tanggal.split("-").map(Number);
      const [h, i, s = 0] = this.form.waktu.split(":").map(Number);
      return this.api("POST", "/api/time", { y, m, d, h, i, s })
        .then((r) => this.notif(r.data.pesan || "Selesai", !r.ok));
    },

    aturDariHp() {
      return this.api("POST", "/api/time", { epoch: Math.floor(Date.now() / 1000) })
        .then((r) => this.notif(r.data.pesan || "Selesai", !r.ok));
    },

    simpanWaktu() {
      return this.kirimPengaturan({
        format24h: this.form.format24h ? 1 : 0,
        zona: this.form.zona,
        ntp: this.form.ntp,
      });
    },

    simpanTampilan() {
      return this.kirimPengaturan({
        kontras: this.form.kontras,
        balik: this.form.balik ? 1 : 0,
        malamAktif: this.form.malamAktif ? 1 : 0,
        malamMulai: this.form.malamMulai,
        malamSelesai: this.form.malamSelesai,
        malamAksi: this.form.malamAksi,
      });
    },

    sinkron() {
      return this.api("POST", "/api/sync", {})
        .then((r) => this.notif(r.data.pesan || "Selesai", !r.ok));
    },

    // ---------- WiFi ----------
    async pindai() {
      if (this.memindai) return;
      this.memindai = true;
      this.jaringan = [];

      // 1. Mulai pemindaian baru secara eksplisit (start=1)
      const start = await this.api("POST", "/api/wifi/scan?start=1", {});
      if (!start.ok && start.status !== 200) {
        await this.api("GET", "/api/wifi/scan?start=1");
      }

      await tunggu(400);

      // 2. Lakukan polling hingga scan selesai
      let berhasil = false;
      for (let i = 0; i < SCAN_MAKS_POLL; i++) {
        const r = await this.api("GET", "/api/wifi/scan");
        if (r.ok && r.data.status === "done") {
          const list = r.data.jaringan || [];
          this.jaringan = list.map((n) => ({
            ssid: n.ssid,
            label: `${n.ssid} (${n.rssi} dBm${n.aman ? ", terkunci" : ""})`,
          }));
          berhasil = true;
          this.notif(`Ditemukan ${list.length} jaringan WiFi`);
          break;
        }
        await tunggu(SCAN_POLL_MS);
      }
      this.memindai = false;
      if (!berhasil || !this.jaringan.length) {
        this.notif("Tidak ada jaringan WiFi 2.4 GHz ditemukan", true);
      }
    },

    pilihJaringan(e) {
      const btn = e.currentTarget;
      const ssid = btn.getAttribute("data-ssid") || (btn.dataset ? btn.dataset.ssid : "");
      if (ssid) {
        this.form.ssid = ssid;
        this.notif(`WiFi "${ssid}" dipilih`);
      }
    },

    async simpanWifi() {
      const ssid = this.form.ssid.trim();
      if (!ssid || ssid.length > SSID_MAKS) return this.notif("Nama WiFi tidak valid", true);
      if (this.form.pass.length > 0 && this.form.pass.length < PASS_WIFI_MIN)
        return this.notif("Password WiFi minimal 8 karakter", true);
      const r = await this.api("POST", "/api/wifi", { ssid, pass: this.form.pass });
      this.form.pass = "";
      this.notif(r.data.pesan || "Selesai", !r.ok);
    },

    async lupakanWifi() {
      if (!confirm("Hapus WiFi tersimpan dan restart?")) return;
      const r = await this.api("POST", "/api/wifi/forget", {});
      this.notif(r.data.pesan || "Selesai", !r.ok);
    },

    async simpanAp() {
      const ssid = this.formAp.ssid.trim();
      const pass = this.formAp.pass;
      if (!ssid || ssid.length > SSID_MAKS) return this.notif("Nama Hotspot (SSID) harus 1-32 karakter", true);
      if (pass.length < PASS_WIFI_MIN || pass.length > 63)
        return this.notif("Password Hotspot minimal 8 dan maksimal 63 karakter", true);
      if (!confirm(`Ubah Hotspot ESP32 ke "${ssid}" dan restart?`)) return;
      const r = await this.api("POST", "/api/wifi/ap", { ssid, pass });
      this.notif(r.data.pesan || "Hotspot diperbarui, ESP32 sedang restart...", !r.ok);
    },

    // ---------- perangkat ----------
    async otaAktifkan() {
      const r = await this.api("POST", "/api/ota/enable", {});
      if (!r.ok) return this.notif(r.data.pesan || "Gagal", true);
      this.otaPass = r.data.password;
      this.otaInfo = `Password OTA (berlaku ${Math.round(r.data.detik / 60)} menit, alamat ${r.data.alamat}):`;
      this.muatPerangkat();
    },

    async otaMatikan() {
      const r = await this.api("POST", "/api/ota/disable", {});
      this.otaPass = "";
      this.otaInfo = "";
      this.notif(r.data.pesan || "Selesai", !r.ok);
      this.muatPerangkat();
    },

    async reboot() {
      if (!confirm("Restart ESP32 sekarang?")) return;
      const r = await this.api("POST", "/api/reboot", {});
      this.notif(r.data.pesan || "Selesai", !r.ok);
    },

    async resetPabrik() {
      if (!this.form.resetPass) return this.notif("Isi password admin dulu", true);
      if (!confirm("Semua data akan dihapus. Lanjutkan?")) return;
      const r = await this.api("POST", "/api/factory-reset", { password: this.form.resetPass });
      this.form.resetPass = "";
      if (!r.ok) return this.notif(r.data.pesan || "Gagal", true);
      this.auth = { configured: false, authenticated: false };
      this.csrf = "";
      this.formDiisi = false;
      this.notif("Reset pabrik selesai. ESP32 restart...");
    },
  }));
});

