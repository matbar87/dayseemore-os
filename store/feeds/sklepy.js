// Sunday shopping in Poland, calculated from the law: Dz.U. 2018 poz. 305 (as amended) and Dz.U. 1951 nr 4 poz. 28 (public holidays).
const DAYS = ['niedziela', 'poniedziałek', 'wtorek', 'środa', 'czwartek', 'piątek', 'sobota'];
const MONTHS = 'stycznia,lutego,marca,kwietnia,maja,czerwca,lipca,sierpnia,września,października,listopada,grudnia'.split(',');

module.exports = async ({ timeline, date }) => {
  const easter = y => {
    const a = y % 19, b = Math.floor(y / 100), c = y % 100, d = (19 * a + b - Math.floor(b / 4) - Math.floor((b - Math.floor((b + 8) / 25) + 1) / 3) + 15) % 30;
    const e = (32 + 2 * (b % 4) + 2 * Math.floor(c / 4) - d - c % 4) % 7, f = d + e - 7 * Math.floor((a + 11 * d + 22 * e) / 451) + 114;
    return date(y, Math.floor(f / 31), f % 31 + 1);
  };
  const holiday = x => [0, 1, 49, 60].includes(x.n - easter(x.y).n) || ['1.1', '6.1', '1.5', '3.5', '15.8', '1.11', '11.11', '24.12', '25.12', '26.12'].includes(x.d + '.' + x.m);
  const open = x => {  // the last Sunday of January, April, June and August; the one before Easter; three before Christmas
    if (x.wd || holiday(x)) return false;
    return x.day(7).m !== x.m && [1, 4, 6, 8].includes(x.m) || easter(x.y).n - x.n === 7 || x.m === 12 && x.d < 24 && x.d >= 3;
  };
  const text = x => x.d + ' ' + MONTHS[x.m - 1];
  return {
    files: {
      pl: timeline(240, 'Europe/Warsaw', t => {
        const sunday = t.day((7 - t.wd) % 7);
        let next = sunday, free = t.day(0);
        while (!open(next)) next = next.day(7);
        while (!holiday(free) || !free.wd) free = free.day(1);
        return {
          title: 'Sklepy w niedzielę', value: open(sunday) ? 'otwarte' : 'zamknięte',
          text: (open(sunday) ? '' : 'Handlowa: ' + text(next) + '. ') + 'Święto: ' + DAYS[free.wd] + ' ' + text(free) + '.'
        };
      })
    }
  };
};
