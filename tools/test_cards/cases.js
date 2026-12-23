// Przypadki do test.js: dane próbne w formacie sprawdzonym na prawdziwych serwisach (LIVE=1); usługi Google według dokumentacji.
module.exports = ({ world, check, format }) => {
  const same = (got, want, what) => Object.keys(want).forEach(k => check(JSON.stringify(got && got[k]) === JSON.stringify(want[k]), `${what} ${k}: jest ${JSON.stringify(got && got[k])}, ma być ${JSON.stringify(want[k])}`));
  const one = (w, name, want, t) => { w.cache = {}; const r = w.run([name], t)[0]; if (want === null) check(!r, `${name}: miało nie być karty, jest ${JSON.stringify(r)}`); else same(r, want, name); return r; };
  const error = (w, name, re) => { w.cache = {}; w.log.length = 0; const r = w.run([name]); check(!r.length && w.log.some(x => re.test(x)), `${name}: brak błędu ${re}: ${w.log.join(' ')}`); };
  const T = '2026-12-23T07:30:00Z';      // środa, 8:30 w Warszawie, 7:30 w Londynie
  const events = [
    { title: '🗑 Plastik i papier', day: '2026-12-23' }, { title: 'Śmieci zmieszane', day: '2026-12-24' }, { title: 'Recycling and glass bins', day: '2026-12-24' }, { title: 'Garbage', day: '2026-12-23' },
    { title: 'Ania Nowak', day: '2026-12-27', birthday: true }, { title: 'Urodziny / birthday: Olek', day: '2026-12-27' }, { title: 'Kolacja', start: '2026-12-27T18:00:00Z', end: '2026-12-27T20:00:00Z' },
    { title: 'Urlop #Odlicz', day: '2027-01-15', len: 7 }, { title: 'Holiday in Cádiz', text: 'see #countdown', start: '2027-01-15T06:00:00Z', end: '2027-01-15T10:00:00Z' }, { title: 'Odliczanie bez znacznika', day: '2026-12-25' },
    { title: 'A', start: '2026-12-21T09:00:00Z', end: '2026-12-21T11:00:00Z' }, { title: 'B', start: '2026-12-21T10:00:00Z', end: '2026-12-21T12:30:00Z' }, { title: 'C', start: '2026-12-24T09:00:00Z', end: '2026-12-24T10:00:00Z' },
    { title: 'Odrzucone', start: '2026-12-24T09:00:00Z', end: '2026-12-24T19:00:00Z', no: true }, { title: 'Poprzedni tydzień', start: '2026-12-20T09:00:00Z', end: '2026-12-20T10:00:00Z' }
  ];
  const step = (min, line, stop) => ({ legs: [{ steps: [{ travel_mode: 'WALKING' }, { transit_details: { departure_time: { value: Date.parse(T) / 1000 + min * 60 }, line: { short_name: line }, departure_stop: { name: stop } } }] }] });
  const routes = [step(24, '17', 'Rondo ONZ'), step(12, '4', 'Centrum'), step(12, '4', 'Centrum'), { legs: [{ steps: [{ travel_mode: 'WALKING' }] }] }];
  const day = (n, h = 12) => new Date(Date.UTC(2026, 11, 23 - n, h)), G = 1073741824;

  // --- Polskie
  let w = world('pl', T, { events, routes });
  one(w, 'smieci', { title: 'Wywóz śmieci', value: 'dziś', text: 'Plastik i papier' });
  one(w, 'smieci', { value: 'jutro', text: 'Śmieci zmieszane' }, '2026-12-23T10:00:00Z');
  one(w, 'smieci', null, '2026-12-25T10:00:00Z'); w.now = T;
  one(w, 'urodziny', { value: 4, unit: 'dni', text: 'Ania Nowak, Urodziny / birthday: Olek' });
  one(w, 'urodziny', { value: 'jutro' }, '2026-12-26T23:30:00Z'.replace('26T23', '26T20')); w.now = T;
  one(w, 'odliczanie', { value: 23, unit: 'dni', text: 'Urlop, 15 stycznia' });
  one(w, 'odliczanie', { value: 'trwa', text: 'Urlop' }, '2027-01-17T09:00:00Z'); w.now = T;
  one(w, 'tydzien', { title: 'Tydzień spotkań', value: 6.5, unit: 'h', chart: [3.5, 0, 0, 1, 0, 0, 2], mark: 2, text: 'najwięcej: poniedziałek 3,5 h' });
  error(w, 'odjazdy', /ustaw adresy/);
  w = world('pl', T, { routes, edit: [["skad: '', dokad: ''", "skad: 'A', dokad: 'B'"]] });
  one(w, 'odjazdy', { title: 'Odjazd: 4', value: '8:42', text: 'Centrum. Potem 8:54 (17) · Mapy Google' });
  one(w, 'odjazdy', null, '2026-12-23T22:00:00Z');

  // ceny za 15 minut w EUR/MWh; doba w Warszawie zaczyna się o 23:00 UTC, kurs 4 zł, więc 100 EUR/MWh = 40 gr/kWh
  const ceny = f => ({ 'energy-charts': { unix_seconds: Array(96).fill(0).map((_, i) => Date.parse('2026-12-22T23:00:00Z') / 1000 + i * 900), price: Array(96).fill(0).map((_, i) => f(Math.floor(i / 4))) }, frankfurter: { rates: { PLN: 4 } } });
  w = world('pl', T); const net = (k, v) => { w.net = { [k]: v }; };
  w.net = ceny(h => h >= 16 && h < 19 ? 200 : h === 12 ? 20 : 100); one(w, 'oszczedzaj', { title: 'Oszczędzaj prąd', value: '16-19', text: 'Odłóż pranie i zmywarkę na później. Dobra pora: 12-13' });
  one(w, 'prad', { title: 'Prąd teraz', value: 40, unit: 'gr/kWh', mark: 8, text: 'najtaniej 11:00–13:00' });
  w.net = ceny(h => h >= 10 && h < 14 ? -5 : 100); one(w, 'oszczedzaj', { title: 'Tani prąd', value: '10-14' });
  w.net = ceny(h => h < 7 ? 300 : 100); one(w, 'oszczedzaj', null); w.net = ceny(() => null); one(w, 'oszczedzaj', null); one(w, 'prad', null);
  const hydro = (stan, o = {}) => [{ id_stacji: '1', stacja: 'Inna', rzeka: 'Bug', lat: '52', lon: '21', stan_wody: '10' }, { id_stacji: '152210170', stacja: 'Warszawa - Bulwary'.replace(' - ', '-'), rzeka: 'Wisła', lat: '52.2', lon: '21', stan_wody: stan, stan_wody_data_pomiaru: w.now.slice(0, 10) + ' ' + w.now.slice(11, 19), stan_ostrzegawczy: '700', stan_alarmowy: '750', ...o }];
  for (let h = 0; h < 30; h++) { w.now = new Date(Date.parse(T) + h * 36e5).toISOString().slice(0, 19) + 'Z'; net('/hydro', hydro(String(690 + h * 2))); one(w, 'rzeka', h ? h > 5 ? { mark: Math.min(h, 23), warn: 700 } : {} : { value: 690, text: 'zmianę pokażę później' }); }
  one(w, 'rzeka', { title: 'Wisła', value: 748, unit: 'cm', text: 'Ostrzeżenie, +46 cm w 23 h' });
  net('/hydro', hydro(null)); one(w, 'rzeka', null);
  net('/hydro', [{ id_stacji: '1', stacja: 'Inna', rzeka: 'Bug', lat: '52', lon: '21' }]); error(w, 'rzeka', /najbliższe: Inna \(Bug\)/);

  const ip = '"InPost" <info@inpost.pl>', code = '620000000000000000000001', code2 = '620000000000000000000002';
  w = world('pl', T, { parcels: [
    { subject: 'Paczka już do Ciebie jedzie', body: 'numer ' + code, date: day(3), from: ip }, { subject: 'Twoja paczka czeka na odbiór', body: 'numer ' + code + ' kod odbioru 123456, po odebraniu oceń nas', date: day(1), from: ip },
    { subject: 'Paczka czeka na odbiór', body: code2, date: day(2), from: ip }, { subject: 'Paczka została odebrana', body: code2, date: day(1), from: ip },
    { subject: 'Dziś doręczymy Twoją przesyłkę', body: '12345678901234', date: day(0, 6), from: 'DPD Polska <no-reply@dpd.com.pl>' }, { subject: 'Promocja', body: 'Rabat na nadanie', date: day(0, 5), from: ip }
  ], bills: [
    { subject: 'Faktura za prąd', body: 'Kwota do zapłaty: 1 214,50 zł\nTermin płatności: 30.12.2026', from: 'PGE <f@pge.pl>', date: day(5) }, { subject: 'Internet', body: 'Do zapłaty 60.00 PLN, termin płatności 2 stycznia 2027', from: 'Orange <x@orange.pl>', date: day(4) },
    { subject: 'Stara', body: 'termin płatności: 2026-11-01, do zapłaty 10,00 zł', from: 'X <x@x.pl>', date: day(40) }, { subject: 'Bez terminu', body: 'cześć', from: 'Y <y@y.pl>', date: day(1) }
  ] });
  const p = one(w, 'paczki', { value: 1, unit: 'do odbioru', text: 'InPost, od wczoraj. Dziś u kuriera: DPD Polska' }); check(!/123456/.test(JSON.stringify(p)), 'paczki: kod odbioru na ekranie');
  one(w, 'rachunki', { title: 'Do zapłaty', value: 7, unit: 'dni', text: 'PGE, 1214,50 zł i 1 kolejne' });
  one(w, 'rachunki', { title: 'Po terminie', value: 1, unit: 'dzień temu' }, '2026-12-31T08:00:00Z'); w.now = T;
  w.parcels = [{ subject: 'Dziś doręczymy Twoją przesyłkę', date: day(0, 6), from: 'DPD <d@dpd.com.pl>' }]; one(w, 'paczki', { value: 'dziś', text: 'Dziś u kuriera: DPD' });
  w.parcels = []; one(w, 'paczki', null); w.bills = null; error(w, 'rachunki', /nie ma etykiety/);

  const D = n => new Date(Date.parse('2026-12-23T00:00:00+01:00') - n * 864e5), head = ['Data', 'x'];
  w = world('pl', T, { props: { arkusz: 'id' }, tabs: {
    'Budżet': [head, [D(30), 999], [D(3), 100.5], [D(0), '49,50'], ['notatka', 5], ['', '']], 'Nawyk': [head, [D(1), ''], [D(2), ''], [D(3), ''], [D(5), '']],
    'Waga': [head, ...Array(40).fill(0).map((_, i) => [D(40 - i), 80 - i * 0.1])], 'Akcje': [head, ['WSE:PKO', 'PKO BP', 87.42, 1.234, 'PLN'], ['WSE:CDR', 'CD Projekt', 210.5, -0.51, 'PLN'], ['WSE:X', 'X', '#N/A', '', '']] } });
  one(w, 'budzet', { title: 'Budżet: zostało', value: 1850, unit: 'zł', text: '205 zł dziennie do końca mies.', chart: [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 100.5, 0, 0, 49.5], mark: 13 });
  one(w, 'nawyk', { value: 3, unit: 'dni z rzędu', text: 'dziś jeszcze nie', chart: [0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 1, 1, 1, 0] });
  one(w, 'waga', { value: 76.1, unit: 'kg', text: '−3 kg od 22 listopada', mark: 23 });
  one(w, 'akcje', { title: 'PKO BP', value: 87.42, unit: 'PLN', text: 'dziś +1,2% · CD Projekt −0,5%' });
  w.tabs['Budżet'] = [head]; one(w, 'budzet', { value: 2000 }); w.tabs['Nawyk'] = [head]; one(w, 'nawyk', null); delete w.tabs['Waga']; error(w, 'waga', /nie ma zakładki Waga/); w.props = {}; error(w, 'akcje', /przygotujArkusz/);
  w = world('pl', T, { quota: { limit: String(15 * G), usage: String(12.4 * G) } }); one(w, 'dysk', { value: '12,4', unit: 'z 15 GB', text: 'Zajęte 82%: Dysk, Gmail i Zdjęcia' }); w.quota.usage = '5'; one(w, 'dysk', null); w.quota = { usage: '5' }; one(w, 'dysk', null);
  w = world('pl', T, { channel: { snippet: { title: 'Mój kanał 🎬' }, statistics: { viewCount: '1000', subscriberCount: '12345' } } });
  one(w, 'youtube', { title: 'Mój kanał', value: '12,3 tys.', unit: 'subskrypcji', text: 'wyświetleń: 1000' });
  for (let i = 1; i < 20; i++) { w.channel.statistics.viewCount = String(1000 + i * i * 10); w.now = new Date(Date.parse(T) + i * 864e5).toISOString(); one(w, 'youtube', i > 2 ? { mark: Math.min(i, 14) - 1, text: 'dziś wyświetleń: ' + (2 * i - 1) * 10 } : {}); }

  w = world('pl', T); one(w, 'imieniny', { title: 'Imieniny', value: 'Wiktoria', text: 'Sławomir, Sławomira. Jutro: Adam, Ewa, Grzegorz' });
  one(w, 'imieniny', { value: 'Maria Magdalena', text: 'Bolesława. Jutro: Bogna' }, '2027-07-22T10:00:00Z'); one(w, 'imieniny', { value: 'Sylwester', text: 'Melania, Sebastian. Jutro: Mieczysław, Mieczysława, Mieszko' }, '2026-12-31T22:59:00Z');
  for (let i = 0; i < 366; i++) { const r = one(w, 'imieniny', { title: 'Imieniny' }, new Date(Date.UTC(2028, 0, 1 + i, 9)).toISOString()); check(/^\p{Lu}\p{Ll}+( \p{Lu}\p{Ll}+)?$/u.test(r.value) && /^((\p{Lu}\p{Ll}+(, |\. ))*)Jutro: \p{Lu}[\p{L}, ]+$/u.test(r.text), 'imieniny ' + w.now + ': ' + r.value + ' / ' + r.text); }

  // --- Pogoda, prąd i sklepy
  const weather = f => u => { const b = Date.parse(u.match(/&date=([\d-]+)/)[1] + 'T00:00:00Z'), tz = decodeURIComponent(u.match(/tz=(.*)/)[1]); return { weather: Array(90).fill(0).map((_, i) => { const d = new Date(b + (i - 14) * 36e5); return { timestamp: format(d, tz, "yyyy-MM-dd'T'HH") + ':00:00+00:00', condition: 'dry', precipitation: 0, cloud_cover: 90, ...f(Number(format(d, tz, 'H'))) }; }) }; };
  w = world('pl', T); w.net = { brightsky: weather(() => ({ temperature: 2, dew_point: 1, cloud_cover: 10 })) }; one(w, 'szyby', { title: 'Szyby dziś rano', value: 2, text: 'Szron: wyjdź 5 minut wcześniej' });
  w.net = { brightsky: weather(h => ({ temperature: -1, dew_point: -2, precipitation: h === 4 ? 2.5 : 0, condition: h === 4 ? 'snow' : 'dry' })) }; one(w, 'szyby', { title: 'Szyby jutro rano', value: -1, text: 'Śnieg: ok. 3 cm do odśnieżenia' }, '2026-12-23T19:00:00Z'); one(w, 'pranie', { title: 'Pranie jutro', value: 'nie', text: 'za zimno' });
  w.net = { brightsky: weather(h => ({ temperature: 20, dew_point: 8, precipitation: h === 15 ? 1 : 0 })) }; one(w, 'szyby', null); one(w, 'pranie', { title: 'Pranie na dworze', value: '9-14', text: 'słupki: tempo schnięcia' }, '2026-12-23T08:10:00Z');
  const imgw = o => ({ nazwa_zdarzenia: 'Silny wiatr', stopien: '1', obowiazuje_od: '2026-12-23 20:00:00', obowiazuje_do: '2026-12-24 08:00:00', teryt: ['1465', '1408'], ...o });
  w.net = { warningsmeteo: [imgw(), imgw({ stopien: '2', nazwa_zdarzenia: 'Oblodzenie', obowiazuje_od: '2026-12-22 20:00:00' }), imgw({ teryt: ['0201'], stopien: '3' })] }; const o = one(w, 'ostrzezenia', { value: '2', unit: 'stopień' }); check(/^Oblodzenie do .* i 1 inne$/.test(o.text), 'ostrzezenia: ' + o.text);
  w.net = { warningsmeteo: { status: false } }; one(w, 'ostrzezenia', null);
  one(w, 'sklepy', { value: 'zamknięte', text: 'Handlowa: 31 stycznia. Święto: czwartek 24 grudnia.' }); one(w, 'sklepy', { value: 'otwarte' }, '2026-12-17T10:00:00Z');

  // --- Angielskie
  w = world('en', T, { events, routes, edit: [["from: '', to: ''", "from: 'A', to: 'B'"]] });
  one(w, 'trash', { title: 'Trash collection', value: 'today', text: 'Garbage' }); one(w, 'trash', { value: 'tomorrow', text: 'Recycling and glass bins' }, '2026-12-23T12:00:00Z'); w.now = T;
  one(w, 'birthdays', { value: 4, unit: 'days', text: 'Ania Nowak, Urodziny / birthday: Olek' }); one(w, 'countdown', { value: 23, unit: 'days', text: 'Holiday in Cadiz, Jan 15' });
  one(w, 'week', { value: 6.5, unit: 'h', chart: [3.5, 0, 0, 1, 0, 0, 2], mark: 2, text: 'busiest: Monday, 3.5 h' }); one(w, 'departures', { title: 'Departure: 4', value: '7:42', text: 'Centrum. Then 7:54 (17) · Google Maps' });
  w = world('en', T, { tz: 'America/New_York', routes, edit: [["from: '', to: '', start: 6", "from: 'A', to: 'B', start: 0"], ['CLOCK_24H = true', 'CLOCK_24H = false'], ["COUNTRY = 'GB'", "COUNTRY = 'US'"], ['IMPERIAL = false', 'IMPERIAL = true']] });
  one(w, 'departures', { value: '2:42', unit: 'AM', text: 'Centrum. Then 2:54 AM (17) · Google Maps' });
  const alert = (o) => ({ properties: { status: 'Actual', severity: 'Moderate', event: 'Wind Advisory', onset: '2026-12-24T01:00:00-05:00', ends: '2026-12-24T17:00:00-05:00', ...o } });
  w.net = { 'api.weather.gov': { features: [alert(), alert({ severity: 'Severe', event: 'Flood Watch', onset: '2026-12-22T01:00:00-05:00', ends: null, expires: '2026-12-23T12:00:00-05:00' }), alert({ status: 'Test' }), alert({ ends: '2026-12-22T01:00:00-05:00' })] } };
  one(w, 'warnings', { value: 'severe', text: 'Flood Watch until 12:00 PM and 1 more' }); w.net['api.weather.gov'].features = [alert()]; one(w, 'warnings', { value: 'moderate', text: 'Wind Advisory from Thu 1:00 AM until Thu 5:00 PM' }); w.net['api.weather.gov'].features = []; one(w, 'warnings', null);
  w.net = { brightsky: weather(h => ({ temperature: -3, dew_point: -4, precipitation: h === 3 ? 6 : 0, condition: h === 3 ? 'snow' : 'dry' })) }; w.now = '2026-12-23T20:00:00Z';
  one(w, 'frost', { title: 'Car tomorrow', value: 27, unit: '°F', text: 'Snow to clear: about 3 in' }); one(w, 'laundry', { title: 'Laundry outside', value: 'no', text: 'too cold' });
  w.net = { brightsky: weather(h => ({ temperature: 20, dew_point: 8, precipitation: h === 19 ? 1 : 0 })) }; one(w, 'frost', null); one(w, 'laundry', { value: 'no' }, '2026-12-23T21:00:00Z'); one(w, 'laundry', { title: 'Laundry tomorrow', value: '7 AM-6 PM' }, '2026-12-23T23:00:00Z');
  w = world('en', T); w.net = { alerts: { alerts: [] }, nager: [{ date: '2026-12-24', name: 'Regional', global: false }, { date: '2026-12-25', name: 'Christmas Day', global: true }], frankfurter: { rates: { '2026-11-20': { USD: 1.1, GBP: 0.84 }, '2026-12-22': { USD: 1.069, GBP: 0.8361 } } } };
  one(w, 'warnings', null); one(w, 'holiday', { value: 2, unit: 'days', text: 'Christmas Day, Fri Dec 25 · long weekend' }); one(w, 'rates', { title: '1 EUR', value: '1.0690', unit: 'USD', text: 'month -2.8% · GBP 0.8361', mark: 1 });
  const price = n => ({ unix_seconds: Array(n).fill(0).map((_, i) => Date.parse('2026-12-23T00:00:00Z') / 1000 + i * 900), price: Array(n).fill(0).map((_, i) => i < 40 ? 200 : i < 60 ? -20 : null) });
  w.net = { 'energy-charts': price(96) }; one(w, 'power', { value: 20, unit: 'ct/kWh', mark: 7, text: 'cheapest 10-12' }); w.net = { 'energy-charts': price(8) }; one(w, 'power', null);
  const quake = (mag, h, place) => ({ properties: { mag, place, time: Date.parse(T) - h * 36e5 } });
  w.net = { usgs: { features: [quake(4.5, 3, '20 km SE of Ōfunato, Japan'), quake(3.1, 1, 'x')] } }; one(w, 'quake', { value: '4.5', unit: 'magnitude', text: '20 km SE of Ofunato, Japan, 3 h ago (2 in 24 h)' }); w.net = { usgs: { features: [] } }; one(w, 'quake', null);
  const kp = v => v.map((x, i) => ({ time_tag: new Date(Date.parse('2026-12-23T00:00:00Z') + i * 108e5).toISOString().slice(0, 19), kp: x })); w.net = { swpc: kp([1, 2, 3, 5.33, 2, 1]) }; one(w, 'aurora', { value: '5.3', unit: 'Kp', text: 'around 9:00, look north' }); w.net = { swpc: kp([1, 2, 3, 4]) }; one(w, 'aurora', null);
  const info = { data: { stations: [{ station_id: 'a', name: [{ text: 'Café Square', language: 'en' }], lat: 51.511, lon: -0.13 }, { station_id: 'b', name: 'Station B', lat: 51.515, lon: -0.13 }] } };
  const feeds = [{ name: 'station_information', url: 'https://x/info' }, { name: 'station_status', url: 'https://x/status' }];
  w.net = { 'gbfs.json': { data: { feeds } }, 'x/info': info, 'x/status': { data: { stations: [{ station_id: 'a', num_vehicles_available: 0, is_renting: true }, { station_id: 'b', num_bikes_available: 7 }] } } };
  one(w, 'bikes', { value: 0, unit: 'bikes', text: 'Cafe Square. Nearest: Station B (7)' });
  w.net['gbfs.json'] = { data: { de: { feeds } } }; w.net['x/status'].data.stations[0].num_vehicles_available = 1; one(w, 'bikes', { value: 1, unit: 'bike', text: 'Cafe Square, 110 m away' }); w.net = {}; error(w, 'bikes', /ERROR bikes/);
  w = world('en', T, { parcels: [{ subject: 'Your package is ready for pickup', body: '1Z999AA10123456784', date: day(2), from: 'UPS <a@ups.com>' }, { subject: 'Out for delivery', body: 'tracking 123456789012', date: day(0, 5), from: 'FedEx <a@fedex.com>' }, { subject: 'Delivered: your parcel', body: 'JD000123456789012', date: day(1), from: 'DHL <a@dhl.com>' }],
    bills: [{ subject: 'Your bill', body: 'Amount due: £1,214.50\nPayment due by December 30, 2026', from: 'Energy Co <a@b.c>', date: day(4) }, { subject: 'Water', body: 'Total $20.00 due on 05/01/2027', from: 'Water <a@b.c>', date: day(4) }, { subject: 'Net', body: 'Balance due 30.00 EUR. Pay by 2nd January 2027', from: 'Net <a@b.c>', date: day(4) }] });
  one(w, 'parcels', { value: 1, unit: 'to collect', text: 'UPS, waiting 2 days. Out for delivery: FedEx' }); one(w, 'bills', { title: 'Bill to pay', value: 7, unit: 'days', text: 'Energy Co, GBP 1,214.50 and 2 more' });
  w = world('en', T, { tz: 'Europe/Warsaw', props: { sheet: 'id' }, quota: { limit: String(15 * G), usage: String(14 * G) }, channel: { snippet: { title: 'My channel' }, statistics: { viewCount: '1500000', hiddenSubscriberCount: true } }, tabs: {
    Budget: [head, [D(3), 100.5], [D(0), '1,049.50']], Habit: [head, [D(0), ''], [D(1), '']], Weight: [head, [D(10), 80], [D(5), 80.4], [D(0), 81]], Stocks: [head, ['NASDAQ:GOOG', 'Alphabet', 187.4251, -1.26, 'USD']] } });
  one(w, 'budget', { title: 'Over budget', value: 150, unit: 'EUR', text: 'spent 1150 of 1000 EUR' }); one(w, 'habit', { value: 2, unit: 'days in a row', text: 'done today' }); one(w, 'weight', { value: '81', text: '+1 kg since Dec 13' });
  one(w, 'stocks', { title: 'Alphabet', value: '187.43', unit: 'USD', text: 'today −1.3%' }); one(w, 'storage', { value: '14.0', unit: 'of 15 GB', text: '93% used: Drive, Gmail and Photos' }); one(w, 'youtube', { value: '1.5M', unit: 'views' });

  // --- Silnik: pamięć podręczna, kolejka, awarie, wszystkie karty naraz (jak w projekcie użytkownika)
  for (const set of ['pl', 'en']) {
    const [holi, laundry, trash] = set === 'pl' ? ['sklepy', 'pranie', 'smieci'] : ['trash', 'laundry', 'birthdays'];
    w = world(set, T, { events, net: { brightsky: weather(() => ({ temperature: 20, dew_point: 5 })) } });
    let r = w.run([laundry, holi, trash]); check(r.map(c => c.id).join() === [laundry, holi, trash].join(), set + ': kolejność kart ' + r.map(c => c.id));
    const asked = w.fetched.length; w.run(null, '2026-12-23T07:40:00Z'); check(w.fetched.length === asked, set + ': dane powinny być z pamięci');
    w.net = {}; r = w.run(null, '2026-12-23T08:05:00Z'); check(w.fetched.length > asked && r.some(c => c.id === laundry), set + ': przy awarii zostaje poprzednia karta');
    w.dns = true; r = w.run(null, '2026-12-23T08:10:00Z'); check(r.length === 3, set + ': fetchAll z błędem nie może zabrać innych kart');
    check(JSON.stringify(w.viaMain()) === JSON.stringify(r), set + ': główny skrypt oddaje te same karty');
    r = w.run(null, '2026-12-23T11:05:00Z'); check(!r.some(c => c.id === laundry) && r.length >= 1, set + ': po dłuższej awarii karta znika');
    let msg = ''; try { w.run(['nie_ma_takiej_nazwy']); } catch (x) { msg = x.message; } check(/(nieznana karta|unknown card): nie_ma/.test(msg) && msg.length <= 60, set + ': ' + msg);
    w = world(set, T, { events, net: { brightsky: weather(() => ({ temperature: 20, dew_point: 5 })), swpc: kp([6, 6, 6, 6]) }, bills: [], parcels: [], quota: { limit: '10', usage: '9' }, channel: { snippet: { title: 'K' }, statistics: { viewCount: '1', subscriberCount: '2' } } });
    r = w.run(w.names); check(r.length === 6, set + ': wszystkie karty naraz: ' + r.length); check(/(Czekają w kolejce|Waiting in the queue): \w+/.test(w.log[w.log.length - 1]), set + ': kolejka w dzienniku');
  }
};
