// Genere le fond d'exemple « Vallée en relief » : une image procedurale en plans successifs et sa carte de
// profondeur exacte (clair = proche). node tools/gen-depth-demo.js <dossier de sortie>
const fs = require('fs');
const path = require('path');
const zlib = require('zlib');

const W = 1600, H = 900;
const out = process.argv[2] || 'assets/images/vallee';

// --- PNG (RGB 8 bits ou gris 16 bits) -------------------------------------------------------------
const crcTable = new Int32Array(256).map((_, n) => { let c = n; for (let k = 0; k < 8; k++) c = c & 1 ? 0xedb88320 ^ (c >>> 1) : c >>> 1; return c; });
const crc32 = b => { let c = -1; for (const x of b) c = crcTable[(c ^ x) & 0xff] ^ (c >>> 8); return (c ^ -1) >>> 0; };
function chunk(type, data) {
  const len = Buffer.alloc(4); len.writeUInt32BE(data.length);
  const td = Buffer.concat([Buffer.from(type, 'ascii'), data]);
  const crc = Buffer.alloc(4); crc.writeUInt32BE(crc32(td));
  return Buffer.concat([len, td, crc]);
}
function png(width, height, channels, bytesPerSample, rows) {
  const ihdr = Buffer.alloc(13);
  ihdr.writeUInt32BE(width, 0); ihdr.writeUInt32BE(height, 4);
  ihdr[8] = bytesPerSample * 8; ihdr[9] = channels === 3 ? 2 : 0; ihdr[10] = ihdr[11] = ihdr[12] = 0;
  const stride = width * channels * bytesPerSample;
  const raw = Buffer.alloc((stride + 1) * height);
  for (let y = 0; y < height; y++) { raw[y * (stride + 1)] = 0; rows(y, raw, y * (stride + 1) + 1); }
  return Buffer.concat([Buffer.from([0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a]), chunk('IHDR', ihdr),
    chunk('IDAT', zlib.deflateSync(raw, { level: 9 })), chunk('IEND', Buffer.alloc(0))]);
}

// --- Scene --------------------------------------------------------------------------------------------
const hash = (x, y) => { const s = Math.sin(x * 127.1 + y * 311.7) * 43758.5453; return s - Math.floor(s); };
function noise1(x) { const i = Math.floor(x), f = x - i, u = f * f * (3 - 2 * f); return hash(i, 0) * (1 - u) + hash(i + 1, 0) * u; }
const fbm = (x, oct) => { let v = 0, a = 0.5; for (let o = 0; o < oct; o++) { v += a * noise1(x); x *= 2.03; a *= 0.5; } return v; };
const mix = (a, b, t) => a.map((v, i) => v + (b[i] - v) * t);
const clamp = (v, a = 0, b = 1) => Math.min(b, Math.max(a, v));

// Plans du fond vers l'avant : ligne d'horizon (fraction de la hauteur depuis le haut), couleur, profondeur.
const layers = [
  { top: x => 0.42 - 0.16 * fbm(x * 3.0 + 1.7, 6), color: [0.36, 0.33, 0.52], depth: 0.10, haze: 0.62 },   // montagnes lointaines
  { top: x => 0.52 - 0.12 * fbm(x * 4.5 + 9.1, 6), color: [0.26, 0.25, 0.42], depth: 0.28, haze: 0.42 },   // chaine intermediaire
  { top: x => 0.63 - 0.08 * fbm(x * 6.0 + 3.3, 5), color: [0.18, 0.24, 0.30], depth: 0.50, haze: 0.22 },   // collines
  { top: x => 0.76 - 0.06 * fbm(x * 9.0 + 5.5, 5), color: [0.11, 0.17, 0.17], depth: 0.72, haze: 0.08 },   // prairie
  { top: x => 0.86 - 0.05 * fbm(x * 5.0 + 2.2, 4) - 0.18 * Math.max(0, 1 - Math.abs(x - 0.18) / 0.16) ** 1.5, color: [0.06, 0.08, 0.09], depth: 0.92, haze: 0.0 },  // rochers au premier plan
];
const sky = (v) => mix([0.98, 0.62, 0.42], [0.20, 0.18, 0.40], clamp(1 - v / 0.62) ** 0.8);
const sun = [0.62, 0.36];

// Arbres sur la prairie et les collines : silhouettes triangulaires (profondeur du plan qui les porte).
const trees = [];
for (let i = 0; i < 70; i++) {
  const layer = i < 45 ? 2 : 3;
  const x = hash(i, 7);
  const base = layers[layer].top(x);
  const size = (layer === 2 ? 0.035 : 0.06) * (0.6 + 0.6 * hash(i, 3));
  trees.push({ x, base: base + size * 0.15, h: size, w: size * 0.32, layer });
}
function treeHit(x, y) {
  let best = -1;
  for (const t of trees) {
    if (y > t.base || y < t.base - t.h) continue;
    const k = (t.base - y) / t.h;  // 0 en bas, 1 au sommet
    const half = t.w * (1 - k) * (H / W);
    if (Math.abs(x - t.x) < half && t.layer > best) best = t.layer;
  }
  return best;
}

const rgb = Buffer.alloc(W * H * 3);
const depth = new Uint16Array(W * H);
for (let py = 0; py < H; py++) {
  const v = py / H;
  for (let px = 0; px < W; px++) {
    const u = px / W;
    let c = sky(v);
    // Soleil et halo.
    const ds = Math.hypot((u - sun[0]) * W / H, v - sun[1]);
    c = mix(c, [1.0, 0.86, 0.62], clamp(0.5 * Math.exp(-ds * 6)));
    if (ds < 0.055) c = mix(c, [1.0, 0.95, 0.82], clamp((0.055 - ds) / 0.006));
    let z = 0.0;
    let front = -1;  // plan le plus proche qui couvre ce pixel
    for (let li = 0; li < layers.length; li++) {
      const L = layers[li];
      const top = L.top(u);
      if (v >= top) {
        front = li;
        // Relief du plan : plus sombre en bas, bord eclaire cote soleil, brume vers l'horizon.
        const inside = clamp((v - top) / 0.25);
        let col = mix(L.color, L.color.map(x => x * 0.6), inside);
        const rim = Math.exp(-(v - top) * H / 6) * clamp(1 - Math.abs(u - sun[0]) * 1.4);
        col = mix(col, [0.95, 0.62, 0.45], 0.45 * rim * (1 - L.haze));
        col = mix(col, sky(top), L.haze);
        const grain = (hash(px, py) - 0.5) * 0.025;
        c = col.map(x => x + grain);
        // Profondeur : plan de base, un peu plus proche vers le bas du plan (sol qui avance).
        z = L.depth + (li + 1 < layers.length ? (layers[li + 1].depth - L.depth) * 0.6 * inside : 0.08 * inside);
      }
    }
    const t = treeHit(u, v);
    if (t >= 0 && front <= t) {  // un arbre est cache par les plans situes devant le sien
      const L = layers[t];
      c = mix(L.color.map(x => x * 0.55), sky(layers[t].top(u)), L.haze * 0.8);
      z = Math.max(z, L.depth + 0.05);
    }
    const o = (py * W + px) * 3;
    rgb[o] = Math.round(clamp(c[0]) * 255); rgb[o + 1] = Math.round(clamp(c[1]) * 255); rgb[o + 2] = Math.round(clamp(c[2]) * 255);
    depth[py * W + px] = Math.round(clamp(z) * 65535);
  }
}

fs.mkdirSync(out, { recursive: true });
fs.writeFileSync(path.join(out, 'vallee.png'), png(W, H, 3, 1, (y, buf, o) => rgb.copy(buf, o, y * W * 3, (y + 1) * W * 3)));
fs.writeFileSync(path.join(out, 'vallee_depth.png'), png(W, H, 1, 2, (y, buf, o) => {
  for (let x = 0; x < W; x++) buf.writeUInt16BE(depth[y * W + x], o + x * 2);
}));
console.log('ok', out);
