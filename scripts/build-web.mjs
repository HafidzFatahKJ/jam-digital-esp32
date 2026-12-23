import { gzipSync } from "node:zlib";
import { readFileSync, writeFileSync, mkdirSync, rmSync } from "node:fs";

const OUT_DIR = "data";
const GZIP_LEVEL = 9;
const MAKS_TOTAL_BYTE = 250 * 1024;
const FILES = [
  ["web/index.html", "index.html"],
  ["web/app.js", "app.js"],
  ["web/dist/app.css", "app.css"],
  ["node_modules/@alpinejs/csp/dist/cdn.min.js", "alpine.min.js"],
];

// Pemeriksaan kepatuhan CSP
const html = readFileSync("web/index.html", "utf8");
const pelanggaran = [
  [/<script(?![^>]*\bsrc=)[^>]*>/i, "ada <script> inline"],
  [/\son[a-z]+\s*=/i,               "ada atribut event inline (onclick dan sejenisnya)"],
  [/\sstyle\s*=/i,                  "ada atribut style inline"],
  [/x-html\s*=/i,                   "ada x-html (celah XSS)"],
  [/https?:\/\//i,                  "ada URL eksternal (aset harus di-host sendiri)"],
];
for (const [pola, pesan] of pelanggaran) {
  if (pola.test(html)) {
    console.error(`GAGAL: index.html ${pesan}`);
    process.exit(1);
  }
}
const js = readFileSync("web/app.js", "utf8");
if (/innerHTML|outerHTML|document\.write|eval\(/.test(js)) {
  console.error("GAGAL: app.js memakai API berbahaya (innerHTML, eval, dan sejenisnya)");
  process.exit(1);
}

rmSync(OUT_DIR, { recursive: true, force: true });
mkdirSync(OUT_DIR, { recursive: true });

let total = 0;
for (const [src, nama] of FILES) {
  const mentah = readFileSync(src);
  const gz = gzipSync(mentah, { level: GZIP_LEVEL });
  writeFileSync(`${OUT_DIR}/${nama}.gz`, gz);
  total += gz.length;
  console.log(`${nama}.gz  ${mentah.length} -> ${gz.length} byte`);
}
console.log(`Total di flash: ${total} byte`);
if (total > MAKS_TOTAL_BYTE) {
  console.error(`GAGAL: total melebihi ${MAKS_TOTAL_BYTE} byte`);
  process.exit(1);
}
console.log("Pemeriksaan CSP lolos.");

