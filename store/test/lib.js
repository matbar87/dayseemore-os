// Shared by the tests. DAYSEEMORE = a copy of github.com/matbar87/dayseemore-os (its screen engine and Google mocks are used).
const fs = require('fs'), path = require('path'), zlib = require('zlib');
const ROOT = path.join(__dirname, '..'), OS = path.resolve(process.env.DAYSEEMORE || path.join(ROOT, '..'));
const read = f => fs.readFileSync(path.join(ROOT, f), 'utf8');
const modules = () => fs.readdirSync(path.join(ROOT, 'modules')).filter(f => f.endsWith('.json')).sort().map(f => ({ file: f, m: JSON.parse(read('modules/' + f)) }));
const L = (x, lang) => x === null || typeof x !== 'object' || Array.isArray(x) ? x : x[lang] !== undefined ? x[lang] : x.en;
const BASE = 'https://raw.githubusercontent.com/matbar87/dayseemore-store/data/';

// The settings with default values, and the definition as the panel sends it to the device (defOf in web/panel.html).
const settings = (m, lang, set = {}) => Object.fromEntries((m.set || []).map(s => { const v = set[s.id] !== undefined ? set[s.id] : L(s.def, lang); return [s.id, s.type === 'number' ? Number(v) : v]; }));
function definition(m, p) {
  const d = Object.assign({ id: m.id, v: m.v, name: m.name, every: m.every || 60 }, JSON.parse(JSON.stringify(m.def))), set = m.set || [];
  if (set.length) d.p = p;
  if (d.url) {
    set.slice().sort((a, b) => b.id.length - a.id.length).forEach(s => d.url = d.url.split('$' + s.id).join(s.opt || s.type === 'host' ? p[s.id] : encodeURIComponent(p[s.id])));
    if (!/^https?:/.test(d.url)) d.url = BASE + d.url;
  }
  if (d.grp) d.g = m.id + (set.length ? '~' + encodeURIComponent(JSON.stringify(p)) : '');
  return d;
}

function png(ppm, file) {     // the screen from the engine (PPM) as a PNG
  const b = fs.readFileSync(ppm), [, w, h] = b.toString('latin1', 0, 20).match(/^P6\s+(\d+)\s+(\d+)\s+255\s/).map(Number), at = b.length - w * h * 3;
  const rows = Buffer.concat(Array(h).fill(0).map((_, y) => Buffer.concat([Buffer.from([0]), b.subarray(at + y * w * 3, at + (y + 1) * w * 3)])));
  const chunk = (type, data) => { const t = Buffer.concat([Buffer.from(type), data]), n = Buffer.alloc(4), c = Buffer.alloc(4); n.writeUInt32BE(data.length); c.writeUInt32BE(zlib.crc32(t)); return Buffer.concat([n, t, c]); };
  const head = Buffer.alloc(13);
  head.writeUInt32BE(w, 0); head.writeUInt32BE(h, 4); head[8] = 8; head[9] = 2;
  fs.mkdirSync(path.dirname(file), { recursive: true });
  fs.writeFileSync(file, Buffer.concat([Buffer.from([137, 80, 78, 71, 13, 10, 26, 10]), chunk('IHDR', head), chunk('IDAT', zlib.deflateSync(rows, { level: 9 })), chunk('IEND', Buffer.alloc(0))]));
}

let n = 0, bad = 0;
const check = (ok, what) => { n++; if (!ok) { bad++; console.log('::error::' + what); } return ok; };
const finish = name => { console.log(`${name}: ${n} checks, errors: ${bad}`); process.exitCode = bad ? 1 : 0; };
module.exports = { ROOT, OS, read, modules, L, settings, definition, png, check, finish };
