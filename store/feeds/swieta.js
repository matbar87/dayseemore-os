// Days to the next nationwide public holiday. Data: Nager.Date (MIT). The files cover 10 days and are made again after 5.
const ZONES = { US: 'America/Chicago', CA: 'America/Toronto', BR: 'America/Sao_Paulo', AU: 'Australia/Sydney', RU: 'Europe/Moscow', MX: 'America/Mexico_City', ID: 'Asia/Jakarta', KZ: 'Asia/Almaty',
  AR: 'America/Argentina/Buenos_Aires', CL: 'America/Santiago', EC: 'America/Guayaquil', ES: 'Europe/Madrid', PT: 'Europe/Lisbon', NZ: 'Pacific/Auckland', UA: 'Europe/Kyiv', CN: 'Asia/Shanghai',
  DE: 'Europe/Berlin', GL: 'America/Nuuk', MN: 'Asia/Ulaanbaatar', PG: 'Pacific/Port_Moresby', CD: 'Africa/Kinshasa', CY: 'Asia/Nicosia', VN: 'Asia/Ho_Chi_Minh', TR: 'Europe/Istanbul' };
const REGIONS = {   // countries where most holidays depend on the region
  GB: { ENG: ['Anglia i Walia', 'England and Wales'], SCT: ['Szkocja', 'Scotland'], NIR: ['Irlandia Północna', 'Northern Ireland'] },
  DE: { BW: 'Baden-Württemberg', BY: 'Bayern', BE: 'Berlin', BB: 'Brandenburg', HB: 'Bremen', HH: 'Hamburg', HE: 'Hessen', MV: 'Mecklenburg-Vorpommern', NI: 'Niedersachsen', NW: 'Nordrhein-Westfalen',
    RP: 'Rheinland-Pfalz', SL: 'Saarland', SN: 'Sachsen', ST: 'Sachsen-Anhalt', SH: 'Schleswig-Holstein', TH: 'Thüringen' }
};
const POLISH = { "New Year's Day": 'Nowy Rok', Epiphany: 'Trzech Króli', 'Good Friday': 'Wielki Piątek', 'Easter Sunday': 'Wielkanoc', 'Easter Monday': 'Poniedziałek Wielkanocny', 'Labour Day': 'Święto Pracy',
  'Labor Day': 'Święto Pracy', 'Ascension Day': 'Wniebowstąpienie', Pentecost: 'Zielone Świątki', 'Whit Monday': 'Poniedziałek Zielonoświątkowy', 'Corpus Christi': 'Boże Ciało',
  'Assumption Day': 'Wniebowzięcie NMP', 'Assumption of the Virgin Mary': 'Wniebowzięcie NMP', "All Saints' Day": 'Wszystkich Świętych', "All Saints Day": 'Wszystkich Świętych', 'Christmas Eve': 'Wigilia',
  'Christmas Day': 'Boże Narodzenie', 'Boxing Day': 'Drugi dzień świąt', "St. Stephen's Day": 'Drugi dzień świąt', "Saint Stephen's Day": 'Drugi dzień świąt', "New Year's Eve": 'Sylwester',
  'Independence Day': 'Dzień Niepodległości', 'National Day': 'Święto narodowe', 'Constitution Day': 'Święto Konstytucji', 'Thanksgiving Day': 'Święto Dziękczynienia', Thanksgiving: 'Święto Dziękczynienia' };
const plain = s => s.replace(/ß/g, 'ss').replace(/[^\u0020-\u007e]/g, c => 'ąćęłńóśźżĄĆĘŁŃÓŚŹŻ–'.includes(c) ? c : c.normalize('NFD').replace(/[^\u0020-\u007e]/g, '')).trim();

module.exports = async ({ get, timeline, now, sleep, fresh }) => {
  const year = new Date(now * 1000).getUTCFullYear(), files = {}, opt = [], problems = [];
  const pl = new Intl.DisplayNames('pl', { type: 'region' }), en = new Intl.DisplayNames('en', { type: 'region' });
  for (const { countryCode: c } of await get('https://date.nager.at/api/v3/AvailableCountries')) {
    const tz = ZONES[c] || (new Intl.Locale('und-' + c).getTimeZones?.() || new Intl.Locale('und-' + c).timeZones || ['UTC'])[0];
    const regions = REGIONS[c] ? Object.entries(REGIONS[c]) : [['', '']];
    let list = null;
    if (!regions.every(([r]) => fresh(c + (r && '-' + r), 120))) try {
      list = [];
      for (const y of [year, year + 1]) list.push(...await get('https://date.nager.at/api/v3/PublicHolidays/' + y + '/' + c));
      list = list.filter(x => x.types.includes('Public')).sort((a, b) => a.date < b.date ? -1 : 1);
    } catch (e) { list = null; problems.push(c + ': ' + e.message); }
    for (const [r, name] of regions) {
      const id = c + (r && '-' + r), of = l => l + (r ? ': ' + (Array.isArray(name) ? name[l === pl.of(c) ? 0 : 1] : name) : '');
      opt.push([id, { pl: of(pl.of(c)), en: of(en.of(c)) }]);
      files[id] = list && timeline(240, tz, t => {
        const x = list.find(y => y.date >= t.iso && (y.global || r && (y.counties || []).includes(id)));
        if (!x) return undefined;
        const n = Date.parse(x.date) / 86400000 - t.n, english = plain(x.name), [, m, d] = x.date.split('-').map(Number);
        const on = { pl: ', ' + d + '.' + String(m).padStart(2, '0'), en: ', ' + 'JanFebMarAprMayJunJulAugSepOctNovDec'.substr(m * 3 - 3, 3) + ' ' + d };
        return Object.assign({ title: { pl: 'Dzień wolny', en: 'Public holiday' }, text: { pl: (c === 'PL' ? x.localName : POLISH[x.name] || english) + (n ? on.pl : ''), en: english + (n ? on.en : '') } },
          n > 1 ? { value: n, unit: { pl: 'dni', en: 'days' } } : { value: n ? { pl: 'jutro', en: 'tomorrow' } : { pl: 'dziś', en: 'today' }, unit: '' });
      });
    }
    if (list) await sleep(100);
  }
  opt.sort((a, b) => a[1].en < b[1].en ? -1 : 1);
  return { files, problems, opt: { kraj: opt } };
};
