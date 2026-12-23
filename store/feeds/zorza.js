// The highest Kp index in the coming 24 hours. Data: NOAA SWPC (public domain).
const URL = 'https://services.swpc.noaa.gov/products/noaa-planetary-k-index-forecast.json';

module.exports = async ({ get, timeline }) => {
  const all = (await get(URL)).map(x => Array.isArray(x) ? { time_tag: x[0], kp: x[1] } : x).filter(x => !isNaN(x.kp))
    .map(x => ({ kp: Number(x.kp), from: Date.parse(String(x.time_tag).slice(0, 19).replace(' ', 'T') + 'Z') / 1000 }));
  const files = {}, end = Math.max(...all.map(x => x.from)) + 10800;
  for (const min of [4, 5, 6, 7, 8]) {
    files[min] = timeline(48, 'UTC', t => {
      if (t.epoch + 6 * 3600 > end) return undefined;
      const next = all.filter(x => x.from > t.epoch - 10800 && x.from < t.epoch + 86400), m = next.reduce((a, b) => b.kp > a.kp ? b : a);
      if (m.kp < min) return null;
      const h = Math.round((m.from - t.epoch) / 3600), kp = m.kp.toFixed(1);
      return {
        title: { pl: 'Zorza', en: 'Aurora' }, value: { pl: kp.replace('.', ','), en: kp }, unit: 'Kp', chart: next.map(x => x.kp), warn: min,
        text: h > 0 ? { pl: 'najsilniej za ' + h + ' h, w ciemności', en: 'strongest in ' + h + ' h, if it is dark' } : { pl: 'teraz, jeśli jest ciemno', en: 'now, if it is dark' }
      };
    });
  }
  return { files };
};
