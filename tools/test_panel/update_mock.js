// Panel i strona /update z udawanym urządzeniem: ochrona aktualizacji, poprzednia wersja, zdjęcia, powrót do oryginału.
const { chromium } = require('playwright'), zlib = require('zlib'), fs = require('fs'), crypto = require('crypto');
const R = require('path').join(__dirname, '../..') + '/', SHOTS = process.env.SHOTS;
const panel = zlib.gunzipSync(fs.readFileSync(R + 'build/panel.gz')).toString();
const hdr = fs.readFileSync(R + 'firmware/geekmagic_custom/web_update.h', 'utf8');
const update = zlib.gunzipSync(Buffer.from([...hdr.matchAll(/0x([0-9a-fA-F]{2})/g)].map(m => parseInt(m[1], 16)))).toString();
const zip = fs.readFileSync(process.env.STOCK_ZIP), boot = fs.readFileSync(R + 'bootloader/boot.bin'), fw = fs.readFileSync(R + 'build/geekmagic_custom.bin.gz');
let bad = 0, n = 0; const ok = (c, w, x) => { n++; if (!c) { bad++; console.log('ŹLE', w, x === undefined ? '' : JSON.stringify(x)); } };
const md5 = b => crypto.createHash('md5').update(b).digest('hex');
const body = r => { const b = r.postDataBuffer() || Buffer.alloc(0); const a = b.indexOf('\r\n\r\n') + 4; return b.subarray(a, b.lastIndexOf('\r\n--')); };
async function open(b, o) {  // o: info, photos, stock, latest, lang, mobile, page
  const c = await b.newContext({ viewport: o.mobile ? { width: 390, height: 844 } : { width: 1200, height: 900 }, deviceScaleFactor: o.dpr || 1 }), p = await c.newPage();
  const d = { set: Object.assign({}, o.settings), posts: [], dialogs: [], errs: [], info: Object.assign({ fw: 'Dayseemore OS', version: '0.9.9', sketch: 607968, flash_real: 4194304, fs_start: 1048576, ota_free: 440000, fs_size: 3121152, heap: 30000, uptime: 500, reset: 'Power on', ip: '192.168.1.23', rssi: -60, boot: 0, failed: 0, free: 0, cur: 0, old: '', lang: o.lang, panel: true, layout_ok: true, connected: true }, o.info) };
  p.on('pageerror', e => d.errs.push(e.message)); p.on('dialog', x => { d.dialogs.push(x.message()); o.refuse ? x.dismiss() : x.accept(); });
  await p.addInitScript(l => { localStorage.setItem('gmLang', l); const t = setTimeout; window.setTimeout = (f, m, ...a) => t(f, m === 9000 || m === 12000 ? 60 : m, ...a); }, o.lang);
  const json = (r, j) => r.fulfill({ contentType: 'application/json', body: JSON.stringify(j) });
  await p.route('**/*', async r => {
    const q = r.request(), u = new URL(q.url()), post = q.method() === 'POST';
    if (post) d.posts.push([u.pathname + u.search, u.pathname === '/api/photos' ? decodeURIComponent(q.postData()) : body(q)]);
    if (u.host === 'raw.githubusercontent.com') {
      const h = { 'access-control-allow-origin': '*' };
      if (o.offline) return r.abort();
      if (u.pathname.endsWith('latest.json')) return r.fulfill({ headers: h, contentType: 'application/json', body: JSON.stringify({ version: o.latest || '0.9.9', file: 'x.bin.gz', size: fw.length, md5: md5(fw) }) });
      if (u.pathname.endsWith('.zip')) return r.fulfill({ headers: h, body: o.zip || zip });
      if (u.pathname.endsWith('boot.bin')) return u.pathname.includes('/v0.9.9/') && !o.tag ? r.fulfill({ status: 404, headers: h, body: '' }) : r.fulfill({ headers: h, body: boot });
      if (u.pathname.endsWith('x.bin.gz')) return r.fulfill({ headers: h, body: fw });
      return r.fulfill({ status: 404, headers: h, body: '' });
    }
    if (u.pathname === '/') return r.fulfill({ contentType: 'text/html', body: panel });
    if (u.pathname === '/update' && !post) return r.fulfill({ contentType: 'text/html', body: update });
    if (u.pathname === '/update') { if (o.after) Object.assign(d.info, o.after); return r.fulfill(o.updateError ? { status: 400, body: 'ERROR: ' + o.updateError } : { contentType: 'text/html', body: "<meta http-equiv='refresh'>OK - written." }); }
    if (u.pathname === '/api/settings' && post) { new URLSearchParams(q.postData()).forEach((v, k) => d.set[k] = v); return json(r, { ok: true, restart: false }); }
    if (u.pathname === '/api/settings' && o.settings) return json(r, d.set);
    if (u.pathname === '/api/screen' || u.pathname === '/api/card' || u.pathname === '/api/notify') return json(r, { ok: true });
    if (u.pathname === '/api/modules') return json(r, Array(8).fill(null));
    if (u.pathname === '/api/info') return json(r, d.info);
    if (u.pathname === '/api/boot') { Object.assign(d.info, { boot: 2, free: 2e6, uptime: 5 }); return json(r, o.bootError ? { ok: false, error: o.bootError } : { ok: true, error: '' }); }
    if (u.pathname === '/api/boot/back') { Object.assign(d.info, { uptime: 5 }); return json(r, { ok: true, error: '' }); }
    if (u.pathname === '/api/photos' && post) { const f = decodeURIComponent(q.postData()).slice(2); o.photos = o.photos.filter(x => x[0] !== f); d.info.free += 1e6; return json(r, { ok: true }); }
    if (u.pathname === '/api/photos') return json(r, [0, ...(o.photos || [])]);
    if (u.pathname === '/api/stockfw' && post) { o.stock = { present: true, name: 'Ultra-V9.0.50', size: 363816, fits: true }; return json(r, { ok: true }); }
    if (u.pathname === '/api/stockfw') return json(r, o.stock || { present: false, name: '', size: 0, fits: false });
    if (u.pathname.startsWith('/api/stockfw/')) return json(r, { ok: true });
    return r.fulfill({ status: 503, contentType: 'application/json', body: '{}' });
  });
  p.setDefaultTimeout(6000); await p.goto('http://panel.test/' + (o.page || '#urzadzenie')); await p.waitForTimeout(500);
  return { p, d, c, o };
}
const shot = (p, f) => SHOTS && p.screenshot({ path: SHOTS + '/' + f + '.png', fullPage: true });
module.exports = { open, ok, md5, body, zip, boot, fw, R, shot, done: () => { console.log(`sprawdzeń: ${n}, błędów: ${bad}`); return bad; } };
