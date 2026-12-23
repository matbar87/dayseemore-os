// Dayseemore OS – karty z Arkusza Google: budzet, nawyk, waga, akcje. Dodatek do karty.gs (osobny plik projektu).
// Uruchom raz funkcję przygotujArkusz: tworzy na Twoim Dysku arkusz z gotowymi zakładkami, a w dzienniku podaje jego adres.
// Potem skrypt tylko czyta. Wiersze dopisujesz w aplikacji Arkusze albo przez formularz (Narzędzia → Utwórz nowy formularz).

const ARKUSZ = '';          // puste = arkusz z przygotujArkusz; możesz wpisać identyfikator własnego (z adresu, między /d/ a /edit)
const BUDZET = { zakladka: 'Budżet', miesiecznie: 2000, waluta: 'zł' };   // kolumny: data, kwota, na co
const NAWYK = { zakladka: 'Nawyk', tytul: 'Ćwiczenia' };                  // kolumny: data (jeden wiersz = zrobione tego dnia)
const WAGA = { zakladka: 'Waga', tytul: 'Waga', jednostka: 'kg' };        // kolumny: data, wartość (może być dowolny pomiar)
const AKCJE = { zakladka: 'Akcje' };                                      // kolumny: symbol, nazwa, kurs, zmiana %, waluta

function przygotujArkusz() {
  const p = PropertiesService.getScriptProperties();
  if (!p.getProperty('arkusz')) {
    const a = SpreadsheetApp.create('Dayseemore – karty'), dodaj = (z, wiersze) => {
      const s = a.insertSheet(z);
      s.getRange(1, 1, wiersze.length, wiersze[0].length).setValues(wiersze);
      s.setFrozenRows(1);
      return s;
    };
    dodaj(BUDZET.zakladka, [['Data', 'Kwota', 'Na co']]);
    dodaj(NAWYK.zakladka, [['Data']]);
    dodaj(WAGA.zakladka, [['Data', 'Wartość']]);
    const s = dodaj(AKCJE.zakladka, [['Symbol', 'Nazwa', 'Kurs', 'Zmiana %', 'Waluta'], ['WSE:PKO', 'PKO BP', '', '', '']]);
    s.getRange('C2').setFormula('=GOOGLEFINANCE(A2;"price")');
    s.getRange('D2').setFormula('=GOOGLEFINANCE(A2;"changepct")');
    s.getRange('E2').setFormula('=GOOGLEFINANCE(A2;"currency")');
    a.deleteSheet(a.getSheets()[0]);     // pusta zakładka, z którą arkusz powstał
    p.setProperty('arkusz', a.getId());
  }
  Logger.log('Twój arkusz: ' + otworzArkusz().getUrl());
}

const KARTY_ARKUSZ = {
  // Ile zostało z miesięcznego budżetu; słupki: wydatki z ostatnich 14 dni.
  budzet: {
    minuty: 15,
    rob: (_, t) => {
      const dzis = czas(t, 'yyyy-MM-dd'), lista = wiersze(BUDZET.zakladka).map(w => ({ data: w.data, kwota: liczba(w.reszta[0]) }));
      const razem = lista.filter(x => x.data.slice(0, 7) === dzis.slice(0, 7) && x.data <= dzis).reduce((s, x) => s + x.kwota, 0);
      const zostalo = BUDZET.miesiecznie - razem, d = dzien(dzis), dniDoKonca = new Date(d.getFullYear(), d.getMonth() + 1, 0).getDate() - d.getDate() + 1;
      const slupki = ostatnie(14, dzis, k => lista.filter(x => x.data === k).reduce((s, x) => s + x.kwota, 0));
      return Object.assign({
        title: zostalo < 0 ? 'Ponad budżet' : 'Budżet: zostało', value: Math.round(Math.abs(zostalo)), unit: BUDZET.waluta,
        text: zostalo < 0 ? 'wydane ' + Math.round(razem) + ' z ' + BUDZET.miesiecznie + ' ' + BUDZET.waluta : Math.floor(zostalo / dniDoKonca) + ' ' + BUDZET.waluta + ' dziennie do końca mies.'
      }, slupki.some(x => x > 0) ? { chart: slupki, mark: 13 } : {});
    }
  },

  // Ile dni z rzędu; słupki: ostatnie 14 dni.
  nawyk: {
    minuty: 15,
    rob: (_, t) => {
      const dzis = czas(t, 'yyyy-MM-dd'), byly = {};
      wiersze(NAWYK.zakladka).forEach(w => byly[w.data] = 1);
      if (!Object.keys(byly).length) return null;
      let seria = 0;
      for (let i = byly[dzis] ? 0 : 1; byly[przed(dzis, i)]; i++) seria++;
      return { title: NAWYK.tytul, value: seria, unit: seria === 1 ? 'dzień z rzędu' : 'dni z rzędu', text: byly[dzis] ? 'dziś zrobione' : 'dziś jeszcze nie', chart: ostatnie(14, dzis, k => byly[k] || 0), mark: 13 };
    }
  },

  // Ostatni pomiar i zmiana w ciągu miesiąca; słupki: ostatnie 24 pomiary.
  waga: {
    minuty: 60,
    rob: (_, t) => {
      const lista = wiersze(WAGA.zakladka).map(w => ({ data: w.data, x: liczba(w.reszta[0]) })).filter(w => w.x).sort((a, b) => a.data < b.data ? -1 : 1);
      if (!lista.length) return null;
      const teraz = lista[lista.length - 1], miesiac = przed(teraz.data, 30), dawniej = lista.filter(w => w.data <= miesiac).pop() || lista[0];
      const w = lista.slice(-24).map(z => z.x), min = Math.min.apply(null, w), max = Math.max.apply(null, w), r = Math.round((teraz.x - dawniej.x) * 10) / 10;
      return Object.assign({
        title: WAGA.tytul, value: teraz.x, unit: WAGA.jednostka,
        text: lista.length < 2 ? data(dzien(teraz.data)) : (r > 0 ? '+' : r < 0 ? '−' : '') + String(Math.abs(r)).replace('.', ',') + ' ' + WAGA.jednostka + ' od ' + data(dzien(dawniej.data))
      }, w.length > 2 ? { chart: w, min: min - (max - min || 1) * 0.5, mark: w.length - 1 } : {});
    }
  },

  // Kursy z funkcji GOOGLEFINANCE (opóźnione do 20 minut). Pierwszy symbol jest duży, następne w opisie.
  akcje: {
    minuty: 15,
    rob: () => {
      const lista = zakladka(AKCJE.zakladka).getDataRange().getValues().slice(1).filter(w => w[0] && typeof w[2] === 'number');
      if (!lista.length) return null;
      const zmiana = w => typeof w[3] === 'number' ? (w[3] > 0 ? '+' : w[3] < 0 ? '−' : '') + Math.abs(w[3]).toFixed(1).replace('.', ',') + '%' : '';
      const [x, ...inne] = lista;
      return { title: String(x[1] || x[0]), value: x[2], unit: String(x[4] || ''), text: ['dziś ' + zmiana(x)].concat(inne.slice(0, 3).map(w => (w[1] || w[0]) + ' ' + zmiana(w))).join(' · ') };
    }
  }
};

function otworzArkusz() {
  const id = ARKUSZ || PropertiesService.getScriptProperties().getProperty('arkusz');
  if (!id) throw new Error('uruchom raz funkcję przygotujArkusz');
  return SpreadsheetApp.openById(id);
}

function zakladka(nazwa) {
  const s = otworzArkusz().getSheetByName(nazwa);
  if (!s) throw new Error('w arkuszu nie ma zakładki ' + nazwa);
  return s;
}

function wiersze(nazwa) {  // wiersze z datą w pierwszej kolumnie: { data: „2026-12-23”, reszta: [pozostałe kolumny] }
  const s = zakladka(nazwa), strefa = s.getParent().getSpreadsheetTimeZone();
  return s.getDataRange().getValues().slice(1).filter(w => w[0] && w[0].getTime).map(w => ({ data: Utilities.formatDate(w[0], strefa, 'yyyy-MM-dd'), reszta: w.slice(1) }));
}

function liczba(x) { return typeof x === 'number' ? x : Number(String(x || 0).replace(/[^\d,.-]/g, '').replace(/[.,](?=.*[.,])/g, '').replace(',', '.')) || 0; }

function przed(d, n) { const x = dzien(d); return Utilities.formatDate(new Date(x.getFullYear(), x.getMonth(), x.getDate() - n, 12), Session.getScriptTimeZone(), 'yyyy-MM-dd'); }

function ostatnie(n, dzis, f) { return Array(n).fill(0).map((_, i) => Math.round(f(przed(dzis, n - 1 - i)) * 100) / 100); }
