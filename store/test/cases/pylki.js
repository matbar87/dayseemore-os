const wave = max => Array(24).fill(0).map((_, h) => Math.round(max * (0.55 + 0.45 * Math.cos((h - 13) / 24 * 2 * Math.PI)))), none = Array(24).fill(0);
const net = o => ({ 'http://air-quality-api.open-meteo.com/v1/air-quality?latitude=52.23&longitude=21.01': { hourly: { alder_pollen: none, birch_pollen: none, grass_pollen: none, mugwort_pollen: none, ragweed_pollen: none, ...o } } });
const time = '2026-04-20T08:00:00Z', birch = wave(104), grass = wave(40);
module.exports = [
  { time, net: net({ birch_pollen: birch, grass_pollen: grass }), pl: { title: 'Pyłki: brzoza', value: birch[10], unit: 'ziaren/m³', text: 'najmniej o 23:00', bars: 24, mark: 10 }, en: { title: 'Pollen: birch', unit: 'grains/m³', text: 'lowest at 23:00' } },
  { time, set: { g: '3' }, net: net({ birch_pollen: birch, grass_pollen: grass }), pl: { title: 'Pyłki: trawy', value: grass[10] }, en: { title: 'Pollen: grasses' } },
  { time, set: { g: '5' }, net: net({ ragweed_pollen: grass }), pl: { title: 'Pyłki: ambrozja' }, en: { title: 'Pollen: ragweed' } },
  { time, net: net({ birch_pollen: wave(6) }), pl: null, en: null },
  { time, net: net({ alder_pollen: Array(24).fill(null), birch_pollen: Array(24).fill(null) }), pl: null, en: null }     // outside Europe
];
