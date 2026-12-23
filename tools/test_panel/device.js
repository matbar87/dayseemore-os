// Panel (web/panel.html) w przeglądarce, z udawanym urządzeniem i udawanym Store.
const fs = require('fs'), path = require('path'), vm = require('vm'), { execFileSync } = require('child_process');
const ROOT = path.join(__dirname, '../..');
const SETTINGS = {     // wartości domyślne nowego urządzenia (settings.cpp), tylko te, których używa panel
  lang: 'pl', mods: '0', mail_en: '0', tasks_en: '0', rot: '1', theme: 'bursztyn', style: 'pole', hostname: 'dayseemore', brightness: '80', cal_token: '', cal_url: '', fx_codes: '', pomo_work: '25', pomo_break: '5',
  c_bg: '#000000', c_card: '#1c1408', c_text: '#ffe2b8', c_muted: '#b48a55', c_accent: '#ffb020', c_cold: '#ffd08a', c_warm: '#ff7a1a',
  scr_order: [...Array(24).keys()].join(','), ...Object.fromEntries([...Array(24).keys()].flatMap(i => [['s' + i + '_en', '1'], ['s' + i + '_sec', '6'], ['s' + i + '_from', '0'], ['s' + i + '_to', '0']]))
};
const state = o => ({
  version: '0.10.0', time: '2026-12-23 14:37:12', time_valid: true, screen: 0, brightness: 80, brightness_now: 80, connected: true, wifi: 'Dom', ip: '192.168.1.23', rssi: -58, heap: 30000, uptime: 5000, weather: { valid: false, error: '' },
  timers: { timer: { running: false, paused: false, remaining: 600, active: false, alarm: false, status: '', total: 600 }, stopwatch: { running: false, paused: false, elapsed: 0, waiting: false, status: '' } },
  pomodoro: { phase: 0, running: false, remaining: 1500, done: 1, goal: 4, hist: [0, 0, 0, 0, 0, 0, 1], focus: 25 }, reminders: { items: [] }, calendar: { configured: false, events: [], error: '', mail: {}, tasks: {} }, ...o
});

// o: lang, page, mobile, settings, state, modules (8 definicji albo null), offline, store (podmienione pliki), card(def) -> stan karty, refuse, reply(ścieżka, treść) -> [kod, JSON]
async function open(browser, o) {
  const c = await browser.newContext({ viewport: o.mobile ? { width: 390, height: 844 } : { width: 1200, height: 900 }, deviceScaleFactor: o.dpr || 1 }), p = await c.newPage();
  const d = { set: { ...SETTINGS, lang: o.lang, ...o.settings }, mods: Array(8).fill(null).map((_, i) => o.modules && o.modules[i] || null), posts: [], asked: [], dialogs: [], errs: [], state: state(o.state), o, p };
  d.sent = u => d.posts.filter(x => x[0] === u).map(x => x[1]);
  p.on('pageerror', e => d.errs.push(e.message));
  d.shown = () => p.$$eval('#scrList .srow', l => l.filter(r => getComputedStyle(r).display !== 'none').map(r => +r.dataset.id));
  p.on('dialog', x => { d.dialogs.push(x.message()); o.refuse ? x.dismiss() : x.accept(); });
  await p.addInitScript(l => { try { localStorage.setItem('gmLang', l); } catch (e) {} }, o.lang);
  const json = (r, j, status = 200) => r.fulfill({ status, contentType: 'application/json', body: JSON.stringify(j) });
  const card = def => def && { def, on: 1, in: 3000, error: '', title: 'T', value: '42', unit: 'j', text: 'opis', ...(o.card ? o.card(def) : {}) };
  await p.route('**/*', async r => {
    const q = r.request(), u = new URL(q.url()), post = q.method() === 'POST';
    if (u.host === 'raw.githubusercontent.com' && u.pathname.includes('/dayseemore-store/data/')) {
      const f = u.pathname.split('/data/')[1], h = { 'access-control-allow-origin': '*' };
      d.asked.push(f);
      if (o.offline) return r.abort();
      if (o.store && f in o.store) return r.fulfill({ headers: h, body: o.store[f] });
      const file = path.join(process.env.STORE_DATA, f);
      return fs.existsSync(file) ? r.fulfill({ headers: h, body: fs.readFileSync(file) }) : r.fulfill({ status: 404, headers: h, body: '404' });
    }
    if (u.host !== 'panel.test') return r.abort();
    const f = post ? Object.fromEntries(new URLSearchParams(q.postData() || '')) : null;
    if (post) d.posts.push([u.pathname, f]);
    const own = post && o.reply && o.reply(u.pathname, f);
    if (own) return json(r, own[1], own[0]);
    if (u.pathname === '/') return r.fulfill({ contentType: 'text/html', body: PANEL });
    if (u.pathname === '/api/settings') { if (post) Object.assign(d.set, f); return json(r, post ? { ok: true, restart: false } : d.set); }
    if (u.pathname === '/api/state') return json(r, d.state);
    if (u.pathname === '/api/info') return json(r, { fw: 'Dayseemore OS', version: d.state.version, sketch: 607968, flash_real: 4194304, fs_start: 1048576, ota_free: 440000, fs_size: 3121152, heap: 30000, uptime: 50 });
    if (u.pathname === '/api/modules') { if (post && 'def' in f) d.mods[+f.i] = f.def ? JSON.parse(f.def) : null; return json(r, post ? { ok: true } : d.mods.map(card)); }
    if (u.pathname === '/api/screen' && post) { d.state.screen = +f.id; return json(r, { ok: true }); }
    if (post) return json(r, { ok: true });
    return json(r, {}, 503);
  });
  p.setDefaultTimeout(5000);
  await p.goto('http://panel.test/' + (o.page || ''));
  await p.waitForFunction(() => typeof S !== 'undefined' && S.mods !== undefined && modsOk);
  await p.waitForTimeout(150);
  d.menu = () => p.$$eval('#menu a', l => l.filter(a => a.offsetParent).map(a => a.dataset.v));
  d.tiles = id => p.$$eval('#' + id + ' .mod', l => l.map(x => x.dataset.mod));
  d.go = async h => { await p.evaluate(x => { location.hash = x; }, h); await p.waitForTimeout(150); };
  d.view = () => p.$eval('.view:not([hidden])', e => e.id.slice(2));
  d.act = async a => { await p.click(`#modBox [data-act=${a}]`); await p.waitForTimeout(400); };
  d.pick = async m => { await p.click(`[data-mod="${m}"]`); await p.waitForTimeout(150); };
  return d;
}
const PANEL = require('zlib').gunzipSync(fs.readFileSync(path.join(ROOT, 'build/panel.gz'))).toString();
module.exports = { open, ROOT, SETTINGS };
