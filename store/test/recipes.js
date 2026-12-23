// Definitions, recipes and ready data on the real engine of the device: node test/recipes.js [--previews [folder with cards from google.js]]
// ENGINE = the program built with: tools/test_modules/build.sh check.cpp <file> (dayseemore-os)
const fs = require('fs'), path = require('path'), os = require('os'), { spawnSync } = require('child_process');
const { ROOT, OS, read, modules, L, settings, definition, png, check, finish } = require('./lib.js');
const PREVIEWS = process.argv[2] === '--previews', CARDS = PREVIEWS && process.argv[3];
const TMP = fs.mkdtempSync(path.join(os.tmpdir(), 'store-')), ENGINE = process.env.ENGINE || path.join(TMP, 'engine');
if (!process.env.ENGINE) spawnSync('bash', [path.join(OS, 'tools/test_modules/build.sh'), 'check.cpp', ENGINE], { stdio: 'inherit' });

function run(def, net, now, { lat = 52.23, lon = 21.01, tz = 'Europe/Warsaw', lang = 'pl', image } = {}) {
  const f = path.join(TMP, 'run');
  fs.writeFileSync(f + '.def', JSON.stringify(def));
  fs.writeFileSync(f + '.net', JSON.stringify(net));
  const r = spawnSync(ENGINE, [f + '.def', f + '.net', now, lat, lon, lang, 'bursztyn', ...(image ? [f + '.ppm'] : [])], { env: { ...process.env, TZ: tz }, encoding: 'utf8' });
  if (image && fs.existsSync(f + '.ppm')) png(f + '.ppm', path.join(ROOT, 'img', lang, image + '.png'));
  try { return JSON.parse(r.stdout); } catch (e) { return { error: 'the engine failed: ' + r.stdout + r.stderr }; }
}

// --- definitions
const list = modules(), text = x => x && typeof x === 'object' ? !!(x.pl && x.en) : false, CATEGORY = /^(niebo|dom|kalendarz|finanse|google)$/;
const local = h => /^(\$host|192\.168\.|10\.)/.test(h), keys = ['id', 'v', 'order', 'cat', 'pl', 'many', 'min', 'name', 'about', 'note', 'source', 'every', 'feed', 'set', 'def', 'author'];
for (const { file, m } of list) {
  const c = (ok, what) => check(ok, 'modules/' + file + ': ' + what);
  c(/^[a-z][a-z0-9-]{1,14}$/.test(m.id) && file === m.id + '.json', 'id: 2 to 15 characters a-z 0-9 -, the same as the name of the file');
  c(Object.keys(m).every(k => keys.includes(k)), 'unknown fields: ' + Object.keys(m).filter(k => !keys.includes(k)));
  c(Number.isInteger(m.v) && m.v > 0, 'v: the version, a whole number from 1'); c(CATEGORY.test(m.cat), 'cat: one of ' + CATEGORY.source);
  c(text(m.name) && text(m.about) && (!m.note || text(m.note)), 'name, about and note need both languages: { "pl": …, "en": … }');
  c(Buffer.byteLength(L(m.name, 'pl')) <= 31 && Buffer.byteLength(L(m.name, 'en')) <= 31, 'name: at most 31 bytes');
  c(m.source && m.source.name && /^https:\/\//.test(m.source.url), 'source: { "name", "url", "license" }'); c(m.every >= 1 && m.every <= 1440, 'every: minutes, 1 to 1440'); c(!m.feed || fs.existsSync(path.join(ROOT, 'feeds', m.feed + '.js')), 'feed: no such file');
  for (const s of m.set || []) c(/^[a-z][a-z0-9]*$/i.test(s.id) && text(s.name) && s.def !== undefined && (!s.type || /^(text|number|host)$/.test(s.type)) && (!s.hint || text(s.hint)), 'setting ' + s.id);
  const d = m.def || {}, url = d.url || '', host = (url.match(/^https?:\/\/([^/?]+)/) || [])[1];
  c(d.grp ? /^(BASE|NET|GMAIL|SHEETS|DRIVE|YOUTUBE)$/.test(d.grp) : url || d.card, 'def: url, card or grp'); c(!host || d.card, 'ready data must come from a file in feeds/');
  if (/^http:/.test(url)) c(local(host) || /\.open-meteo\.com$/.test(host), 'url: only devices at home and Open-Meteo may use http');
  if (host && !local(host)) c(m.every >= 15, 'every: ask internet services at most every 15 minutes');
  for (const lang of ['pl', 'en']) { const n = Buffer.byteLength(JSON.stringify(definition(m, settings(m, lang)))); c(n <= 1900, 'the definition has ' + n + ' bytes, 1900 is the limit'); }
}
check(new Set(list.map(x => x.m.id)).size === list.length, 'two modules have the same id');

// --- cases: { time, set, net, pl, en, lat, lon, tz }; pl and en = the expected card, null = nothing to show, an expression = an error
for (const { m } of list) {
  if (m.def.grp || m.feed) continue;       // tested in google.js and feeds.js
  const f = ['.js', '.json'].map(e => path.join(__dirname, 'cases', m.id + e)).find(fs.existsSync);
  if (!check(f, m.id + ': no test cases (test/cases/' + m.id + '.json)')) continue;
  require(f).forEach((c, i) => ['pl', 'en'].forEach(lang => {
    if (c[lang] === undefined) return check(i, m.id + ': the first case needs both languages');
    const what = `${m.id} case ${i + 1} ${lang}`, r = run(definition(m, settings(m, lang, c.set)), c.net || {}, Math.floor(Date.parse(c.time) / 1000), { ...c, lang, image: PREVIEWS && !i && m.id });
    const want = c[lang];
    if (want === null) return check(!r.on && !r.error, `${what}: should be hidden, is ${JSON.stringify(r)}`);
    if (want instanceof RegExp || typeof want === 'string') return check(new RegExp(want).test(r.error), `${what}: expected error ${want}, is ${JSON.stringify(r)}`);
    check(r.on, `${what}: no card: ${JSON.stringify(r)}`);
    Object.keys(want).forEach(k => check(String(r[k]) === String(want[k]), `${what} ${k}: ${JSON.stringify(r[k])}, expected ${JSON.stringify(want[k])}`));
  }));
}

// --- previews of the other modules
if (PREVIEWS) {
  const url = 'https://x/card.json', show = (id, lang, now, card) => check(run({ id, every: 60, url }, { [url]: { until: now + 9999, card } }, now, { lang, image: id }).on, 'preview ' + id);
  if (CARDS) for (const f of fs.readdirSync(CARDS)) { const [id, lang] = f.split('.'), x = JSON.parse(fs.readFileSync(path.join(CARDS, f), 'utf8')); show(id, lang, x.now, x.card); }
}
fs.rmSync(TMP, { recursive: true, force: true });
finish('modules and recipes');
