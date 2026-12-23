// Cards that need Google, on simulated Google services: node test/google.js [folder for the cards, used to draw previews]
const fs = require('fs'), path = require('path'), vm = require('vm');
const { OS, read, modules, settings, check, finish } = require('./lib.js');
const { google, complaints } = require(path.join(OS, 'tools/test_cards/mock.js'));
const MAIN = fs.readFileSync(path.join(OS, 'web/calendar_apps_script.gs'), 'utf8').replace('__TOKEN__', 'secret'), GS = read('google.gs'), OUT = process.argv[2];
const all = Object.fromEntries(modules().filter(x => x.m.def.grp).map(x => [x.m.id, x.m]));
const compose = groups => (MAIN + '\n' + GS).replace(/\n?[ \t]*\/\/([A-Z]+)\{[\s\S]*?\/\/\}\1/g, (m, k) => groups.includes(k) ? m : '').replace(/^.*\/\/(?:[A-Z]+\{|\}[A-Z]+).*\n/gm, '');   // like scriptText in the panel

function world(now, o = {}) {
  const w = { now, log: [], cache: {}, props: {}, fetched: [], net: {}, groups: ['NET', 'GMAIL', 'SHEETS', 'DRIVE', 'YOUTUBE'], at: '52.23,21.01', ...o }, g = google(w, o.tz || 'Europe/Warsaw', process.env.LIVE);
  vm.createContext(g);
  vm.runInContext(compose(w.groups) + '\nthis.go = doGet; this.auth = authorize;', g);
  w.auth = g.auth;
  // The request exactly as the device sends it.
  w.ask = (ids, lang) => JSON.parse(g.go({ parameter: { token: 'secret', ev: '0', st: ids[0], at: w.at, ...(lang === 'pl' ? { pl: '1' } : {}) }, parameters: { st: ids } })).st;
  w.one = (id, set, lang = 'pl') => { w.cache = {}; const r = w.ask([id + (all[id].set ? '~' + JSON.stringify(settings(all[id], lang, set)) : '')], lang)[0]; if (r && !r.error && !r.hide) complaints(r).forEach(x => check(false, id + ' ' + lang + ': ' + x)); return r; };
  return w;
}
const same = (r, want, what) => want === null ? check(r && r.hide, `${what}: should be hidden, is ${JSON.stringify(r)}`)
  : want instanceof RegExp ? check(r && want.test(r.error), `${what}: expected error ${want}, is ${JSON.stringify(r)}`)
    : Object.keys(want).forEach(k => check(r && JSON.stringify(r[k]) === JSON.stringify(want[k]), `${what} ${k}: ${JSON.stringify(r && r[k])}, expected ${JSON.stringify(want[k])}${r && r.error ? ' (' + r.error + ')' : ''}`));
const previews = {}, tested = new Set();
function both(w, id, set, pl, en, keep) {
  [['pl', pl], ['en', en]].forEach(([lang, want]) => {
    if (want === undefined) return;
    const r = w.one(id, set, lang);
    same(r, want, id + ' ' + lang);
    tested.add(id + lang);
    if (keep && r && !r.error && !r.hide) (previews[lang] = previews[lang] || {})[id] = { now: Math.floor(new Date(w.now) / 1000), card: r };
  });
}

const T = '2026-12-23T07:30:00Z', G = 1073741824, day = (n, h = 12) => new Date(Date.UTC(2026, 11, 23 - n, h));   // Wednesday, 8:30 in Warsaw
if (process.env.LIVE) {      // LIVE=1 CARD=rzeka SET='{"stacja":"Warszawa-Bulwary"}' node test/google.js: the real internet
  const w = world(new Date().toISOString(), { at: process.env.AT || '52.23,21.01' });
  for (const lang of ['pl', 'en']) console.log(JSON.stringify(w.one(process.env.CARD, JSON.parse(process.env.SET || '{}'), lang)));
} else {
  const events = [
    { title: '🗑 Plastik i papier', day: '2026-12-23' }, { title: 'Śmieci zmieszane', day: '2026-12-24' }, { title: 'Recycling and glass bins', day: '2026-12-24' }, { title: 'Garbage', day: '2026-12-23' },
    { title: 'Ania Nowak', day: '2026-12-27', birthday: true }, { title: 'Urodziny Olka', day: '2026-12-27' }, { title: 'Birthday: Kate', day: '2026-12-30' }, { title: 'Urlop #Odlicz', day: '2027-01-15', len: 7 },
    { title: 'Holiday in Cádiz', text: 'see #countdown', start: '2027-01-15T06:00:00Z', end: '2027-01-15T10:00:00Z' },
    { title: 'A', start: '2026-12-21T09:00:00Z', end: '2026-12-21T11:00:00Z' }, { title: 'B', start: '2026-12-21T10:00:00Z', end: '2026-12-21T12:30:00Z' }, { title: 'C', start: '2026-12-24T09:00:00Z', end: '2026-12-24T10:00:00Z' },
    { title: 'Declined', start: '2026-12-24T09:00:00Z', end: '2026-12-24T19:00:00Z', no: true }, { title: 'Last week', start: '2026-12-20T09:00:00Z', end: '2026-12-20T10:00:00Z' }, { title: 'Dinner', start: '2026-12-27T18:00:00Z', end: '2026-12-27T20:00:00Z' }
  ];
  const step = (min, line, stop) => ({ legs: [{ steps: [{ travel_mode: 'WALKING' }, { transit_details: { departure_time: { value: Date.parse(T) / 1000 + min * 60 }, line: { short_name: line }, departure_stop: { name: stop } } }] }] });
  const routes = [step(24, '17', 'Rondo ONZ'), step(12, '4', 'Centrum'), step(12, '4', 'Centrum'), { legs: [{ steps: [{ travel_mode: 'WALKING' }] }] }];

  // --- calendar and Maps
  let w = world(T, { events, routes, groups: [] });
  both(w, 'smieci', {}, { title: 'Wywóz śmieci', value: 'dziś', text: 'Plastik i papier' }, { title: 'Trash collection', value: 'today', text: 'Garbage' }, 1);
  w.now = '2026-12-23T10:00:00Z'; both(w, 'smieci', {}, { value: 'jutro', text: 'Śmieci zmieszane' }, { value: 'tomorrow', text: 'Recycling and glass bins' });
  w.now = '2026-12-25T10:00:00Z'; both(w, 'smieci', {}, null, null); w.now = T;
  both(w, 'urodziny', {}, { title: 'Urodziny', value: 4, unit: 'dni', text: 'Ania Nowak, Urodziny Olka' }, { title: 'Birthday', value: 4, unit: 'days' }, 1);
  { const v = world('2026-12-28T07:30:00Z', { events, groups: [] }); both(v, 'urodziny', {}, undefined, { value: 2, unit: 'days', text: 'Birthday: Kate' }, 1); } both(w, 'urodziny', { dni: 3 }, null, null);
  both(w, 'odliczanie', {}, { value: 23, unit: 'dni', text: 'Urlop, 15 stycznia' }, { title: 'Countdown', value: 23, unit: 'days', text: 'Holiday in Cadiz, Jan 15' }, 1);
  w.now = '2027-01-17T09:00:00Z'; both(w, 'odliczanie', {}, { value: 'trwa', text: 'Urlop' }, null); w.now = T;
  both(w, 'tydzien', {}, { title: 'Tydzień spotkań', value: 8.5 - 2, unit: 'h', mark: 2, text: 'najwięcej: poniedziałek 3,5 h' }, { text: 'busiest: Monday 3.5 h', chart: [3.5, 0, 0, 1, 0, 0, 2] }, 1);
  both(w, 'odjazdy', { skad: 'A', dokad: 'B' }, { title: 'Odjazd: 4', value: '8:42', text: 'Centrum. Potem 8:54 (17) · Google Maps' }, { title: 'Departure: 4', text: 'Centrum. Then 8:54 (17) · Google Maps' }, 1);
  w.now = '2026-12-23T22:00:00Z'; both(w, 'odjazdy', { skad: 'A', dokad: 'B' }, null, null);

  // --- open data
  w = world(T, { groups: ['NET'] });
  const imgw = o => ({ nazwa_zdarzenia: 'silny wiatr', stopien: '1', obowiazuje_od: '2026-12-23 20:00:00', obowiazuje_do: '2026-12-24 08:00:00', teryt: ['1465', '1408'], ...o });
  w.net = { warningsmeteo: [imgw(), imgw({ stopien: '2', nazwa_zdarzenia: 'Oblodzenie', obowiazuje_od: '2026-12-22 20:00:00' }), imgw({ teryt: ['0201'], stopien: '3' })] };
  both(w, 'ostrzezenia', { kraj: 'PL' }, { title: 'Ostrzeżenie', value: 2, unit: 'stopień', text: 'Oblodzenie do czw 8:00 i jeszcze 1' }, { unit: 'level', text: 'Oblodzenie until Thu 8:00 and 1 more' }, 1);
  w.net.warningsmeteo = [imgw()]; both(w, 'ostrzezenia', { kraj: 'PL' }, { value: 1, text: 'Silny wiatr od 20:00 do czw 8:00' }); w.net.warningsmeteo = { status: false }; both(w, 'ostrzezenia', { kraj: 'PL' }, null, null);
  const alert = o => ({ properties: { status: 'Actual', severity: 'Moderate', event: 'Wind Advisory', onset: '2026-12-24T01:00:00-05:00', ends: '2026-12-24T17:00:00-05:00', ...o } });
  const us = world(T, { groups: ['NET'], tz: 'America/New_York' });
  us.net = { 'api.weather.gov/alerts/active?point=52.23,21.01': { features: [alert(), alert({ severity: 'Severe', event: 'Flood Watch', onset: '2026-12-22T01:00:00-05:00', ends: null, expires: '2026-12-23T12:00:00-05:00' }), alert({ status: 'Test' }), alert({ ends: '2026-12-22T01:00:00-05:00' })] } };
  both(us, 'ostrzezenia', { kraj: 'US' }, undefined, { title: 'Weather warning', value: 'severe', text: 'Flood Watch until 12:00 and 1 more' }, 1);
  w.net = { 'brightsky.dev/alerts': { alerts: [{ severity: 'minor', event_en: 'frost', onset: '2026-12-23T00:00:00+00:00', expires: '2026-12-23T20:00:00+00:00' }] } }; both(w, 'ostrzezenia', { kraj: 'DE' }, undefined, { value: 'minor', text: 'Frost until 21:00' });
  w.net['brightsky.dev/alerts'].alerts = []; both(w, 'ostrzezenia', { kraj: 'DE' }, null, null); w.net = {}; both(w, 'ostrzezenia', { kraj: 'DE' }, /JSON|Unexpected/);
  const hydro = (level, o = {}) => [{ id_stacji: '1', stacja: 'Inna', rzeka: 'Bug', lat: '52', lon: '21', stan_wody: '10' }, { id_stacji: '152210170', stacja: 'Warszawa-Bulwary', rzeka: 'Wisła', lat: '52.2', lon: '21', stan_wody: level, stan_wody_data_pomiaru: w.now.slice(0, 10) + ' ' + w.now.slice(11, 19), stan_ostrzegawczy: '700', stan_alarmowy: '750', ...o }];
  for (let h = 0; h < 30; h++) { w.now = new Date(Date.parse(T) + h * 36e5).toISOString().slice(0, 19) + 'Z'; w.net = { '/hydro': hydro(String(690 + h * 2)) }; both(w, 'rzeka', {}, h ? h > 5 ? { mark: Math.min(h, 23), warn: 700 } : {} : { value: 690, text: 'zmianę pokażę później' }); }
  both(w, 'rzeka', {}, { title: 'Wisła', value: 748, unit: 'cm', text: 'Ostrzeżenie, +46 cm w 23 h' }, { title: 'Wisła', text: 'Warning, +46 cm in 23 h' }, 1);
  w.net = { '/hydro': hydro(null) }; both(w, 'rzeka', {}, null, null); w.net = { '/hydro': hydro('5').slice(0, 1) }; both(w, 'rzeka', {}, /nie ma takiej stacji; najbliższe: Inna/, /no such station; the nearest: Inna/);
  w.now = T;
  const quake = (mag, h, place) => ({ properties: { mag, place, time: Date.parse(T) - h * 36e5 } });
  w.net = { 'maxradiuskm=300&minmagnitude=3&starttime=2026-12-22T07:00:00': { features: [quake(4.5, 3, '20 km SE of Ōfunato, Japan'), quake(3.1, 1, 'x')] } };
  both(w, 'trzesienia', {}, { title: 'Trzęsienie ziemi', value: '4,5', text: '20 km SE of Ofunato, Japan, 3 h temu (2 w 24 h)' }, { title: 'Earthquake', value: '4.5', unit: 'magnitude', text: '20 km SE of Ofunato, Japan, 3 h ago (2 in 24 h)' }, 1);
  w.net = { usgs: { features: [] } }; both(w, 'trzesienia', {}, null, null);
  const info = { data: { stations: [{ station_id: 'a', name: [{ text: 'Café Square', language: 'en' }], lat: 52.231, lon: 21.01 }, { station_id: 'b', name: 'Station B', lat: 52.235, lon: 21.01 }] } };
  const feeds = [{ name: 'station_information', url: 'https://x/info' }, { name: 'station_status', url: 'https://x/status' }];
  w.net = { 'gbfs.json': { data: { feeds } }, 'x/info': info, 'x/status': { data: { stations: [{ station_id: 'a', num_vehicles_available: 0, is_renting: true }, { station_id: 'b', num_bikes_available: 7 }] } } };
  both(w, 'rowery', {}, { title: 'Rowery miejskie', value: 0, unit: 'rowerów', text: 'Cafe Square. Najbliżej: Station B (7)' }, { value: 0, unit: 'bikes', text: 'Cafe Square. Nearest: Station B (7)' });
  w.net['gbfs.json'] = { data: { de: { feeds } } }; w.net['x/status'].data.stations[0].num_vehicles_available = 3;
  both(w, 'rowery', {}, { value: 3, unit: 'rowery', text: 'Cafe Square, 110 m stąd' }, { unit: 'bikes', text: 'Cafe Square, 110 m away' }, 1);
  w.net['x/status'].data.stations[0].num_vehicles_available = 1; both(w, 'rowery', {}, { unit: 'rower' }, { unit: 'bike' }); w.net = {}; both(w, 'rowery', {}, /./, /./);
  w.net = { 'gbfs.json': { data: { feeds } }, 'x/info': { data: { stations: [{ station_id: 'a', name: 'Far', lat: 50, lon: 20 }] } }, 'x/status': { data: { stations: [{ station_id: 'a', num_bikes_available: 2 }] } } }; both(w, 'rowery', {}, null, null);

  // --- Gmail
  const ip = '"InPost" <info@inpost.pl>', code = '620000000000000000000001', code2 = '620000000000000000000002';
  w = world(T, {
    groups: ['GMAIL'], parcels: [
      { subject: 'Paczka już do Ciebie jedzie', body: 'numer ' + code, date: day(3), from: ip }, { subject: 'Twoja paczka czeka na odbiór', body: 'numer ' + code + ' kod odbioru 123456, po odebraniu oceń nas', date: day(1), from: ip },
      { subject: 'Paczka czeka na odbiór', body: code2, date: day(2), from: ip }, { subject: 'Paczka została odebrana', body: code2, date: day(1), from: ip },
      { subject: 'Dziś doręczymy Twoją przesyłkę', body: '12345678901234', date: day(0, 6), from: 'DPD Polska <no-reply@dpd.com.pl>' }, { subject: 'Promocja', body: 'Rabat na nadanie', date: day(0, 5), from: ip }],
    bills: [
      { subject: 'Faktura za prąd', body: 'Kwota do zapłaty: 1 214,50 zł\nTermin płatności: 30.12.2026', from: 'PGE <f@pge.pl>', date: day(5) }, { subject: 'Internet', body: 'Do zapłaty 60.00 PLN, termin płatności 2 stycznia 2027', from: 'Orange <x@orange.pl>', date: day(4) },
      { subject: 'Stara', body: 'termin płatności: 2026-11-01, do zapłaty 10,00 zł', from: 'X <x@x.pl>', date: day(40) }, { subject: 'Bez terminu', body: 'cześć', from: 'Y <y@y.pl>', date: day(1) }]
  });
  both(w, 'paczki', {}, { title: 'Paczki', value: 1, unit: 'do odbioru', text: 'InPost, od wczoraj. Dziś u kuriera: DPD Polska' }, undefined, 1); check(!/123456/.test(JSON.stringify(previews.pl.paczki)), 'paczki: a pickup code on the screen');
  both(w, 'rachunki', {}, { title: 'Do zapłaty', value: 7, unit: 'dni', text: 'PGE, 1 214,50 zł i jeszcze 1' }, undefined, 1); w.now = '2026-12-31T08:00:00Z'; both(w, 'rachunki', {}, { title: 'Po terminie', value: 1, unit: 'dzień temu' }, { title: 'Bill overdue', unit: 'day ago' }); w.now = T;
  w.parcels = [{ subject: 'Your package is ready for pickup', body: '1Z999AA10123456784', date: day(2), from: 'UPS <a@ups.com>' }, { subject: 'Out for delivery', body: 'tracking 123456789012', date: day(0, 5), from: 'FedEx <a@fedex.com>' }, { subject: 'Delivered: your parcel', body: 'JD000123456789012', date: day(1), from: 'DHL <a@dhl.com>' }];
  w.bills = [{ subject: 'Your bill', body: 'Amount due: £1,214.50\nPayment due by December 30, 2026', from: 'Energy Co <a@b.c>', date: day(4) }, { subject: 'Water', body: 'Total $20.00 due on 05/01/2027', from: 'Water <a@b.c>', date: day(4) }, { subject: 'Net', body: 'Balance due 30.00 EUR. Pay by 2nd January 2027', from: 'Net <a@b.c>', date: day(4) }];
  both(w, 'paczki', {}, undefined, { title: 'Parcels', value: 1, unit: 'to collect', text: 'UPS, waiting 2 days. Out for delivery: FedEx' }, 1);
  both(w, 'rachunki', {}, undefined, { title: 'Bill to pay', value: 7, unit: 'days', text: 'Energy Co, GBP 1,214.50 and 2 more' }, 1); both(w, 'rachunki', { data: 'md' }, undefined, { text: 'Energy Co, GBP 1,214.50 and 1 more' });
  w.parcels = [w.parcels[1]]; both(w, 'paczki', {}, { title: 'Paczka', value: 'dziś' }, { title: 'Parcel', value: 'today', text: 'Out for delivery: FedEx' }); w.parcels = []; w.bills = null; both(w, 'paczki', {}, null, null); both(w, 'rachunki', {}, /nie ma etykiety Rachunki/, /no Gmail label Bills/);

  // --- Google Sheets, Drive, YouTube
  const D = n => new Date(Date.parse('2026-12-23T00:00:00+01:00') - n * 864e5), head = ['Data', 'x'], budget = [head, [D(30), 999], [D(3), 100.5], [D(0), '49,50'], ['note', 5], ['', '']];
  w = world(T, { groups: ['SHEETS'], props: { arkusz: 'id' }, tabs: {
    'Budżet': budget, Habit: [head, [D(1), ''], [D(2), ''], [D(3), ''], [D(5), '']], Waga: [head, ...Array(40).fill(0).map((_, i) => [D(40 - i), 80 - i * 0.1])],
    Akcje: [head, ['WSE:PKO', 'PKO BP', 87.42, 1.234, 'PLN'], ['WSE:CDR', 'CD Projekt', 210.5, -0.51, 'PLN'], ['WSE:X', 'X', '#N/A', '', '']] } });
  both(w, 'budzet', {}, { title: 'Budżet: zostało', value: 1850, unit: 'zł', text: '205 zł dziennie do końca mies.', chart: [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 100.5, 0, 0, 49.5], mark: 13 }, { title: 'Budget left', text: '205 EUR a day until month end' }, 1);
  both(w, 'budzet', { kwota: '100' }, { title: 'Ponad budżet', value: 50, text: 'wydane 150 z 100 zł' }, { title: 'Over budget', text: 'spent 150 of 100 EUR' });
  both(w, 'nawyk', {}, { title: 'Ćwiczenia', value: 3, unit: 'dni z rzędu', text: 'dziś jeszcze nie', chart: [0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 1, 1, 1, 0] }, { title: 'Exercise', unit: 'days in a row', text: 'not yet today' }, 1);
  both(w, 'waga', {}, { title: 'Waga', value: 76.1, unit: 'kg', text: '−3 kg od 22 listopada', mark: 23 }, { title: 'Weight', text: '−3 kg since Nov 22' }, 1);
  both(w, 'akcje', {}, { title: 'PKO BP', value: 87.42, unit: 'PLN', text: 'dziś +1,2% · CD Projekt −0,5%' }, { text: 'today +1.2% · CD Projekt −0.5%' }, 1);
  w.tabs.Habit = [head]; both(w, 'nawyk', {}, null, null); delete w.tabs.Waga; both(w, 'waga', {}, /nie ma zakładki Waga/, /no tab Weight/); both(w, 'waga', { arkusz: 'xyz' }, /wklej adres arkusza/, /paste the spreadsheet address/);
  w.props = {}; both(w, 'akcje', {}, /uruchom funkcję authorize/, /run the authorize function/); both(w, 'budzet', { arkusz: 'https://docs.google.com/spreadsheets/d/1234567890abcdefghijklmnopqrstuvwxyz/edit#gid=0' }, { value: 1850 }, {});
  for (const locale of ['pl', 'en']) {   // "authorize" makes the spreadsheet once
    w = world(T, { groups: ['SHEETS'], locale }); w.auth(); check(w.props.arkusz === 'new' && Object.keys(w.created.tabs).join() === (locale === 'pl' ? 'Budżet,Nawyk,Waga,Akcje' : 'Budget,Habit,Weight,Stocks') && w.formulas.length === 3, 'spreadsheet: ' + JSON.stringify(w.created));
    w.created = null; w.auth(); check(!w.created, 'the second "authorize" must not make another spreadsheet');
  }
  w = world(T, { groups: ['DRIVE'], quota: { limit: String(15 * G), usage: String(12.4 * G) } });
  both(w, 'dysk', {}, { value: '12,4', unit: 'z 15 GB', text: 'Zajęte 82%: Dysk, Gmail i Zdjęcia' }, { value: '12.4', unit: 'of 15 GB', text: '82% used: Drive, Gmail and Photos' }, 1); w.quota.usage = '5'; both(w, 'dysk', {}, null, null); w.quota = { usage: '5' }; both(w, 'dysk', {}, null, null);
  w = world(T, { groups: ['YOUTUBE'], channel: { id: 'UC1', snippet: { title: 'Mój kanał 🎬' }, statistics: { viewCount: '1000', subscriberCount: '12345' } } });
  both(w, 'youtube', {}, { title: 'Mój kanał', value: '12,3 tys.', unit: 'subskrypcji', text: 'wyświetleń: 1000' }, { value: '12.3K', unit: 'subscribers', text: 'views: 1000' });
  for (let i = 1; i < 20; i++) { w.channel.statistics.viewCount = String(1000 + i * i * 10); w.now = new Date(Date.parse(T) + i * 864e5).toISOString(); both(w, 'youtube', {}, i > 2 ? { mark: Math.min(i, 14) - 1, text: 'dziś wyświetleń: ' + (2 * i - 1) * 10 } : {}, {}, i === 19); }

  // --- engine: cache, failures, many cards, a card the script does not know, scripts without the unused parts
  const net = { warningsmeteo: [imgw()], usgs: { features: [quake(4.5, 3, 'x')] } };
  w = world(T, { events, net });
  const ids = ['ostrzezenia~{"kraj":"PL","powiat":"1465"}', 'smieci~' + JSON.stringify(settings(all.smieci, 'pl')), 'trzesienia~{"km":300,"sila":3}'];
  let r = w.ask(ids, 'pl'); check(r.length === 3 && r.every(x => x.value !== undefined), 'three cards: ' + JSON.stringify(r));
  const asked = w.fetched.length; w.now = '2026-12-23T07:40:00Z'; w.ask(ids, 'pl'); check(w.fetched.length === asked, 'the second request should use the cache');
  check(w.ask([ids[0].replace('1465', '0264')], 'pl')[0].hide, 'changed settings work at once'); check(w.ask([ids[0]], 'en')[0].title === 'Weather warning', 'a changed language works at once');
  w.net = {}; w.now = '2026-12-23T07:50:00Z'; r = w.ask(ids, 'pl'); check(w.fetched.length > asked && r[0].value === 1, 'after a failure the previous card stays');
  w.dns = true; w.now = '2026-12-23T07:55:00Z'; r = w.ask(ids, 'pl'); check(r.length === 3 && r[0].value === 1 && !r[1].error, 'an error of fetchAll must not take the other cards');
  w.now = '2026-12-23T09:30:00Z'; r = w.ask(ids, 'pl'); check(/brak odpowiedzi/.test(r[0].error) && !r[1].error, 'after a long failure: an error instead of an old card: ' + JSON.stringify(r));
  check(!w.ask(['new-card'], 'pl').length, 'an unknown card gets no answer'); r = w.ask(['smieci~{bad'], 'pl'); check(r[0].error && r[0].error.length <= 160, 'broken settings');
  const uses = { NET: 'UrlFetchApp', GMAIL: 'GmailApp', SHEETS: 'SpreadsheetApp', DRIVE: 'Drive.', YOUTUBE: 'YouTube.' };
  [[], ...Object.keys(uses).map(x => [x]), Object.keys(uses)].forEach(groups => {
    const s = compose(groups); Object.keys(uses).forEach(k => check(s.includes(uses[k]) === groups.includes(k), `script for [${groups}] and ${uses[k]}`)); check(!/\/\/[A-Z]+\{|\/\/\}/.test(s), 'marks left in the script');
    const v = world(T, { events, groups, tabs: { Budget: budget }, props: { arkusz: 'id' }, parcels: [], quota: {}, channel: {} }); v.auth(); same(v.one('smieci', {}), { value: 'dziś' }, 'script for [' + groups + ']');
  });
  Object.keys(all).forEach(id => ['pl', 'en'].forEach(l => check(tested.has(id + l), id + ' has no test (' + l + ')')));
  check(Object.keys(all).every(id => new RegExp('^    ' + id + ': \\{', 'm').test(GS)), 'every Google module has its card in google.gs');
  if (OUT) for (const [lang, l] of Object.entries(previews)) for (const [id, x] of Object.entries(l)) fs.writeFileSync(path.join(OUT, id + '.' + lang + '.json'), JSON.stringify(x));
  finish('Google cards');
}
