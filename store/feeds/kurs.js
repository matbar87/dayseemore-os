// Reference exchange rates of the European Central Bank (free to reuse with the source given), read through frankfurter.dev.
const NAMES = {
  AUD: 'dolar australijski', BRL: 'real brazylijski', CAD: 'dolar kanadyjski', CHF: 'frank szwajcarski', CNY: 'juan chiński', CZK: 'korona czeska', DKK: 'korona duńska', EUR: 'euro',
  GBP: 'funt brytyjski', HKD: 'dolar hongkoński', HUF: 'forint węgierski', IDR: 'rupia indonezyjska', ILS: 'szekel izraelski', INR: 'rupia indyjska', ISK: 'korona islandzka', JPY: 'jen japoński',
  KRW: 'won południowokoreański', MXN: 'peso meksykańskie', MYR: 'ringgit malezyjski', NOK: 'korona norweska', NZD: 'dolar nowozelandzki', PHP: 'peso filipińskie', PLN: 'złoty polski',
  RON: 'lej rumuński', SEK: 'korona szwedzka', SGD: 'dolar singapurski', THB: 'bat tajski', TRY: 'lira turecka', USD: 'dolar amerykański', ZAR: 'rand południowoafrykański'
};

module.exports = async ({ get, now }) => {
  const from = new Date((now - 31 * 86400) * 1000).toISOString().slice(0, 10);
  const d = (await get('https://api.frankfurter.dev/v1/' + from + '..?base=EUR')).rates, english = await get('https://api.frankfurter.dev/v1/currencies'), dates = Object.keys(d).sort();
  dates.forEach(x => d[x].EUR = 1);
  const last = dates[dates.length - 1], list = Object.keys(d[last]).sort(), files = {}, two = s => ({ pl: s.replace('.', ','), en: s });
  const until = Date.parse(last) / 1000 + 7 * 86400;       // longer than any break in publishing
  for (const a of list) for (const b of list) {
    if (a === b) continue;
    const rate = dates.map(x => d[x][a] && d[x][b] ? d[x][b] / d[x][a] : null).filter(Boolean), x = rate[rate.length - 1];
    let n = 1;
    while (x * n < 0.1) n *= 100;
    const v = x * n, change = (x / rate[0] - 1) * 100, min = Math.min(...rate), max = Math.max(...rate), sign = Math.abs(change) < 0.05 ? '' : change > 0 ? '+' : '−', c = sign + Math.abs(change).toFixed(1);
    files[a + '-' + b] = {
      until, card: {
        title: n + ' ' + a, value: two(v.toFixed(v >= 1000 ? 0 : v >= 100 ? 1 : v >= 10 ? 2 : 3)), unit: b,
        text: { pl: c.replace('.', ',') + '% w miesiąc', en: c + '% in a month' },
        chart: rate.map(y => Number((y * n).toPrecision(6))), min: Number(((min - (max - min || x * 0.01) * 0.3) * n).toPrecision(6)), mark: rate.length - 1
      }, at: []
    };
  }
  const opt = list.map(x => [x, { pl: x + ' – ' + (NAMES[x] || english[x]), en: x + ' – ' + english[x] }]);
  return { files, opt: { z: opt, na: opt } };
};
