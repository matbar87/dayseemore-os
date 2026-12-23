// Builds everything the devices and the panel read: node build.js <previous output> <output>
//   catalog.json  the list of modules shown in the panel      google.gs  cards that need Google (added to the user's own script)
//   img/          previews                                    <module>/  ready data of the modules that have a file in feeds/
// No dependencies. When a source fails, its previous files stay until they expire; when all of them have expired, the module leaves the catalogue.
const fs = require('fs'), path = require('path');
const [OLD, OUT] = process.argv.slice(2).map(p => path.resolve(p));
const NOW = Number(process.env.STORE_NOW) || Math.floor(Date.now() / 1000);
const CATEGORIES = {
  niebo: { pl: 'Pogoda i niebo', en: 'Weather and sky' }, dom: { pl: 'Dom i miasto', en: 'Home and city' }, kalendarz: { pl: 'Kalendarz', en: 'Calendar' },
  finanse: { pl: 'Finanse', en: 'Finance' }, google: { pl: 'Poczta i arkusze', en: 'Mail and sheets' }
};
const sleep = ms => new Promise(r => setTimeout(r, ms));
const read = f => { try { return JSON.parse(fs.readFileSync(f, 'utf8')); } catch (e) { return null; } };
const problems = [];

const memory = {};
function get(url) {     // JSON from the internet; three attempts, each address once per run
  return memory[url] = memory[url] || (async () => {
    for (let i = 0; ; i++) {
      try {
        const r = await fetch(url, { signal: AbortSignal.timeout(20000), headers: { 'User-Agent': 'dayseemore-store' } });
        if (!r.ok) throw new Error('HTTP ' + r.status);
        return await r.json();
      } catch (e) {
        if (i === 2) throw new Error(new URL(url).host + ': ' + e.message);
        await sleep((i + 1) * (Number(process.env.STORE_PAUSE) || 4000));
      }
    }
  })();
}

const formats = {};
function local(epoch, tz) {   // the time on the clock in the given zone; day(n) = the date in n days
  const f = formats[tz] = formats[tz] || new Intl.DateTimeFormat('en-CA', { timeZone: tz, hourCycle: 'h23', year: 'numeric', month: 'numeric', day: 'numeric', hour: 'numeric', minute: 'numeric' });
  const p = Object.fromEntries(f.formatToParts(epoch * 1000).map(x => [x.type, Number(x.value)]));
  return Object.assign(date(p.year, p.month, p.day), { epoch, h: p.hour, min: p.minute });
}
function date(y, m, d) {
  const x = new Date(Date.UTC(y, m - 1, d));
  return {
    y: x.getUTCFullYear(), m: x.getUTCMonth() + 1, d: x.getUTCDate(), wd: x.getUTCDay(), n: x.getTime() / 86400000, iso: x.toISOString().slice(0, 10),
    day: k => date(x.getUTCFullYear(), x.getUTCMonth() + 1, x.getUTCDate() + k)
  };
}

// The card for each hour of the coming "hours", by the clock of the zone. make(t) returns a card, null = nothing to show, undefined = no more data.
function timeline(hours, tz, make) {
  let start = NOW - NOW % 900;
  while (local(start, tz).min) start -= 900;
  const steps = [];
  for (let i = 0; i < hours; i++) {
    const c = make(local(start + i * 3600, tz));
    if (c === undefined) break;
    steps.push([start + i * 3600, c]);
  }
  if (!steps.length) return null;
  const until = steps[steps.length - 1][0] + 3600, cards = steps.map(s => s[1]).filter(Boolean), at = [];
  if (!cards.length) return { until };
  cards.forEach(c => Object.entries(c).forEach(([k, v]) => { if (v.pl !== undefined && v.pl === v.en) c[k] = v.pl; }));
  const json = JSON.stringify, same = Object.keys(cards[0]).filter(k => cards.every(c => json(c[k]) === json(cards[0][k]))), card = {};
  same.forEach(k => card[k] = cards[0][k]);
  const now = {};
  let hidden = false;
  steps.forEach(([t, c]) => {      // a step has only the fields that change, null = hidden
    const x = c && Object.fromEntries(Object.entries(c).filter(([k, v]) => !same.includes(k) && json(v) !== now[k]));
    if (x ? hidden || !at.length || Object.keys(x).length : !hidden) at.push([t, x]);
    Object.entries(x || {}).forEach(([k, v]) => now[k] = json(v));
    hidden = !x;
  });
  return { until, card, at };
}

async function feed(m, before) {
  const dir = m.feed, files = {}, put = (id, x) => { files[id] = x; };
  let opt = {};
  const kept = id => { const x = read(path.join(OLD, dir, id + '.json')); return x && x.until > NOW ? x : null; };
  try {
    // fresh(id, hours): the previous file is good for that long, so the source need not be asked again (files[id] = null keeps it)
    const fresh = (id, hours) => !process.env.STORE_FULL && (kept(id) || { until: 0 }).until > NOW + hours * 3600;
    const r = await require('./feeds/' + m.feed + '.js')({ get, timeline, local, date, now: NOW, sleep, fresh });
    opt = r.opt || {};
    (r.problems || []).forEach(p => problems.push(m.id + ': ' + p));
    for (const [id, x] of Object.entries(r.files)) {
      const y = x || (x === null ? kept(id) : null);    // null = keep the previous one, false = it must not be used any more
      if (y) put(id, y);
      else Object.keys(opt).forEach(k => opt[k] = opt[k].filter(o => o[0] !== id));
    }
  } catch (e) {
    problems.push(m.id + ': ' + e.message);
    if (fs.existsSync(path.join(OLD, dir))) fs.readdirSync(path.join(OLD, dir)).forEach(f => { const id = f.replace('.json', ''), x = kept(id); if (x) put(id, x); });
    ((before && before.set) || []).forEach(s => { if (s.opt) opt[s.id] = s.opt; });
  }
  if (!Object.keys(files).length) return false;
  fs.mkdirSync(path.join(OUT, dir), { recursive: true });
  Object.entries(files).forEach(([id, x]) => fs.writeFileSync(path.join(OUT, dir, id + '.json'), JSON.stringify(x)));
  (m.set || []).forEach(s => { if (opt[s.id]) s.opt = opt[s.id]; });
  return true;
}

(async () => {
  fs.rmSync(OUT, { recursive: true, force: true });
  fs.mkdirSync(OUT, { recursive: true });
  const previous = ((read(path.join(OLD, 'catalog.json')) || {}).modules || []), dir = path.join(__dirname, 'modules');
  const list = fs.readdirSync(dir).filter(f => f.endsWith('.json')).map(f => read(path.join(dir, f)) || problems.push(f + ': not a valid JSON')).filter(m => m.id)
    .sort((a, b) => (a.order || 1000) - (b.order || 1000) || (a.id < b.id ? -1 : 1));
  const out = [];
  for (const m of list) {
    if (m.feed && !await feed(m, previous.find(x => x.id === m.id))) { problems.push(m.id + ': no current data, left out of the catalogue'); continue; }
    m.cat = CATEGORIES[m.cat];
    delete m.feed;
    delete m.order;
    out.push(m);
  }
  fs.writeFileSync(path.join(OUT, 'catalog.json'), JSON.stringify({ updated: NOW, modules: out }));
  fs.copyFileSync(path.join(__dirname, 'google.gs'), path.join(OUT, 'google.gs'));
  fs.cpSync(path.join(__dirname, 'img'), path.join(OUT, 'img'), { recursive: true });
  console.log(out.length + ' modules: ' + out.map(m => m.id).join(', '));
  problems.forEach(p => console.log('::warning::' + p));
  if (!out.length) process.exit(1);
})();
