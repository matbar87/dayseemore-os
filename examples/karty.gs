// Dayseemore OS – gotowe własne karty: Kalendarz i Mapy Google oraz otwarte dane, bez kluczy.
// Instalacja: docs/CARDS-PL.md (English version of the cards: examples/cards.gs, docs/CARDS.md).
// Źródła: Bundesnetzagentur | SMARD.de przez energy-charts.info (CC BY 4.0, dane przetworzone), kurs EBC przez frankfurter.dev; Deutscher Wetterdienst przez Bright Sky (CC BY 4.0, dane przetworzone); NOAA SWPC; nextbike (CC0);
// Open-Meteo.com (CC BY 4.0, do użytku niekomercyjnego, dane przetworzone).
// Źródłem pochodzenia danych jest Instytut Meteorologii i Gospodarki Wodnej – Państwowy Instytut Badawczy.
// Dane Instytutu Meteorologii i Gospodarki Wodnej – Państwowego Instytutu Badawczego zostały przetworzone.

// ===== USTAW U SIEBIE =====
// Wpisz dowolnie dużo kart, zaczynając od najważniejszej. Urządzenie dostaje 6 pierwszych, które mają coś do pokazania.
// Ten plik:      smieci, urodziny, odliczanie, tydzien, odjazdy, prad, oszczedzaj, ostrzezenia, szyby, pranie, rzeka,
//                sklepy, zorza, rower, pylki
// Osobne pliki:  paczki, rachunki (karty-gmail.gs); budzet, nawyk, waga, akcje (karty-arkusz.gs);
//                dysk (karty-dysk.gs); youtube (karty-youtube.gs); imieniny (karty-imieniny.gs)
const WYBRANE_KARTY = ['ostrzezenia', 'smieci', 'oszczedzaj', 'szyby', 'urodziny', 'odliczanie', 'prad', 'pranie', 'sklepy', 'zorza', 'tydzien'];
const MIEJSCE = { lat: 52.23, lon: 21.01 };   // współrzędne z panelu: Pogoda → Lokalizacja
const POWIAT = '1465';                        // 4 pierwsze cyfry kodu TERYT powiatu (1465 = Warszawa)
const SMIECI = /śmieci|odpad|wywóz|plastik|zmieszane|gabaryt|^papier|^szkło|\bbio\b/i;   // słowa w tytułach wydarzeń w kalendarzu
const ODLICZANIE = '#odlicz';                 // dopisz to w tytule albo opisie wydarzenia
const ODJAZDY = { skad: '', dokad: '', od: 6, do: 20 };   // adresy jak w Mapach Google i godziny, w których karta się pokazuje
const WODOWSKAZ = 'Warszawa-Bulwary';         // nazwa stacji z hydro.imgw.pl
const ROWER = 'nextbike_vw';                  // system Nextbike w Twoim mieście (nextbike_vw = Warszawa, nextbike_pl = Wrocław)

// ===== DALEJ NIE TRZEBA NIC ZMIENIAĆ =====
const STREFA = 'Europe/Warsaw';
const czas = (d, wzor) => Utilities.formatDate(d, STREFA, wzor);
const DNI = ['niedziela', 'poniedziałek', 'wtorek', 'środa', 'czwartek', 'piątek', 'sobota'];
const MIESIACE = ['stycznia', 'lutego', 'marca', 'kwietnia', 'maja', 'czerwca', 'lipca', 'sierpnia', 'września', 'października', 'listopada', 'grudnia'];
const data = d => d.getDate() + ' ' + MIESIACE[d.getMonth()];      // d: doba bez strefy, z dzien()
const dzien = t => { const [r, m, d] = t.slice(0, 10).split('-').map(Number); return new Date(r, m - 1, d); };
const tekst = s => String(s).replace(/[^\u0020-\u007e]/g, c => 'ąćęłńóśźżĄĆĘŁŃÓŚŹŻ°·–µ³−'.indexOf(c) >= 0 ? c : c.normalize('NFD').replace(/[^\u0020-\u007e]/g, '')).trim();   // ekran nie ma emoji ani liter spoza polskiego
const godziny = (a, b) => a + ':00–' + b + ':00';
// Ceny prądu na giełdzie na dziś, godzina po godzinie w gr/kWh. Dane: Bundesnetzagentur | SMARD.de przez energy-charts.info (CC BY 4.0), kurs EBC.
const cenyAdresy = t => ['https://api.energy-charts.info/price?bzn=PL&start=' + czas(t, 'yyyy-MM-dd') + '&end=' + czas(t, 'yyyy-MM-dd'), 'https://api.frankfurter.dev/v1/latest?base=EUR&symbols=PLN'];
const cenyPradu = ([d, kurs], t) => {
  const suma = Array(24).fill(0), ile = Array(24).fill(0), dzis = czas(t, 'yyyy-MM-dd'), ceny = [];
  d.unix_seconds.forEach((s, i) => {
    const x = new Date(s * 1000), h = Number(czas(x, 'H'));
    if (d.price[i] !== null && czas(x, 'yyyy-MM-dd') === dzis) { suma[h] += d.price[i] * kurs.rates.PLN / 10; ile[h]++; }   // EUR/MWh -> gr/kWh
  });
  if (!ile[Number(czas(t, 'H'))]) return null;
  suma.forEach((s, h) => ceny.push(ile[h] ? Math.round(s / ile[h]) : ceny[h - 1] || 0));   // doba ze zmianą czasu nie ma godziny 2
  return ceny;
};

// Karta: minuty = jak długo wynik jest ważny (najdalej do pełnej godziny, do 60), adresy = skąd dane z internetu,
// rob = z danych robi kartę (null = nie pokazuj). Własne karty możesz dopisać w innym pliku jako const MOJE_KARTY = { nazwa: {…} }.
const KARTY_ZRODLA = {
  // Wywóz śmieci z kalendarza: do 10:00 dzisiejszy, potem jutrzejszy.
  smieci: {
    minuty: 60,
    rob: (_, t) => {
      const lista = wydarzenia(t, 0, 2).filter(e => SMIECI.test(e.tytul)), dzis = lista.filter(e => e.za === 0), jutro = lista.filter(e => e.za === 1);
      const te = Number(czas(t, 'H')) < 10 && dzis.length ? dzis : jutro;
      return te.length ? { title: 'Wywóz śmieci', value: te === dzis ? 'dziś' : 'jutro', text: bezPowtorek(te).join(', ') } : null;
    }
  },

  // Urodziny z kalendarza (także z Kontaktów Google) w ciągu 14 dni.
  urodziny: {
    minuty: 60,
    rob: (_, t) => {
      const lista = wydarzenia(t, 0, 15).filter(e => e.za >= 0 && (e.urodziny || /urodzin|birthday/i.test(e.tytul)));
      if (!lista.length) return null;
      return Object.assign({ title: 'Urodziny', text: bezPowtorek(lista.filter(e => e.za === lista[0].za)).join(', ') }, zaDni(lista[0].za));
    }
  },

  // Dni do najbliższego wydarzenia z #odlicz w tytule albo opisie (do roku naprzód).
  odliczanie: {
    minuty: 60,
    rob: (_, t) => {
      const e = wydarzenia(t, 0, 366, ODLICZANIE.replace('#', '')).filter(x => (x.tytul + ' ' + x.opis).toLowerCase().indexOf(ODLICZANIE) >= 0)[0];
      if (!e) return null;
      const tytul = e.tytul.replace(new RegExp(ODLICZANIE, 'ig'), '').trim();
      return Object.assign({ title: 'Odliczanie', text: tekst(tytul) + (e.za > 0 ? ', ' + data(dzien(e.data)) : '') }, e.za < 0 ? { value: 'trwa' } : zaDni(e.za));
    }
  },

  // Ile godzin zajmują spotkania w tym tygodniu (kalendarze wybrane w panelu, bez całodniowych i odrzuconych).
  tydzien: {
    minuty: 60,
    rob: (_, t) => {
      const nr = (dzien(czas(t, 'yyyy-MM-dd')).getDay() + 6) % 7, godz = Array(7).fill(0);
      let koniec = 0;
      kalendarze(true).reduce((l, k) => l.concat(k.getEvents(polnoc(t, -nr), polnoc(t, 7 - nr))), [])
        .filter(e => !e.isAllDayEvent() && !odrzucone(e)).map(e => [e.getStartTime().getTime(), e.getEndTime().getTime()]).sort((a, b) => a[0] - b[0])
        .forEach(([a, b]) => {     // nakładające się spotkania liczą się raz
          const i = nr + dni(czas(t, 'yyyy-MM-dd'), czas(new Date(a), 'yyyy-MM-dd')), od = Math.max(a, koniec);
          if (i >= 0 && i < 7 && b > od) { godz[i] += (b - od) / 3600000; koniec = b; }
        });
      const suma = godz.reduce((a, b) => a + b, 0), max = godz.indexOf(Math.max.apply(null, godz));
      if (!suma) return null;
      return {
        title: 'Tydzień spotkań', value: Math.round(suma * 10) / 10, unit: 'h', chart: godz.map(x => Math.round(x * 10) / 10), mark: nr,
        text: 'najwięcej: ' + DNI[(max + 1) % 7] + ' ' + String(Math.round(godz[max] * 10) / 10).replace('.', ',') + ' h'
      };
    }
  },

  // Najbliższe odjazdy komunikacji z adresu do adresu. Dane: Mapy Google.
  odjazdy: {
    minuty: 5,
    rob: (_, t) => {
      if (!ODJAZDY.skad || !ODJAZDY.dokad) throw new Error('ustaw adresy w ODJAZDY');
      const g = Number(czas(t, 'H'));
      if (g < ODJAZDY.od || g >= ODJAZDY.do) return null;
      const trasy = Maps.newDirectionFinder().setOrigin(ODJAZDY.skad).setDestination(ODJAZDY.dokad).setMode(Maps.DirectionFinder.Mode.TRANSIT)
        .setDepart(t).setAlternatives(true).setLanguage('pl').getDirections().routes || [];
      const lista = trasy.map(x => x.legs[0].steps.filter(s => s.transit_details)[0]).filter(Boolean).map(s => s.transit_details)
        .map(d => ({ t: d.departure_time.value * 1000, linia: d.line.short_name || d.line.name || '', stad: d.departure_stop.name }))
        .filter(x => x.t >= t.getTime()).sort((a, b) => a.t - b.t).filter((x, i, l) => !i || x.t !== l[i - 1].t || x.linia !== l[i - 1].linia);
      if (!lista.length) return null;
      const o = x => czas(new Date(x.t), 'H:mm');
      return {
        title: 'Odjazd: ' + lista[0].linia, value: o(lista[0]),
        text: lista[0].stad + (lista.length > 1 ? '. Potem ' + lista.slice(1, 3).map(x => o(x) + ' (' + x.linia + ')').join(', ') : '') + ' · Mapy Google'
      };
    }
  },

  // Godziny, w których prąd na giełdzie jest dziś wyraźnie droższy albo tańszy niż średnio; zwykle nie ma czego pokazać. Dane jak w „prad”.
  oszczedzaj: {
    minuty: 60,
    adresy: cenyAdresy,
    rob: (d, t) => {
      const ceny = cenyPradu(d, t), teraz = Number(czas(t, 'H'));
      if (!ceny) return null;
      const srednia = ceny.reduce((a, b) => a + b, 0) / 24;
      const zakres = jaki => {
        let a = teraz;
        while (a < 24 && !jaki(ceny[a])) a++;
        let b = a;
        while (b < 24 && jaki(ceny[b])) b++;
        return a < 24 ? a + '-' + b : null;
      };
      const drogo = zakres(x => x > srednia * 1.35), tanio = zakres(x => x < srednia * 0.5);
      if (!drogo && !tanio) return null;
      return drogo ? { title: 'Oszczędzaj prąd', value: drogo, text: 'Odłóż pranie i zmywarkę na później' + (tanio ? '. Dobra pora: ' + tanio : '') }
        : { title: 'Tani prąd', value: tanio, text: 'Dobra pora na pranie, zmywarkę i ładowanie' };
    }
  },

  // Poziom wody w rzece i zmiana w ciągu doby (historię zapisuje skrypt). Dane: IMGW-PIB (przetworzone).
  rzeka: {
    minuty: 60,
    adresy: () => ['https://danepubliczne.imgw.pl/api/data/hydro'],
    rob: ([d], t) => {
      const w = WODOWSKAZ.toLowerCase(), x = d.filter(s => s.id_stacji === WODOWSKAZ || s.stacja.toLowerCase() === w)[0];
      if (!x) {
        const km = s => Math.hypot(s.lat - MIEJSCE.lat, (s.lon - MIEJSCE.lon) * 0.62);
        throw new Error('nie ma stacji ' + WODOWSKAZ + '; najbliższe: ' + d.sort((a, b) => km(a) - km(b)).slice(0, 5).map(s => s.stacja + ' (' + s.rzeka + ')').join(', '));
      }
      if (x.stan_wody === null || t.getTime() - Utilities.parseDate(x.stan_wody_data_pomiaru, 'UTC', 'yyyy-MM-dd HH:mm:ss').getTime() > 24 * 3600000) return null;
      const stan = Number(x.stan_wody), h = Math.floor(t.getTime() / 3600000), p = PropertiesService.getScriptProperties(), klucz = 'rzeka-' + x.id_stacji;
      const hist = JSON.parse(p.getProperty(klucz) || '[]').filter(z => z[0] > h - 24 && z[0] < h).concat([[h, stan]]);
      p.setProperty(klucz, JSON.stringify(hist));
      const zmiana = stan - hist[0][1], ostrz = Number(x.stan_ostrzegawczy) || 0, alarm = Number(x.stan_alarmowy) || 0;
      const min = Math.min.apply(null, hist.map(z => z[1])), max = Math.max.apply(null, hist.map(z => z[1]));
      return Object.assign({
        title: x.rzeka || x.stacja, value: stan, unit: 'cm',
        text: (alarm && stan >= alarm ? 'ALARM, ' : ostrz && stan >= ostrz ? 'Ostrzeżenie, ' : '') +
          (hist.length < 2 ? 'zmianę pokażę później' : zmiana ? (zmiana > 0 ? '+' : '−') + Math.abs(zmiana) + ' cm w ' + (h - hist[0][0]) + ' h' : 'bez zmian od ' + (h - hist[0][0]) + ' h')
      }, hist.length >= 6 ? { chart: hist.map(z => z[1]), min: min - Math.max(5, max - min), mark: hist.length - 1 } : {}, hist.length >= 6 && ostrz ? { warn: ostrz } : {});
    }
  },

  // Cena prądu na giełdzie, bez podatków i opłat – dla taryf dynamicznych. Dane: Bundesnetzagentur | SMARD.de (CC BY 4.0).
  prad: {
    minuty: 60,
    adresy: cenyAdresy,
    rob: (d, t) => {
      const ceny = cenyPradu(d, t), teraz = Number(czas(t, 'H'));
      if (!ceny) return null;
      let tanio = -1;
      for (let h = teraz; h < 23; h++) if (tanio < 0 || ceny[h] + ceny[h + 1] < ceny[tanio] + ceny[tanio + 1]) tanio = h;
      return {
        title: 'Prąd teraz', value: ceny[teraz], unit: 'gr/kWh', chart: ceny, mark: teraz,
        warn: ceny.slice().sort((a, b) => a - b)[18],
        text: tanio < 0 ? 'cena giełdowa' : tanio === teraz ? 'teraz jest najtaniej' : 'najtaniej ' + godziny(tanio, tanio + 2)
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

function dni(a, b) { return Math.round((dzien(b) - dzien(a)) / 86400000); }     // z „2026-12-24” do „2026-12-30” = 6

function zaDni(n) { return n > 1 ? { value: n, unit: 'dni' } : { value: n ? 'jutro' : 'dziś' }; }

function polnoc(t, n) {  // północ za n dni, w polskim czasie
  const d = czas(t, 'yyyy-MM-dd'), poludnie = new Date(Utilities.parseDate(d + ' 12', STREFA, 'yyyy-MM-dd HH').getTime() + n * 86400000);
  return Utilities.parseDate(czas(poludnie, 'yyyy-MM-dd'), STREFA, 'yyyy-MM-dd');
}

function kalendarze(wybrane) {  // wybrane w panelu urządzenia (albo główny) lub wszystkie nieukryte
  if (!wybrane) return CalendarApp.getAllCalendars().filter(k => !k.isHidden());
  const id = (PropertiesService.getScriptProperties().getProperty('cals') || '').split(',').filter(String);
  const lista = id.map(x => CalendarApp.getCalendarById(x)).filter(Boolean);
  return lista.length ? lista : [CalendarApp.getDefaultCalendar()];
}

function odrzucone(e) { try { return e.getMyStatus() === CalendarApp.GuestStatus.NO; } catch (x) { return false; } }

// Wydarzenia od dnia „od” do „do” (0 = dziś) ze wszystkich kalendarzy: { tytul, opis, data, za (ile dni), urodziny }, po kolei.
function wydarzenia(t, od, doDnia, szukaj) {
  const dzis = czas(t, 'yyyy-MM-dd'), opcje = szukaj ? { search: szukaj } : {}, lista = [];
  kalendarze().forEach(k => k.getEvents(polnoc(t, od), polnoc(t, doDnia), opcje).forEach(e => {
    if (odrzucone(e)) return;
    const d = e.isAllDayEvent() ? Utilities.formatDate(e.getAllDayStartDate(), Session.getScriptTimeZone(), 'yyyy-MM-dd') : czas(e.getStartTime(), 'yyyy-MM-dd');
    let ur = false;
    try { ur = e.getEventType() === CalendarApp.EventType.BIRTHDAY; } catch (x) {}
    lista.push({ tytul: e.getTitle().trim(), opis: e.getDescription() || '', data: d, za: dni(dzis, d), urodziny: ur });
  }));
  return lista.sort((a, b) => a.za - b.za);
}

function bezPowtorek(lista) { return lista.map(e => tekst(e.tytul)).filter((x, i, l) => l.indexOf(x) === i); }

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

function wszystkieKarty() {
  return Object.assign({}, KARTY_ZRODLA, typeof KARTY_GMAIL === 'undefined' ? {} : KARTY_GMAIL, typeof KARTY_ARKUSZ === 'undefined' ? {} : KARTY_ARKUSZ,
    typeof KARTY_DYSK === 'undefined' ? {} : KARTY_DYSK, typeof KARTY_YOUTUBE === 'undefined' ? {} : KARTY_YOUTUBE,
    typeof KARTY_IMIENINY === 'undefined' ? {} : KARTY_IMIENINY,
    typeof MOJE_KARTY === 'undefined' ? {} : MOJE_KARTY);
}

// Wszystkie adresy naraz; gdy jeden serwis nie istnieje albo milczy, fetchAll zgłasza błąd dla całości, więc wtedy po kolei.
function pobierz(adresy, koniec) {
  const opcje = { muteHttpExceptions: true, timeoutSeconds: 8 }, odp = {};
  if (!adresy.length) return odp;
  try {
    UrlFetchApp.fetchAll(adresy.map(u => Object.assign({ url: u }, opcje))).forEach((r, i) => odp[adresy[i]] = r.getContentText());
  } catch (x) {
    adresy.forEach(u => { try { if (Date.now() < koniec) odp[u] = UrlFetchApp.fetch(u, opcje).getContentText(); } catch (y) { Logger.log(y.message); } });
  }
  return odp;
}

// Tę funkcję woła skrypt kalendarza. Urządzenie czeka na odpowiedź 15 s, dlatego gotowe karty czekają w pamięci podręcznej, a gdy brakuje czasu,
// zostaje poprzednia wersja karty i odświeży się następnym razem.
function cards() {
  const t = new Date(), koniec = Date.now() + 8000, pamiec = CacheService.getScriptCache(), zrodla = wszystkieKarty(), wynik = {}, zadania = [];
  const mam = pamiec.getAll([].concat.apply([], WYBRANE_KARTY.map(n => ['karta-' + n, 'dawna-' + n])));
  WYBRANE_KARTY.forEach(n => {
    if (!zrodla[n]) throw new Error('nieznana karta: ' + n + ' (brak pliku?)');
    if (mam['karta-' + n]) { wynik[n] = JSON.parse(mam['karta-' + n]); return; }
    const z = { n: n, k: zrodla[n], dawna: mam['dawna-' + n], adresy: [] };
    try { z.adresy = z.k.adresy ? z.k.adresy(t) : []; } catch (x) { z.blad = x; }
    zadania.push(z);
  });
  const odp = pobierz([].concat.apply([], zadania.map(z => z.adresy)).filter((u, i, l) => l.indexOf(u) === i), koniec);
  zadania.sort((a, b) => (a.dawna ? 1 : 0) - (b.dawna ? 1 : 0)).forEach(z => {
    try {
      if (z.blad) throw z.blad;
      if (z.dawna && Date.now() > koniec) throw new Error('zabrakło czasu, odświeżę następnym razem');
      const k = z.k.rob(z.adresy.map(u => { if (!odp[u]) throw new Error('brak odpowiedzi'); return JSON.parse(odp[u]); }), t), s = z.k.minuty * 60;
      wynik[z.n] = k;
      pamiec.put('karta-' + z.n, JSON.stringify(k), Math.min(s, 3601 - Math.floor(t.getTime() / 1000) % 3600));
      pamiec.put('dawna-' + z.n, JSON.stringify(k), s * 2);
    } catch (x) {  // błąd: przez chwilę poprzednia karta, potem znika; reszta bez zmian
      Logger.log('BŁĄD ' + z.n + ': ' + x.message);
      wynik[z.n] = JSON.parse(z.dawna || 'null');
    }
  });
  const jest = WYBRANE_KARTY.filter(n => wynik[n]), lista = jest.slice(0, 6).map(n => Object.assign({ id: n, ttl: 4 * 3600 }, wynik[n]));
  Logger.log('Na urządzeniu: ' + JSON.stringify(lista, null, 1) + '\nCzekają w kolejce: ' + (jest.slice(6).join(', ') || '–') +
    '\nBez danych do pokazania: ' + (WYBRANE_KARTY.filter(n => !wynik[n]).join(', ') || '–'));
  return lista;
}
