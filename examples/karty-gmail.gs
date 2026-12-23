// Dayseemore OS – karty z Gmaila: paczki, rachunki. Dodatek do karty.gs (wklej jako osobny plik projektu).
// Google zapyta o dostęp do Gmaila. Skrypt tylko czyta wiadomości; kodów odbioru nie pokazuje.
// Firmy zmieniają treść maili: gdy karta czegoś nie rozpoznaje, dopisz słowa poniżej.

const KURIERZY = ['inpost.pl', 'dpd.com.pl', 'dhl.com', 'gls-poland.com', 'orlenpaczka.pl', 'pocztex.pl', 'poczta-polska.pl', 'ups.com', 'fedex.com'];
const PACZKA_CZEKA = /czeka na (ciebie|odbiór|odebranie)|gotowa do odbioru|do odbioru w|możesz (już )?(ją )?odebrać|(umieszczona|dostarczona|jest już) (w|do) (paczkoma|punkc|automa)/i;
const PACZKA_DZIS = /(dziś|dzisiaj)\S* (dostarczymy|doręczymy|kurier)|(doręczymy|dostarczymy|doręczona|dostarczona) (dziś|dzisiaj)|wydana (kurierowi )?do doręczenia/i;
const PACZKA_ODEBRANA = /odebrana|odebrałeś|odebrano|doręczona|doręczono|doręczyliśmy|dostarczona|dostarczono|zwrócona/i;
const ETYKIETA_RACHUNKI = 'Rachunki';    // maile z tą etykietą; po zapłaceniu zdejmij etykietę

const KARTY_GMAIL = {
  // Paczki do odbioru i takie, które dziś wiezie kurier. Liczy się najnowszy mail o danej paczce.
  paczki: {
    minuty: 15,
    rob: (_, t) => {
      const watki = GmailApp.search('newer_than:7d from:(' + KURIERZY.join(' OR ') + ')', 0, 20), paczki = {};
      const stan = s => PACZKA_CZEKA.test(s) ? 'czeka' : PACZKA_DZIS.test(s) ? 'dzis' : PACZKA_ODEBRANA.test(s) ? 'odebrana' : '';
      [].concat.apply([], GmailApp.getMessagesForThreads(watki)).sort((a, b) => a.getDate() - b.getDate()).forEach(m => {
        const temat = m.getSubject() || '', tresc = (m.getPlainBody() || '').slice(0, 4000), s = stan(temat) || stan(tresc);
        const numer = (temat + ' ' + tresc).match(/\b(\d{24}|\d{20}|\d{14}|\d{13}[A-Z]|\d{11}|1Z[0-9A-Z]{16})\b/);
        if (s) paczki[numer ? numer[1] : m.getThread().getId()] = { stan: s, od: czas(m.getDate(), 'yyyy-MM-dd'), kto: nadawca(m.getFrom()) };
      });
      const dzis = czas(t, 'yyyy-MM-dd'), lista = Object.keys(paczki).map(k => paczki[k]);
      const czeka = lista.filter(p => p.stan === 'czeka').sort((a, b) => a.od < b.od ? -1 : 1), wiezie = lista.filter(p => p.stan === 'dzis' && p.od === dzis);
      const jedzie = wiezie.length ? 'Dziś u kuriera: ' + wiezie.map(p => p.kto).join(', ') : '';
      if (!czeka.length) return wiezie.length ? { title: 'Paczka', value: 'dziś', text: jedzie } : null;
      const ile = dni(czeka[0].od, dzis), od = ile > 1 ? 'od ' + ile + ' dni' : ile ? 'od wczoraj' : 'od dziś';
      return { title: 'Paczki', value: czeka.length, unit: 'do odbioru', text: czeka[0].kto + ', ' + od + (jedzie ? '. ' + jedzie : '') };
    }
  },

  // Najbliższy termin płatności z maili z etykietą.
  rachunki: {
    minuty: 60,
    rob: (_, t) => {
      const etykieta = GmailApp.getUserLabelByName(ETYKIETA_RACHUNKI), dzis = czas(t, 'yyyy-MM-dd');
      if (!etykieta) throw new Error('w Gmailu nie ma etykiety ' + ETYKIETA_RACHUNKI);
      const lista = GmailApp.getMessagesForThreads(etykieta.getThreads(0, 20)).map(w => {
        const m = w[w.length - 1], s = (m.getSubject() || '') + '\n' + (m.getPlainBody() || '');
        const termin = s.match(/(?:termin\w*\s+(?:płatności|zapłaty)|płatn\S*\s+do|zapłać\s+do|zapłaty\s+do)\D{0,40}(\d{4}-\d\d-\d\d|\d{1,2}[.\/-]\d{1,2}[.\/-]\d{4}|\d{1,2} [a-zńśź]+ \d{4})/i);
        const kwota = s.match(/(?:do zapłaty|kwota|należność|razem)[^\d]{0,40}(\d[\d \u00a0]*[.,]\d\d)\s*(?:zł|PLN)/i);
        return { data: termin && dataZTekstu(termin[1]), kwota: kwota ? kwota[1].replace(/\s/g, '').replace('.', ',') + ' zł' : '', kto: nadawca(m.getFrom()) };
      }).filter(x => x.data).map(x => Object.assign(x, { za: dni(dzis, x.data) })).filter(x => x.za >= -14 && x.za <= 21).sort((a, b) => a.za - b.za);
      if (!lista.length) return null;
      const x = lista[0];
      return Object.assign({ title: x.za < 0 ? 'Po terminie' : 'Do zapłaty', text: [x.kto, x.kwota].filter(String).join(', ') + (lista.length > 1 ? ' i ' + (lista.length - 1) + ' kolejne' : '') },
        x.za < 0 ? { value: -x.za, unit: x.za === -1 ? 'dzień temu' : 'dni temu' } : zaDni(x.za));
    }
  }
};

function nadawca(s) {  // „"InPost" <powiadomienia@inpost.pl>” -> „InPost”
  const nazwa = s.replace(/\s*<[^>]*>\s*$/, '').replace(/^"|"$/g, '').trim();
  return tekst(nazwa || s).slice(0, 28);
}

function dataZTekstu(s) {  // „30.12.2026”, „2026-12-30” albo „30 grudnia 2026” -> „2026-12-30”
  const dwa = n => ('0' + n).slice(-2);
  let m = s.match(/^(\d{4})-(\d\d)-(\d\d)$/);
  if (m) return s;
  if ((m = s.match(/^(\d{1,2})[.\/-](\d{1,2})[.\/-](\d{4})$/))) return m[3] + '-' + dwa(m[2]) + '-' + dwa(m[1]);
  m = s.match(/^(\d{1,2}) (\S+) (\d{4})$/);
  const mies = m ? MIESIACE.indexOf(m[2].toLowerCase()) : -1;
  return mies >= 0 ? m[3] + '-' + dwa(mies + 1) + '-' + dwa(m[1]) : null;
}
