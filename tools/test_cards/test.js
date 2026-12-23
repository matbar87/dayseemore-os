// Testy kart z examples/ na atrapach usług Google: node tools/test_cards/test.js
// LIVE=1 (oraz SET=pl|en, CARDS=a,b, LAT=, LON=, CODE='…'): karty z internetu na prawdziwych serwisach (curl), bez sprawdzeń.
const fs = require('fs'), path = require('path'), vm = require('vm'), { execFileSync } = require('child_process');
const EX = path.join(__dirname, '../../examples/'), LIVE = process.env.LIVE;
const read = f => fs.readFileSync(EX + f, 'utf8');
const SETS = {
  pl: { files: ['karty.gs', 'karty-gmail.gs', 'karty-arkusz.gs', 'karty-dysk.gs', 'karty-youtube.gs', 'karty-imieniny.gs'], list: 'WYBRANE_KARTY', all: 'wszystkieKarty' },
  en: { files: ['cards.gs', 'cards-gmail.gs', 'cards-sheets.gs', 'cards-drive.gs', 'cards-youtube.gs'], list: 'MY_CARDS', all: 'allCards' }
};
const FONT = new Set([...(Array(94).fill(0).map((_, i) => String.fromCharCode(33 + i)).filter(c => !'^`~|\\{}'.includes(c)).join('') + ' ąćęłńóśźżĄĆĘŁŃÓŚŹŻ°·–µ³−')]);
const LIMIT = { id: 15, title: 31, value: 19, unit: 15 };     // bajty: CardData w model.h (opis jest przycinany na ekranie)
let bad = 0, n = 0;
const check = (ok, what) => { n++; if (!ok) { bad++; console.log('ŹLE:', what); } };

function format(d, tz, p) {
  const o = Object.fromEntries(new Intl.DateTimeFormat('en-GB', { timeZone: tz, year: 'numeric', month: '2-digit', day: '2-digit', hour: '2-digit', minute: '2-digit', second: '2-digit', hourCycle: 'h23', weekday: 'short' })
    .formatToParts(d).map(x => [x.type, x.value])), h = Number(o.hour);
  const v = { yyyy: o.year, MM: o.month, dd: o.day, HH: o.hour, H: h, mm: o.minute, ss: o.second, h: h % 12 || 12, a: h < 12 ? 'AM' : 'PM', EEE: o.weekday };
  return p.replace(/'([^']*)'|yyyy|MM|dd|HH|H|mm|ss|EEE|h|a/g, (m, q) => q !== undefined ? q : v[m]);
}
function parse(s, tz, p) {        // jak Utilities.parseDate
  const at = { y: 0, M: 1, d: 1, H: 0, m: 0, s: 0 }; let i = 0;
  p.replace(/yyyy|MM|dd|HH|mm|ss|[^a-zA-Z]/g, k => { const c = s.substr(i, k.length); i += k.length; if (/[a-zA-Z]/.test(k)) at[k[0]] = Number(c); });
  const want = Date.UTC(at.y, at.M - 1, at.d, at.H, at.m, at.s); let t = want;
  for (let k = 0; k < 2; k++) { const f = format(new Date(t), tz, 'yyyy-MM-dd HH:mm:ss'); t += want - Date.parse(f.replace(' ', 'T') + 'Z'); }
  return new Date(t);
}

function world(set, now, o = {}) {
  const w = { now, log: [], cache: {}, props: {}, fetched: [], net: {}, ...o };
  const tz = o.tz || (set === 'pl' ? 'Europe/Warsaw' : 'Europe/London');
  class D extends Date { constructor(...a) { a.length ? super(...a) : super(w.now); } static now() { return +new Date(w.now); } }
  const ms = () => +new Date(w.now);
  const event = e => ({
    getTitle: () => e.title, getDescription: () => e.text || '', isAllDayEvent: () => !!e.day, getMyStatus: () => e.no ? 'NO' : 'YES', getEventType: () => e.birthday ? 'BIRTHDAY' : 'DEFAULT',
    getAllDayStartDate: () => { const [y, m, d] = e.day.split('-').map(Number); return new Date(y, m - 1, d); }, getStartTime: () => new D(e.start), getEndTime: () => new D(e.end)
  });
  const span = e => e.day ? [+parse(e.day, tz, 'yyyy-MM-dd'), +parse(e.day, tz, 'yyyy-MM-dd') + 864e5 * (e.len || 1)] : [+new Date(e.start), +new Date(e.end)];
  const calendar = { isHidden: () => false, getTimeZone: () => tz, getEvents: (a, b, q) => (w.events || []).filter(e => { const [x, y] = span(e); return y > a && x < b && (!q.search || (e.title + (e.text || '')).toLowerCase().includes(q.search)); }).map(event) };
  calendar.getEvents = (f => (a, b, q = {}) => f(a, b, q))(calendar.getEvents);
  const get = u => {
    w.fetched.push(u);
    if (LIVE) return execFileSync('curl', ['-sS', '-g', '-L', '-m', '30', u], { maxBuffer: 1 << 26 }).toString();
    if (w.dns) throw new Error('DNS error');
    const k = Object.keys(w.net).find(k => u.includes(k));
    return k === undefined ? '<html>404' : typeof w.net[k] === 'string' ? w.net[k] : JSON.stringify(typeof w.net[k] === 'function' ? w.net[k](u) : w.net[k]);
  };
  const tabs = w.tabs || {}, sheet = name => ({ getDataRange: () => ({ getValues: () => tabs[name] }), getParent: () => ({ getSpreadsheetTimeZone: () => tz }) });
  const message = m => ({ getSubject: () => m.subject, getPlainBody: () => m.body || '', getDate: () => new D(m.date), getFrom: () => m.from, getThread: () => ({ getId: () => m.thread || m.subject }) });
  const g = {
    Date: D, Session: { getScriptTimeZone: () => process.env.TZ || Intl.DateTimeFormat().resolvedOptions().timeZone }, Logger: { log: x => w.log.push(String(x)) },
    Utilities: { formatDate: format, parseDate: parse },
    CacheService: { getScriptCache: () => ({
      get: k => w.cache[k] && w.cache[k].t > ms() ? w.cache[k].v : null,
      getAll: ks => Object.fromEntries(ks.filter(k => w.cache[k] && w.cache[k].t > ms()).map(k => [k, w.cache[k].v])),
      put: (k, v, s) => { if (!(s > 0 && s <= 21600) || k.length > 250 || v.length > 1e5) throw new Error('cache: ' + k + ' ' + s); w.cache[k] = { v, t: ms() + s * 1000 }; } }) },
    PropertiesService: { getScriptProperties: () => ({ getProperty: k => k in w.props ? w.props[k] : null, setProperty: (k, v) => { if (v.length > 9000) throw new Error('property > 9 kB'); w.props[k] = v; } }) },
    UrlFetchApp: { fetchAll: l => l.map(r => { const s = get(r.url); return { getContentText: () => s }; }), fetch: u => { const s = get(u); return { getContentText: () => s }; } },
    CalendarApp: { GuestStatus: { NO: 'NO' }, EventType: { BIRTHDAY: 'BIRTHDAY' }, getAllCalendars: () => [calendar], getDefaultCalendar: () => calendar, getCalendarById: () => calendar },
    Maps: { DirectionFinder: { Mode: { TRANSIT: 'transit' } }, newDirectionFinder: () => { const f = new Proxy({}, { get: (_, k) => k === 'getDirections' ? () => ({ routes: w.routes || [] }) : () => f }); return f; } },
    GmailApp: { search: () => ['threads'], getMessagesForThreads: l => l[0] === 'threads' ? [(w.parcels || []).map(message)] : (w.bills || []).map(m => [message(m)]), getUserLabelByName: () => w.bills ? { getThreads: () => ['label'] } : null },
    SpreadsheetApp: { openById: () => ({ getSheetByName: x => tabs[x] ? sheet(x) : null }) },
    Drive: { About: { get: () => ({ storageQuota: w.quota }) } }, YouTube: { Channels: { list: () => ({ items: [w.channel] }) } }
  };
  vm.createContext(g);
  const main = fs.readFileSync(path.join(__dirname, '../../web/calendar_apps_script.gs'), 'utf8');   // te same globalne nazwy, co w projekcie użytkownika
  const files = SETS[set].files.map(f => (w.edit || []).reduce((s, [a, b]) => s.replace(a, b), read(f)));
  vm.runInContext([main, ...files].join('\n') + `\n;this.setCards = l => ${SETS[set].list}.splice(0, 99, ...l); this.names = Object.keys(${SETS[set].all}()); this.run = cards; this.all = cardList; ${process.env.CODE || ''}`, g);
  w.names = Array.from(g.names);
  w.viaMain = () => JSON.parse(JSON.stringify(g.all()));
  w.run = (l, t) => {
    if (l) g.setCards(l);
    if (t) w.now = t;
    const r = JSON.parse(JSON.stringify(g.run()));
    check(r.length <= 6, 'więcej niż 6 kart');
    r.forEach(c => {
      Object.keys(LIMIT).forEach(k => check(Buffer.byteLength(String(c[k] ?? '')) <= LIMIT[k], `${set} ${c.id}: ${k} za długie: ${c[k]}`));
      const s = [c.title, c.value, c.unit, c.text].join('');
      check([...s].every(x => FONT.has(x)), `${set} ${c.id}: znak spoza czcionki: ${[...s].filter(x => !FONT.has(x)).join(' ')} w „${s}”`);
      check(!/undefined|NaN|null|Infinity/.test(JSON.stringify(c)), `${set} ${c.id}: ${JSON.stringify(c)}`);
    });
    return r;
  };
  return w;
}

if (LIVE) {
  const set = process.env.SET || 'pl', edit = [];
  if (process.env.LAT) edit.push([/lat: [\d.-]+, lon: [\d.-]+/, `lat: ${process.env.LAT}, lon: ${process.env.LON}`]);
  if (process.env.EDIT) JSON.parse(process.env.EDIT).forEach(([a, b]) => edit.push([a, b]));
  const w = world(set, process.env.NOW || new Date().toISOString(), { edit, tz: process.env.ZONE }), cards = process.env.CARDS.split(',');
  while (cards.length) w.run(cards.splice(0, 6)).forEach(c => console.log(JSON.stringify(c)));
  w.log.filter(x => /^(BŁĄD|ERROR)/.test(x)).forEach(x => console.log(x));
} else {
  require('./cases.js')({ world, check, format });
  console.log(`karty: ${n} sprawdzeń, błędów: ${bad}`);
  process.exit(bad ? 1 : 0);
}
