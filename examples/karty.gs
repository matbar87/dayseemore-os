// Dayseemore OS – gotowe własne karty z otwartych danych, bez kluczy i kont.
// Instalacja: docs/CARDS-PL.md (English: docs/CARDS.md).
// Źródła: PSE S.A.; Deutscher Wetterdienst przez Bright Sky (CC BY 4.0, dane przetworzone); NOAA SWPC; nextbike (CC0);
// Open-Meteo.com (CC BY 4.0, do użytku niekomercyjnego, dane przetworzone).
// Źródłem pochodzenia danych jest Instytut Meteorologii i Gospodarki Wodnej – Państwowy Instytut Badawczy.
// Dane Instytutu Meteorologii i Gospodarki Wodnej – Państwowego Instytutu Badawczego zostały przetworzone.

// ===== USTAW U SIEBIE =====
// Najwyżej 6, w tej kolejności, w jakiej je wpiszesz. Do wyboru: prad, ostrzezenia, szyby, pranie, sklepy, zorza, rower, pylki
const WYBRANE_KARTY = ['prad', 'ostrzezenia', 'szyby', 'pranie', 'sklepy', 'zorza'];
const MIEJSCE = { lat: 52.23, lon: 21.01 };   // współrzędne z panelu: Pogoda → Lokalizacja
const POWIAT = '1465';                        // 4 pierwsze cyfry kodu TERYT powiatu (1465 = Warszawa)
const ROWER = 'nextbike_vw';                  // system Nextbike w Twoim mieście (nextbike_vw = Warszawa, nextbike_pl = Wrocław)

// ===== DALEJ NIE TRZEBA NIC ZMIENIAĆ =====
const STREFA = 'Europe/Warsaw';
const czas = (d, wzor) => Utilities.formatDate(d, STREFA, wzor);
const DNI = ['niedziela', 'poniedziałek', 'wtorek', 'środa', 'czwartek', 'piątek', 'sobota'];
const MIESIACE = ['stycznia', 'lutego', 'marca', 'kwietnia', 'maja', 'czerwca', 'lipca', 'sierpnia', 'września', 'października', 'listopada', 'grudnia'];
const data = d => d.getDate() + ' ' + MIESIACE[d.getMonth()];      // d: doba bez strefy, z dzien()
const dzien = t => { const [r, m, d] = t.slice(0, 10).split('-').map(Number); return new Date(r, m - 1, d); };
const godziny = (a, b) => a + ':00–' + b + ':00';

// Karta: minuty = jak długo wynik jest ważny (najdalej do pełnej godziny), adresy = skąd dane, rob = z danych robi kartę (null = nie pokazuj).
const KARTY_ZRODLA = {
  // Cena prądu na rynku (RCE) – dla taryf dynamicznych i prosumentów. Dane: PSE S.A.
  prad: {
    minuty: 15,
    adresy: t => ['https://api.raporty.pse.pl/api/rce-pln?$filter=' + encodeURIComponent('business_date eq ') + '%27' + czas(t, 'yyyy-MM-dd') + '%27'],
    rob: ([d], t) => {
      const suma = Array(24).fill(0), ile = Array(24).fill(0);
      d.value.forEach(x => { const h = parseInt(x.period, 10); suma[h] += x.rce_pln / 10; ile[h]++; });  // zł/MWh -> gr/kWh
      const ceny = [], teraz = Number(czas(t, 'H'));
      suma.forEach((s, h) => ceny.push(ile[h] ? Math.round(s / ile[h]) : ceny[h - 1] || 0));  // doba ze zmianą czasu nie ma godziny 2
      let tanio = -1;
      for (let h = teraz; h < 23; h++) if (tanio < 0 || ceny[h] + ceny[h + 1] < ceny[tanio] + ceny[tanio + 1]) tanio = h;
      return {
        title: 'Prąd teraz', value: ceny[teraz], unit: 'gr/kWh', chart: ceny, mark: teraz,
        warn: ceny.slice().sort((a, b) => a - b)[18],
        text: tanio < 0 ? 'cena rynkowa RCE' : tanio === teraz ? 'teraz jest najtaniej' : 'najtaniej ' + godziny(tanio, tanio + 2)
      };
    }
  },

  // Ostrzeżenia meteorologiczne dla powiatu; bez ostrzeżeń karta znika. Dane: IMGW-PIB (przetworzone).
  ostrzezenia: {
    minuty: 15,
    adresy: () => ['https://danepubliczne.imgw.pl/api/data/warningsmeteo'],
    rob: ([d], t) => {   // bez ostrzeżeń IMGW zwraca obiekt zamiast listy
      const teraz = czas(t, 'yyyy-MM-dd HH:mm:ss');
      const moje = (Array.isArray(d) ? d : []).filter(x => x.obowiazuje_do > teraz && [].concat(x.teryt).indexOf(POWIAT) >= 0)
        .sort((a, b) => b.stopien - a.stopien);
      if (!moje.length) return null;
      const x = moje[0], start = x.obowiazuje_od > teraz;
      return {
        title: 'Ostrzeżenie', value: x.stopien, unit: 'stopień',
        text: x.nazwa_zdarzenia + (start ? ' od ' + kiedy(x.obowiazuje_od) : '') + ' do ' + kiedy(x.obowiazuje_do) +
          (moje.length > 1 ? ' i ' + (moje.length - 1) + ' inne' : '')
      };
    }
  },

  // Czy rano trzeba będzie skrobać szyby w aucie; gdy cieplej niż 5 °C, karta znika. Dane: DWD / Bright Sky.
  // Reguła przybliżona: mróz albo pogodna noc do 3 °C (szkło jest wtedy zimniejsze od powietrza) i wilgoć.
  szyby: {
    minuty: 60,
    adresy: t => [prognoza(t)],
    rob: ([d], t) => {
      const h = godzinami(d, t), teraz = Number(czas(t, 'H')), jutro = teraz >= 9, rano = jutro ? 31 : 7;  // 7:00
      let min = 99, szron = false, snieg = 0;
      for (let i = jutro ? Math.max(teraz, 22) : Math.min(teraz, rano); i <= rano; i++) {
        const x = h[i];
        if (!x) continue;
        min = Math.min(min, x.temp);
        if (x.snieg) snieg += x.opad;       // 1 mm wody to około 1 cm śniegu
        szron = szron || x.wilg >= 75 && (x.temp <= 0 || x.temp <= 3 && x.chmury < 40);
      }
      if (min > 5) return null;
      return {
        title: jutro ? 'Szyby jutro rano' : 'Szyby dziś rano', value: Math.round(min), unit: '°C',
        text: snieg >= 0.5 ? 'Śnieg: ok. ' + Math.ceil(snieg) + ' cm do odśnieżenia' : szron ? 'Szron: wyjdź 5 minut wcześniej' : 'Bez skrobania'
      };
    }
  },

  // Kiedy wywiesić pranie (od 17:00: jutro). Słupki: jak szybko schnie w kolejnych godzinach. Dane: DWD / Bright Sky.
  pranie: {
    minuty: 60,
    adresy: t => [prognoza(t)],
    rob: ([d], t) => {
      const h = godzinami(d, t), teraz = Number(czas(t, 'H')), doba = teraz >= 17 ? 24 : 0, start = doba + (doba ? 7 : Math.max(7, teraz));
      const tempo = [], powody = { 'będzie padać': 0, 'za zimno': 0, 'za wilgotno': 0 };
      let od = -1, naj = [0, 0];
      for (let i = start; i <= doba + 20; i++) {
        const x = i < doba + 20 && h[i], mokro = x && x.opad >= 0.1, zimno = x && x.temp < 5;
        const dobrze = x && !mokro && !zimno && x.schnie >= 0.3;
        if (x) tempo.push(mokro ? 0 : Math.round(x.schnie * 100) / 100);
        if (x && !dobrze) powody[mokro ? 'będzie padać' : zimno ? 'za zimno' : 'za wilgotno']++;
        if (dobrze && od < 0) od = i;
        if (!dobrze && od >= 0) { if (i - od > naj[1] - naj[0]) naj = [od, i]; od = -1; }
      }
      if (!tempo.length) throw new Error('brak prognozy');
      const ok = naj[1] - naj[0] >= 3;
      return {
        title: doba ? 'Pranie jutro' : 'Pranie na dworze', value: ok ? naj[0] - doba + '-' + (naj[1] - doba) : 'nie', chart: ok ? tempo : [],
        text: ok ? 'słupki: tempo schnięcia' : Object.keys(powody).sort((a, b) => powody[b] - powody[a])[0]
      };
    }
  },

  // Najsilniej pylący gatunek; poza sezonem karta znika. Dane: Open-Meteo.com / CAMS.
  // Darmowy limit liczy się tam na adres IP, a adresy Google są wspólne, więc ta karta może czasem zniknąć.
  pylki: {
    minuty: 60,
    adresy: () => ['https://air-quality-api.open-meteo.com/v1/air-quality?latitude=' + MIEJSCE.lat + '&longitude=' + MIEJSCE.lon +
      '&hourly=alder_pollen,birch_pollen,grass_pollen,mugwort_pollen,ragweed_pollen&forecast_days=1&timezone=' + encodeURIComponent(STREFA)],
    rob: ([d], t) => {
      const nazwy = { alder_pollen: 'olsza', birch_pollen: 'brzoza', grass_pollen: 'trawy', mugwort_pollen: 'bylica', ragweed_pollen: 'ambrozja' };
      const max = k => Math.max.apply(null, d.hourly[k].map(v => v || 0));
      const k = Object.keys(nazwy).sort((a, b) => max(b) - max(a))[0], teraz = Number(czas(t, 'H'));
      if (max(k) < 10) return null;
      const w = d.hourly[k].map(v => Math.round(v || 0)), reszta = w.slice(teraz);
      return {
        title: 'Pyłki: ' + nazwy[k], value: w[teraz], unit: 'ziaren/m³', chart: w, mark: teraz,
        text: 'najmniej o ' + (teraz + reszta.indexOf(Math.min.apply(null, reszta))) + ':00'
      };
    }
  },

  // Rowery miejskie na najbliższej stacji (do 5 km). Dane: Nextbike, format GBFS.
  rower: {
    minuty: 5,
    adresy: () => ['station_information', 'station_status'].map(p => 'https://gbfs.nextbike.net/maps/gbfs/v2/' + ROWER + '/pl/' + p + '.json'),
    rob: ([info, stan]) => {
      const ile = {};
      stan.data.stations.forEach(s => ile[s.station_id] = s.num_bikes_available);
      const km = s => Math.hypot((s.lat - MIEJSCE.lat) * 111, (s.lon - MIEJSCE.lon) * 111 * Math.cos(MIEJSCE.lat * Math.PI / 180));
      const blisko = info.data.stations.filter(s => ile[s.station_id] !== undefined).sort((a, b) => km(a) - km(b)).slice(0, 4);
      if (!blisko.length || km(blisko[0]) > 5) return null;
      const s = blisko[0], n = ile[s.station_id], inna = blisko.find(x => ile[x.station_id] > 0);
      return {
        title: 'Rowery miejskie', value: n, unit: n === 1 ? 'rower' : n > 1 && n < 5 ? 'rowery' : 'rowerów',
        text: s.name.trim() + (n ? ', ' + Math.round(km(s) * 100) * 10 + ' m stąd' : inna ? '. Najbliżej: ' + inna.name.trim() + ' (' + ile[inna.station_id] + ')' : '')
      };
    }
  },

  // Czy w najbliższą niedzielę sklepy są otwarte i kiedy święto. Liczone z ustawy, bez internetu.
  sklepy: {
    minuty: 60,
    adresy: () => [],
    rob: (_, t) => {
      const dzis = dzien(czas(t, 'yyyy-MM-dd')), za = n => new Date(dzis.getFullYear(), dzis.getMonth(), dzis.getDate() + n);
      const niedziela = za((7 - dzis.getDay()) % 7);
      let nast = niedziela, swieto = za(0);
      while (!handlowa(nast)) nast = new Date(nast.getFullYear(), nast.getMonth(), nast.getDate() + 7);
      for (let i = 0; !wolne(swieto) || swieto.getDay() === 0; swieto = za(++i));
      return {
        title: 'Sklepy w niedzielę', value: handlowa(niedziela) ? 'otwarte' : 'zamknięte',
        text: (handlowa(niedziela) ? '' : 'Handlowa: ' + data(nast) + '. ') + 'Święto: ' + DNI[swieto.getDay()] + ' ' + data(swieto) + '.'
      };
    }
  },

  // Szansa na zorzę w ciągu doby; pokazuje się od Kp 5. Dane: NOAA SWPC (domena publiczna).
  zorza: {
    minuty: 60,
    adresy: () => ['https://services.swpc.noaa.gov/products/noaa-planetary-k-index-forecast.json'],
    rob: ([d], t) => {
      const dalej = d.map(x => Array.isArray(x) ? { time_tag: x[0], kp: x[1] } : x).filter(x => !isNaN(x.kp))
        .map(x => ({ kp: Number(x.kp), od: new Date(String(x.time_tag).slice(0, 19).replace(' ', 'T') + 'Z') }))
        .filter(x => x.od.getTime() > t.getTime() - 3 * 3600000 && x.od.getTime() < t.getTime() + 24 * 3600000);
      if (!dalej.length) return null;
      const m = dalej.reduce((a, b) => b.kp > a.kp ? b : a);
      if (m.kp < 5) return null;
      return {
        title: 'Zorza', value: m.kp.toFixed(1).replace('.', ','), unit: 'Kp', chart: dalej.map(x => x.kp), warn: 5,
        text: (m.kp >= 7 ? 'duża szansa' : 'szansa na północy') + ' ok. ' + czas(m.od, 'H') + ':00'
      };
    }
  }
};

// Prognoza godzinowa od dziś do pojutrza; w Bright Sky jest z najbliższej stacji (szukanej do 100 km).
function prognoza(t) {
  return 'https://api.brightsky.dev/weather?lat=' + MIEJSCE.lat + '&lon=' + MIEJSCE.lon + '&max_dist=100000&date=' + czas(t, 'yyyy-MM-dd') +
    '&last_date=' + czas(new Date(t.getTime() + 48 * 3600000), 'yyyy-MM-dd') + '&tz=' + STREFA;
}

// Tablica [godzina od dzisiejszej północy] -> temp, chmury, opad w tej godzinie, wilg (%), schnie (niedosyt wilgoci, kPa)
function godzinami(d, t) {
  const h = [], dzis = dzien(czas(t, 'yyyy-MM-dd')), para = c => 0.6108 * Math.exp(17.27 * c / (c + 237.3));
  const nr = x => Math.round((dzien(x.timestamp) - dzis) / 86400000) * 24 + Number(x.timestamp.slice(11, 13));
  d.weather.forEach(x => {
    if (x.temperature === null || x.dew_point === null) return;
    const max = para(x.temperature), jest = Math.min(max, para(x.dew_point));
    h[nr(x)] = { temp: x.temperature, chmury: x.cloud_cover === null ? 100 : x.cloud_cover, opad: 0, wilg: 100 * jest / max, schnie: max - jest };
  });
  d.weather.forEach(x => {  // opad z godziny 14 to suma od 13:00 do 14:00
    const g = h[nr(x) - 1];
    if (g) { g.opad = x.precipitation || 0; g.snieg = x.condition === 'snow'; }
  });
  return h;
}

// „2026-12-24 18:00:00” -> „18:00” albo „czw. 18:00”
function kiedy(s) {
  const d = dzien(s), dzis = dzien(czas(new Date(), 'yyyy-MM-dd'));
  return (d.getTime() === dzis.getTime() ? '' : ['niedz.', 'pon.', 'wt.', 'śr.', 'czw.', 'pt.', 'sob.'][d.getDay()] + ' ') + s.slice(11, 16).replace(/^0/, '');
}

function ladnie(s) {  // „UL. DŁUGA 5” -> „ul. Długa 5”
  return String(s || '').toLowerCase().replace(/(^|[\s\-.])([a-ząćęłńóśźż])/g, (m, a, b) => a + b.toUpperCase()).replace(/^(Ul|Al|Os|Pl)\./, m => m.toLowerCase());
}

function wielkanoc(r) {
  const a = r % 19, b = Math.floor(r / 100), c = r % 100, d = (19 * a + b - Math.floor(b / 4) - Math.floor((b - Math.floor((b + 8) / 25) + 1) / 3) + 15) % 30;
  const e = (32 + 2 * (b % 4) + 2 * Math.floor(c / 4) - d - c % 4) % 7, f = d + e - 7 * Math.floor((a + 11 * d + 22 * e) / 451) + 114;
  return new Date(r, Math.floor(f / 31) - 1, f % 31 + 1);
}

function wolne(d) {  // dni ustawowo wolne od pracy oprócz zwykłych niedziel
  const w = wielkanoc(d.getFullYear()), po = Math.round((d - w) / 86400000);
  return [0, 1, 49, 60].indexOf(po) >= 0 ||
    ['1.1', '6.1', '1.5', '3.5', '15.8', '1.11', '11.11', '24.12', '25.12', '26.12'].indexOf(d.getDate() + '.' + (d.getMonth() + 1)) >= 0;
}

function handlowa(d) {  // ostatnia niedziela I, IV, VI, VIII; przed Wielkanocą; trzy przed Bożym Narodzeniem
  if (d.getDay() !== 0 || wolne(d)) return false;
  const m = d.getMonth(), nr = d.getDate();
  const ostatnia = new Date(d.getFullYear(), m, nr + 7).getMonth() !== m;
  return ostatnia && [0, 3, 5, 7].indexOf(m) >= 0 || Math.round((wielkanoc(d.getFullYear()) - d) / 86400000) === 7 ||
    m === 11 && nr < 24 && nr >= 24 - 21;
}

// Urządzenie czeka na odpowiedź 15 s, dlatego dane pobierają się naraz, a gotowe karty czekają w pamięci podręcznej.
function karty() {
  const t = new Date(), pamiec = CacheService.getScriptCache(), nazwy = WYBRANE_KARTY.slice(0, 6), wynik = {}, zadania = [];
  nazwy.forEach(n => {
    if (!KARTY_ZRODLA[n]) throw new Error('nieznana karta: ' + n);
    const gotowa = pamiec.get('karta-' + n);
    if (gotowa) wynik[n] = JSON.parse(gotowa);
    else zadania.push({ n: n, adresy: KARTY_ZRODLA[n].adresy(t) });
  });
  const wszystkie = [].concat.apply([], zadania.map(z => z.adresy)).filter((u, i, l) => l.indexOf(u) === i);
  let odp = [];
  try {
    if (wszystkie.length) odp = UrlFetchApp.fetchAll(wszystkie.map(u => ({ url: u, muteHttpExceptions: true })));
  } catch (x) { Logger.log('pobieranie: ' + x.message); }
  zadania.forEach(z => {
    const moje = z.adresy.map(u => odp[wszystkie.indexOf(u)]);
    try {
      const k = KARTY_ZRODLA[z.n].rob(moje.map(r => JSON.parse(r.getContentText())), t), s = KARTY_ZRODLA[z.n].minuty * 60;
      wynik[z.n] = k;
      pamiec.put('karta-' + z.n, JSON.stringify(k), Math.min(s, 3601 - Math.floor(t.getTime() / 1000) % 3600));
      pamiec.put('dawna-' + z.n, JSON.stringify(k), s * 2);
    } catch (x) {  // serwis nie działa: przez chwilę poprzednia karta, potem znika; reszta bez zmian
      Logger.log(z.n + ': ' + x.message);
      wynik[z.n] = JSON.parse(pamiec.get('dawna-' + z.n) || 'null');
    }
  });
  const lista = nazwy.filter(n => wynik[n]).map(n => Object.assign({ id: n }, wynik[n]));
  Logger.log(JSON.stringify(lista, null, 1));
  return lista;
}
