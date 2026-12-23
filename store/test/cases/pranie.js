const net = (t, vpd, rain) => ({ 'http://api.open-meteo.com/v1/forecast?latitude=52.23&longitude=21.01': { hourly: { temperature_2m: Array(48).fill(0).map((_, h) => t(h)), vapour_pressure_deficit: Array(48).fill(0).map((_, h) => vpd(h)), precipitation: Array(48).fill(0).map((_, h) => rain(h)) } } });
const day = h => Math.max(0.1, 1.4 - Math.abs(h % 24 - 14) * 0.15), morning = '2026-06-23T05:10:00Z', evening = '2026-06-23T17:10:00Z';
module.exports = [
  { time: morning, net: net(() => 20, day, h => h === 17 ? 1 : 0), pl: { title: 'Pranie na dworze', value: '7-17', text: 'słupki: tempo schnięcia' }, en: { title: 'Laundry outside', value: '7-17', text: 'bars: drying speed' } },
  { time: evening, net: net(() => 20, day, () => 0), pl: { title: 'Pranie jutro', value: '7-20' }, en: { title: 'Laundry tomorrow' } },
  { time: morning, net: net(() => 20, day, () => 0.5), pl: { value: 'nie', text: 'będzie padać' }, en: { value: 'no', text: 'rain expected' } },
  { time: morning, net: net(() => 1, day, () => 0), pl: { value: 'nie', text: 'za zimno' }, en: { text: 'too cold' } },
  { time: morning, net: net(() => 12, () => 0.1, () => 0), pl: { value: 'nie', text: 'za wilgotno' }, en: { text: 'too humid' } }
];
