// Dayseemore OS – karta „youtube”: subskrypcje i wyświetlenia Twojego kanału. Dodatek do karty.gs (osobny plik projektu).
// Najpierw w edytorze: Usługi + → YouTube Data API v3 → Dodaj.

const KANAL = '';        // puste = kanał konta, na którym działa skrypt; albo identyfikator dowolnego kanału (UC…)

const KARTY_YOUTUBE = {
  youtube: {
    minuty: 60,
    rob: (_, t) => {
      if (typeof YouTube === 'undefined') throw new Error('dodaj usługę YouTube Data API v3');
      const k = (YouTube.Channels.list('snippet,statistics', KANAL ? { id: KANAL } : { mine: true }).items || [])[0];
      if (!k) throw new Error('nie znaleziono kanału');
      const s = k.statistics, p = PropertiesService.getScriptProperties(), dzis = czas(t, 'yyyy-MM-dd'), h = JSON.parse(p.getProperty('youtube') || '{}');
      h[dzis] = Number(s.viewCount);        // stan z końca każdego dnia: różnice dają wyświetlenia na dobę
      const daty = Object.keys(h).sort().slice(-15), nowe = {};
      daty.forEach(d => nowe[d] = h[d]);
      p.setProperty('youtube', JSON.stringify(nowe));
      const doba = daty.slice(1).map((d, i) => Math.max(0, nowe[d] - nowe[daty[i]]));
      const krotko = n => n >= 1e6 ? (n / 1e6).toFixed(1).replace('.', ',') + ' mln' : n >= 1e4 ? (n / 1e3).toFixed(1).replace('.', ',') + ' tys.' : String(n);
      const ukryte = s.hiddenSubscriberCount;
      return Object.assign({
        title: tekst(k.snippet.title), value: krotko(Number(ukryte ? s.viewCount : s.subscriberCount)), unit: ukryte ? 'wyświetleń' : 'subskrypcji',
        text: doba.length ? 'dziś wyświetleń: ' + doba[doba.length - 1] : 'wyświetleń: ' + krotko(Number(s.viewCount))
      }, doba.length >= 3 ? { chart: doba, mark: doba.length - 1 } : {});
    }
  }
};
