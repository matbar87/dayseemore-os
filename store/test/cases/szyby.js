const net = (t, rh, cloud, snow = 0) => ({ 'http://api.open-meteo.com/v1/forecast?latitude=52.23&longitude=21.01': { hourly: { temperature_2m: Array(48).fill(0).map((_, h) => t(h)), relative_humidity_2m: Array(48).fill(rh), cloud_cover: Array(48).fill(cloud), snowfall: Array(48).fill(0).map((_, h) => h === 28 ? snow : 0) } } });
const evening = '2026-12-23T18:00:00Z', early = '2026-12-23T05:30:00Z';
module.exports = [
  { time: evening, net: net(h => h > 22 && h < 32 ? -3.4 : 2, 90, 10), pl: { title: 'Szyby jutro rano', value: -3, unit: '°C', text: 'Szron: wyjdź 5 minut wcześniej' }, en: { title: 'Car tomorrow', value: -3, text: 'Frost: leave 5 minutes earlier' } },
  { time: evening, net: net(() => -1, 90, 100, 2.1), pl: { value: -1, text: 'Śnieg do odśnieżenia' }, en: { text: 'Snow to clear' } },
  { time: evening, net: net(() => 4, 90, 100), pl: { value: 4, text: 'Bez skrobania' }, en: { text: 'No scraping needed' } },
  { time: early, net: net(h => h < 8 ? 2 : 9, 90, 10), pl: { title: 'Szyby dziś rano', value: 2, text: 'Szron: wyjdź 5 minut wcześniej' }, en: { title: 'Car this morning' } },
  { time: evening, net: net(() => 8, 90, 10), pl: null, en: null }
];
