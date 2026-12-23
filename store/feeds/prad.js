// Day-ahead electricity prices. Data: Bundesnetzagentur | SMARD.de via energy-charts.info (CC BY 4.0), in EUR; converted at the ECB rate.
// Only the zones that Energy-Charts gives under CC BY 4.0 are used; the licence is checked in every answer.
const ZONES = {   // zone: name, time zone, currency
  PL: ['Polska', 'Poland', 'Europe/Warsaw', 'PLN'], 'DE-LU': ['Niemcy i Luksemburg', 'Germany and Luxembourg', 'Europe/Berlin', 'EUR'],
  AT: ['Austria', 'Austria', 'Europe/Vienna', 'EUR'], BE: ['Belgia', 'Belgium', 'Europe/Brussels', 'EUR'], CZ: ['Czechy', 'Czechia', 'Europe/Prague', 'CZK'],
  DK1: ['Dania (zachód)', 'Denmark (west)', 'Europe/Copenhagen', 'DKK'], DK2: ['Dania (wschód)', 'Denmark (east)', 'Europe/Copenhagen', 'DKK'],
  FR: ['Francja', 'France', 'Europe/Paris', 'EUR'], NL: ['Holandia', 'Netherlands', 'Europe/Amsterdam', 'EUR'],
  NO2: ['Norwegia (południe, NO2)', 'Norway (south, NO2)', 'Europe/Oslo', 'NOK'], SI: ['Słowenia', 'Slovenia', 'Europe/Ljubljana', 'EUR'],
  CH: ['Szwajcaria', 'Switzerland', 'Europe/Zurich', 'CHF'], SE4: ['Szwecja (południe, SE4)', 'Sweden (south, SE4)', 'Europe/Stockholm', 'SEK'],
  HU: ['Węgry', 'Hungary', 'Europe/Budapest', 'HUF'], 'IT-North': ['Włochy (północ)', 'Italy (north)', 'Europe/Rome', 'EUR']
};
const UNITS = { EUR: ['ct', 100], PLN: ['gr', 100], DKK: ['ore', 100], NOK: ['ore', 100], SEK: ['ore', 100], CHF: ['Rp.', 100], CZK: ['CZK', 1], HUF: ['Ft', 1] };

module.exports = async ({ get, timeline, local, now, sleep, fresh }) => {
  const rates = Object.assign({ EUR: 1 }, (await get('https://api.frankfurter.dev/v1/latest?base=EUR')).rates), files = {}, problems = [];
  const iso = n => new Date((now + n * 86400) * 1000).toISOString().slice(0, 10);
  for (const [zone, [, , tz, currency]] of Object.entries(ZONES)) {
    files[zone] = null;
    if (fresh(zone, 12)) continue;       // tomorrow's prices are known after 13:00
    try {
      const d = await get('https://api.energy-charts.info/price?bzn=' + zone + '&start=' + iso(-1) + '&end=' + iso(2));
      if (!/CC BY 4\.0/.test(d.license_info || '')) { files[zone] = false; problems.push(zone + ' is not under CC BY 4.0 any more'); continue; }
      const [unit, k] = UNITS[currency], sum = {};      // '2026-12-23' -> the average of each hour
      d.unix_seconds.forEach((s, i) => {
        if (d.price[i] === null) return;
        const t = local(s, tz), day = sum[t.iso] = sum[t.iso] || Array(24).fill(0).map(() => []);
        day[t.h].push(d.price[i] * rates[currency] / 1000 * k);
      });
      const round = x => k === 1 && currency !== 'HUF' ? Math.round(x * 100) / 100 : Math.round(x);
      const prices = {};
      Object.entries(sum).forEach(([day, h]) => {
        if (h.filter(x => x.length).length < 23) return;      // the day of the time change has no hour 2
        prices[day] = h.map(x => x.length ? round(x.reduce((a, b) => a + b, 0) / x.length) : null).map((x, i, l) => x === null ? l[i - 1] : x);
      });
      const cheapest = (p, from) => { let a = from; for (let h = from; h < 23; h++) if (p[h] + p[h + 1] < p[a] + p[a + 1]) a = h; return a; };
      const hours = a => a + ':00–' + (a + 2) + ':00';
      files[zone] = timeline(48, tz, t => {
        const p = prices[t.iso], q = prices[t.day(1).iso];
        if (!p) return undefined;
        const a = t.h < 23 ? cheapest(p, t.h) : -1, b = q && t.h >= 20 ? cheapest(q, 0) : -1, tomorrow = b >= 0 && (a < 0 || q[b] + q[b + 1] < p[a] + p[a + 1]), v = String(p[t.h]);
        return {
          title: { pl: 'Prąd teraz', en: 'Electricity now' }, value: { pl: v.replace('.', ','), en: v }, unit: unit + '/kWh', chart: p, mark: t.h, warn: p.slice().sort((x, y) => x - y)[18],
          text: tomorrow ? { pl: 'najtaniej jutro ' + hours(b), en: 'cheapest tomorrow ' + hours(b) } : a < 0 ? { pl: 'cena giełdowa', en: 'wholesale price' }
            : a === t.h ? { pl: 'teraz jest najtaniej', en: 'cheapest right now' } : { pl: 'najtaniej ' + hours(a), en: 'cheapest ' + hours(a) }
        };
      });
    } catch (e) { problems.push(zone + ': ' + e.message); }
    await sleep(Number(process.env.STORE_PAUSE) || 1500);
  }
  return { files, problems, opt: { strefa: Object.entries(ZONES).map(([id, [pl, en]]) => [id, { pl, en }]) } };
};
