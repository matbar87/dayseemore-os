// The generator on simulated sources: node test/feeds.js [folder for the cards, used to draw previews]
const fs = require('fs'), path = require('path'), os = require('os'), { spawnSync } = require('child_process');
const { ROOT, OS, modules, L, check, finish } = require('./lib.js');
const { complaints } = require(path.join(OS, 'tools/test_cards/mock.js'));
const TMP = fs.mkdtempSync(path.join(os.tmpdir(), 'store-')), OUT = process.argv[2], dir = n => path.join(TMP, n), json = f => JSON.parse(fs.readFileSync(f, 'utf8'));
const at = s => Math.floor(Date.parse(s) / 1000), T = at('2026-12-23T08:20:00Z');       // Wednesday, 9:20 in Warsaw

// fetch in the generator is replaced with this one
fs.writeFileSync(dir('net.js'), `
const now = Number(process.env.STORE_NOW), down = (process.env.DOWN || '').split(',').filter(String), fs = require('fs');
const CC = 'CC BY 4.0 (creativecommons.org/licenses/by/4.0) from Bundesnetzagentur | SMARD.de', iso = t => new Date(t * 1000).toISOString();
global.fetch = async u => {
  fs.appendFileSync(process.env.ASKED, u + '\\n');
  const url = new URL(u), q = url.searchParams, year = Number((url.pathname.match(/PublicHolidays\\/(\\d+)/) || [])[1]), d0 = now - now % 86400 - 7200;
  let r = null;
  if (down.some(x => u.includes(x))) return { ok: false, status: 503 };
  if (url.host === 'api.energy-charts.info') {
    const n = now % 86400 >= 12 * 3600 ? 3 : 2, zone = q.get('bzn');       // tomorrow's prices are known in the afternoon
    const s = Array(n * 96 - 92).fill(0).map((_, i) => d0 + i * 900);
    r = { license_info: zone === process.env.CLOSED ? 'private and internal use only' : CC, unix_seconds: s, price: s.map(t => { const h = new Date(t * 1000).getUTCHours() + 1; return h % 24 === 13 || h % 24 === 14 ? -5 : 100 + h; }) };
  }
  if (url.pathname.endsWith('/currencies')) r = { EUR: 'Euro', PLN: 'Polish Złoty', USD: 'United States Dollar', IDR: 'Indonesian Rupiah' };
  else if (url.host === 'api.frankfurter.dev' && url.pathname.includes('latest')) r = { rates: { PLN: 4.2, DKK: 7.5, NOK: 11, SEK: 11, CHF: 0.93, CZK: 24, HUF: 365 } };
  else if (url.host === 'api.frankfurter.dev') r = { rates: { '2026-11-23': { PLN: 4.2, USD: 1.1, IDR: 20000 }, '2026-12-01': { PLN: 4.25, USD: 1.12, IDR: 20100 }, '2026-12-22': { PLN: 4.242, USD: 1.067, IDR: 20200 } } };
  if (url.host === 'services.swpc.noaa.gov') r = Array(80).fill(0).map((_, i) => ({ time_tag: iso(now - now % 10800 - 86400 + i * 10800).slice(0, 19), kp: i === 13 ? 6.33 : 2 }));
  if (url.pathname.endsWith('AvailableCountries')) r = ['PL', 'GB', 'US', 'IN'].map(c => ({ countryCode: c }));
  if (year) { const h = (d, localName, name, counties) => ({ date: year + d, localName, name, global: !counties, counties: counties || null, types: ['Public'] });
    r = [h('-01-01', 'Nowy Rok', "New Year's Day"), h('-01-02', '2 January', '2 January', ['GB-SCT']), h('-12-24', 'Wigilia', 'Christmas Eve', url.pathname.endsWith('PL') ? null : ['US-XX']), h('-12-25', 'Pierwszy dzień świąt', 'Christmas Day')]; }
  return r ? { ok: true, json: async () => r } : { ok: false, status: 404 };
};`);
function build(old, out, now, env = {}) {
  fs.writeFileSync(dir('asked'), '');
  const r = spawnSync('node', ['-r', dir('net.js'), path.join(ROOT, 'build.js'), dir(old), dir(out)], { env: { ...process.env, STORE_NOW: String(now), STORE_PAUSE: '1', ASKED: dir('asked'), ...env }, encoding: 'utf8' });
  r.asked = fs.readFileSync(dir('asked'), 'utf8').split('\n').filter(String);
  r.catalog = r.status ? null : json(dir(out) + '/catalog.json').modules;
  return r;
}
// The card at the given moment, put together as in the firmware (modules.cpp).
function card(out, file, time, lang = 'pl') {
  const f = json(path.join(dir(out), file + '.json')), t = typeof time === 'string' ? at(time) : time;
  if (f.until <= t || !f.card) return null;
  const c = { ...f.card }; let shown = true;
  f.at.filter(a => a[0] <= t).forEach(a => { shown = a[1] !== null; Object.assign(c, a[1]); });
  return shown ? Object.fromEntries(Object.entries(c).map(([k, v]) => [k, L(v, lang)])) : null;
}
const same = (got, want, what) => want === null ? check(got === null, what + ': should be hidden: ' + JSON.stringify(got))
  : Object.keys(want).forEach(k => check(got && JSON.stringify(got[k]) === JSON.stringify(want[k]), `${what} ${k}: ${JSON.stringify(got && got[k])}, expected ${JSON.stringify(want[k])}`));

let r = build('none', 'a', T);
check(r.status === 0 && !/warning/.test(r.stdout), 'build: ' + r.stdout + r.stderr);
check(r.catalog.length === modules().length && r.catalog.every(m => m.cat.pl && m.cat.en && !('feed' in m) && !('order' in m)), 'the whole catalogue');
check(r.catalog.every(m => (m.set || []).every(s => !s.opt || s.opt.length && s.opt.some(o => o[0] === L(s.def, 'pl')) && s.opt.some(o => o[0] === L(s.def, 'en')))), 'every default value is on its list: ' +
  r.catalog.flatMap(m => (m.set || []).filter(s => s.opt && !(s.opt.some(o => o[0] === L(s.def, 'pl')) && s.opt.some(o => o[0] === L(s.def, 'en')))).map(s => m.id + '.' + s.id)));
check(fs.existsSync(dir('a') + '/google.gs') && fs.existsSync(dir('a') + '/img/en/kalendarz.png'), 'google.gs and previews');

same(card('a', 'prad/PL', T), { title: 'Prąd teraz', value: '46', unit: 'gr/kWh', mark: 9, text: 'najtaniej 13:00–15:00', warn: 50 }, 'prad'); check(card('a', 'prad/PL', T).chart.length === 24, 'prad: chart');
same(card('a', 'prad/PL', '2026-12-23T12:10:00Z', 'en'), { title: 'Electricity now', value: '-2', text: 'cheapest right now' }, 'prad en');
same(card('a', 'prad/CZ', T, 'en'), { value: '2.62', unit: 'CZK/kWh' }, 'prad CZ'); same(card('a', 'prad/PL', '2026-12-23T23:30:00Z'), null, 'prad after the last price');
same(card('a', 'zorza/5', T), { title: 'Zorza', value: '6,3', unit: 'Kp', warn: 5, text: 'najsilniej za 13 h, w ciemności' }, 'zorza'); same(card('a', 'zorza/5', T + 14 * 3600, 'en'), { value: '6.3', text: 'now, if it is dark' }, 'zorza now');
same(card('a', 'zorza/7', T), null, 'zorza 7'); same(card('a', 'zorza/5', T + 18 * 3600), null, 'zorza after');
same(card('a', 'swieta/PL', T), { title: 'Dzień wolny', value: 'jutro', text: 'Wigilia, 24.12' }, 'swieta'); same(card('a', 'swieta/PL', '2026-12-24T10:00:00Z'), { value: 'dziś', text: 'Wigilia' }, 'swieta today');
same(card('a', 'swieta/US', T, 'en'), { title: 'Public holiday', value: 2, unit: 'days', text: 'Christmas Day, Dec 25' }, 'swieta US'); same(card('a', 'swieta/GB-SCT', '2027-01-02T05:00:00Z', 'en'), { value: 'today', text: '2 January' }, 'swieta GB-SCT');
same(card('a', 'swieta/IN', '2026-12-23T18:20:00Z', 'en'), { value: 2 }, 'before midnight in India'); same(card('a', 'swieta/IN', '2026-12-23T18:31:00Z', 'en'), { value: 'tomorrow' }, 'after midnight in India');
same(card('a', 'kurs/EUR-PLN', T), { title: '1 EUR', value: '4,242', unit: 'PLN', text: '+1,0% w miesiąc', mark: 2 }, 'kurs'); same(card('a', 'kurs/IDR-EUR', T, 'en'), { title: '10000 IDR', value: '0.495', unit: 'EUR', text: '−1.0% in a month' }, 'kurs IDR');
same(card('a', 'imieniny/pl', T), { title: 'Imieniny', value: 'Wiktoria', text: 'Sławomir, Sławomira. Jutro: Adam, Ewa, Grzegorz' }, 'imieniny'); same(card('a', 'imieniny/pl', '2026-12-31T22:59:00Z'), { value: 'Sylwester' }, 'imieniny, the last day');
same(card('a', 'sklepy/pl', T), { title: 'Sklepy w niedzielę', value: 'zamknięte', text: 'Handlowa: 31 stycznia. Święto: czwartek 24 grudnia.' }, 'sklepy');
r = build('none', 'b', at('2026-12-02T10:00:00Z')); same(card('b', 'sklepy/pl', '2026-12-05T10:00:00Z'), { value: 'otwarte', text: 'Święto: czwartek 24 grudnia.' }, 'sklepy, open');
r = build('none', 'b', at('2027-03-28T00:20:00Z')); check(card('b', 'imieniny/pl', '2027-03-28T22:30:00Z').text !== card('b', 'imieniny/pl', '2027-03-28T21:30:00Z').text, 'midnight on the day of the time change');

// --- in the evening tomorrow's prices are known
r = build('none', 'c', at('2026-12-23T19:30:00Z')); same(card('c', 'prad/PL', '2026-12-23T19:40:00Z'), { text: 'najtaniej jutro 13:00–15:00', mark: 20 }, 'prad in the evening'); same(card('c', 'prad/PL', '2026-12-24T08:10:00Z'), { mark: 9, text: 'najtaniej 13:00–15:00' }, 'prad the next day');
r = build('c', 'd', at('2026-12-23T20:30:00Z')); check(!r.asked.some(u => /energy-charts|PublicHolidays/.test(u)), 'files that are still good are not asked for again: ' + r.asked.length); same(card('d', 'prad/PL', '2026-12-24T08:10:00Z'), { mark: 9 }, 'kept file');

// --- failures: the previous data stays, then expires, and then the module leaves the catalogue
const DOWN = 'energy-charts,swpc,nager,frankfurter';
r = build('a', 'e', T + 3600, { DOWN, STORE_FULL: '1' }); check(r.catalog.length === modules().length && /warning/.test(r.stdout), 'everything stays after a failure: ' + r.stdout); same(card('e', 'prad/PL', T + 3600), { mark: 10 }, 'prad after a failure');
const opts = (c, id) => c.find(m => m.id === id).set[0].opt.length; check(opts(r.catalog, 'swieta') === 6 && opts(r.catalog, 'prad') === 15, 'the lists stay after a failure: ' + opts(r.catalog, 'swieta') + ' ' + opts(r.catalog, 'prad'));
r = build('e', 'f', T + 5 * 86400, { DOWN }); check(!r.catalog.some(m => m.id === 'prad') && r.catalog.some(m => m.id === 'swieta') && r.catalog.some(m => m.id === 'szyby') && !fs.existsSync(dir('f') + '/prad'), 'an expired module leaves the catalogue: ' + r.catalog.map(m => m.id));
r = build('a', 'g', T + 60, { CLOSED: 'PL', STORE_FULL: '1' }); check(!fs.existsSync(dir('g') + '/prad/PL.json') && opts(r.catalog, 'prad') === 14 && /not under CC BY/.test(r.stdout), 'a zone with a changed licence disappears at once');

// --- every card at every step fits the screen
let cards = 0, largest = 0;
for (const id of ['prad', 'zorza', 'swieta', 'kurs', 'imieniny', 'sklepy']) for (const f of fs.readdirSync(dir('c') + '/' + id)) {
  const x = json(path.join(dir('c'), id, f)); largest = Math.max(largest, fs.statSync(path.join(dir('c'), id, f)).size);
  [at('2026-12-23T19:40:00Z'), ...(x.at || []).map(a => a[0])].forEach(t => ['pl', 'en'].forEach(l => { const c = card('c', id + '/' + f.replace('.json', ''), t, l); if (c) { cards++; complaints(c).forEach(y => check(false, id + '/' + f + ': ' + y)); } }));
}
check(cards > 400 && largest < 4000, 'cards: ' + cards + ', the largest file: ' + largest);
if (OUT) for (const [id, f] of Object.entries({ prad: ['prad/PL', 'prad/DE-LU'], zorza: ['zorza/5'], swieta: ['swieta/PL', 'swieta/US'], kurs: ['kurs/EUR-PLN', 'kurs/EUR-USD'], imieniny: ['imieniny/pl'], sklepy: ['sklepy/pl'] }))
  ['pl', 'en'].forEach((l, i) => fs.writeFileSync(path.join(OUT, id + '.' + l + '.json'), JSON.stringify({ now: T, card: card('a', f[i] || f[0], T, l) })));
fs.rmSync(TMP, { recursive: true, force: true });
finish('ready data');
