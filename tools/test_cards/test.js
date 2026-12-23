// Testy kart z examples/ na atrapach usług Google: node tools/test_cards/test.js
// LIVE=1 (oraz SET=pl|en, CARDS=a,b, LAT=, LON=, CODE='…'): karty z internetu na prawdziwych serwisach (curl), bez sprawdzeń.
const fs = require('fs'), path = require('path'), vm = require('vm'), { google, format, complaints } = require('./mock.js');
const EX = path.join(__dirname, '../../examples/'), LIVE = process.env.LIVE;
const read = f => fs.readFileSync(EX + f, 'utf8');
const SETS = {
  pl: { files: ['karty.gs', 'karty-gmail.gs', 'karty-arkusz.gs', 'karty-dysk.gs', 'karty-youtube.gs', 'karty-imieniny.gs'], list: 'WYBRANE_KARTY', all: 'wszystkieKarty' },
  en: { files: ['cards.gs', 'cards-gmail.gs', 'cards-sheets.gs', 'cards-drive.gs', 'cards-youtube.gs'], list: 'MY_CARDS', all: 'allCards' }
};
let bad = 0, n = 0;
const check = (ok, what) => { n++; if (!ok) { bad++; console.log('ŹLE:', what); } };

function world(set, now, o = {}) {
  const w = { now, log: [], cache: {}, props: {}, fetched: [], net: {}, ...o };
  const g = google(w, o.tz || (set === 'pl' ? 'Europe/Warsaw' : 'Europe/London'), LIVE);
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
    r.forEach(c => { n++; complaints(c).forEach(x => check(false, `${set} ${c.id}: ${x}`)); });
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
