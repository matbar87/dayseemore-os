// Dayseemore OS – ready-made custom cards for any country: Google Calendar, Google Maps and open data, no API keys.
// Installation: docs/CARDS.md. Polish version of the cards: examples/karty.gs, docs/CARDS-PL.md.
// Sources: Deutscher Wetterdienst via Bright Sky (CC BY 4.0, processed); NOAA SWPC and US National Weather Service; USGS;
// Energy-Charts.info (licence depends on the country, see "license_info" in its replies); Nager.Date; Frankfurter; GBFS feeds of bike operators.

// ===== SET THIS UP =====
// List as many cards as you like, the most important first. The device gets the first 6 that have something to show.
// This file:       trash, birthdays, countdown, week, departures, warnings, frost, laundry, holiday, rates, power, aurora, quake, bikes
// Separate files:  parcels, bills (cards-gmail.gs); budget, habit, weight, stocks (cards-sheets.gs);
//                  storage (cards-drive.gs); youtube (cards-youtube.gs)
const MY_CARDS = ['warnings', 'trash', 'frost', 'birthdays', 'countdown', 'quake', 'aurora', 'laundry', 'rates', 'holiday', 'week'];
const PLACE = { lat: 51.51, lon: -0.13 };     // coordinates from the panel: Weather → Location
const COUNTRY = 'GB';                         // two letters: public holidays; weather warnings work for US and DE
const IMPERIAL = false;                       // true = °F and miles
const CLOCK_24H = true;                       // false = 5:30 PM
const TIME_ZONE = '';                         // empty = the time zone of your Google Calendar
const TRASH = /trash|garbage|rubbish|recycling|refuse|waste|\bbins?\b|compost/i;   // words in calendar event titles
const COUNTDOWN = '#countdown';               // add this to the title or description of an event
const DEPARTURES = { from: '', to: '', start: 6, end: 20 };   // addresses as in Google Maps and the hours when the card is shown
const RATES = { from: 'EUR', to: ['USD', 'GBP'] };            // currencies published by the European Central Bank
const POWER_ZONE = 'DE-LU';                   // day-ahead price zone: AT, BE, CH, CZ, DE-LU, DK1, DK2, FR, HU, IT-North, NL, NO2, PL, SE4, SI…
const AURORA_KP = 5;                          // show from this Kp; about 5 in Scotland, 7 in Germany or the northern US states
const QUAKE = { km: 300, magnitude: 3 };      // earthquakes in the last 24 hours this close and at least this strong
const BIKES = 'https://gbfs.lyft.com/gbfs/2.3/bkn/gbfs.json';   // "Auto-Discovery URL" of your city: github.com/MobilityData/gbfs → systems.csv

// ===== NOTHING TO CHANGE BELOW =====
let zoneCache = TIME_ZONE;
const time = (d, pattern) => Utilities.formatDate(d, zoneCache || (zoneCache = CalendarApp.getDefaultCalendar().getTimeZone()), pattern);
const clock = d => time(d, CLOCK_24H ? 'H:mm' : 'h:mm a');
const hours = (a, b) => {
  const half = h => h % 24 < 12 ? ' AM' : ' PM';
  return CLOCK_24H ? a + '-' + b : (a % 12 || 12) + (half(a) === half(b) ? '' : half(a)) + '-' + (b % 12 || 12) + half(b);
};
const WEEKDAYS = ['Sunday', 'Monday', 'Tuesday', 'Wednesday', 'Thursday', 'Friday', 'Saturday'];
const MONTHS = ['Jan', 'Feb', 'Mar', 'Apr', 'May', 'Jun', 'Jul', 'Aug', 'Sep', 'Oct', 'Nov', 'Dec'];
const day = s => { const [y, m, d] = s.slice(0, 10).split('-').map(Number); return new Date(y, m - 1, d); };   // a date without a time zone
const date = s => MONTHS[day(s).getMonth()] + ' ' + day(s).getDate();      // '2026-12-30' -> 'Dec 30'
const days = (a, b) => Math.round((day(b) - day(a)) / 86400000);           // from '2026-12-24' to '2026-12-30' = 6
const inDays = n => n > 1 ? { value: n, unit: 'days' } : { value: n ? 'tomorrow' : 'today' };
const upper = s => s.charAt(0).toUpperCase() + s.slice(1);
const plain = s => String(s).replace(/ß/g, 'ss').replace(/ø/g, 'o').replace(/Ø/g, 'O').replace(/æ/g, 'ae')
  .replace(/[^\u0020-\u007e]/g, c => 'ąćęłńóśźżĄĆĘŁŃÓŚŹŻ°·–µ³−'.indexOf(c) >= 0 ? c : c.normalize('NFD').replace(/[^\u0020-\u007e]/g, ''));   // the display has Latin letters without accents (and Polish)

// A card: minutes = how long the result is valid (at most until the full hour, up to 60), urls = where the data comes from,
// make = turns the data into a card (null = nothing to show). You can add your own in another file as const MY_OWN_CARDS = { name: {…} }.
const CARDS_BASE = {
  // Trash collection from your calendar: until 10:00 today's, then tomorrow's.
  trash: {
    minutes: 60,
    make: (_, t) => {
      const list = calendarEvents(t, 0, 2).filter(e => TRASH.test(e.title)), today = list.filter(e => e.left === 0), tomorrow = list.filter(e => e.left === 1);
      const these = Number(time(t, 'H')) < 10 && today.length ? today : tomorrow;
      return these.length ? { title: 'Trash collection', value: these === today ? 'today' : 'tomorrow', text: titles(these).join(', ') } : null;
    }
  },

  // Birthdays from the calendar (also from Google Contacts) within 14 days.
  birthdays: {
    minutes: 60,
    make: (_, t) => {
      const list = calendarEvents(t, 0, 15).filter(e => e.left >= 0 && (e.birthday || /birthday/i.test(e.title)));
      if (!list.length) return null;
      return Object.assign({ title: 'Birthday', text: titles(list.filter(e => e.left === list[0].left)).join(', ') }, inDays(list[0].left));
    }
  },

  // Days to the nearest event with #countdown in its title or description (up to a year ahead).
  countdown: {
    minutes: 60,
    make: (_, t) => {
      const e = calendarEvents(t, 0, 366, COUNTDOWN.replace('#', '')).filter(x => (x.title + ' ' + x.description).toLowerCase().indexOf(COUNTDOWN) >= 0)[0];
      if (!e) return null;
      const title = e.title.replace(new RegExp(COUNTDOWN, 'ig'), '').trim();
      return Object.assign({ title: 'Countdown', text: plain(title) + (e.left > 0 ? ', ' + date(e.date) : '') }, e.left < 0 ? { value: 'now' } : inDays(e.left));
    }
  },

  // Hours of meetings this week (calendars chosen in the panel, without all-day and declined events).
  week: {
    minutes: 60,
    make: (_, t) => {
      const today = time(t, 'yyyy-MM-dd'), n = (day(today).getDay() + 6) % 7, h = Array(7).fill(0);
      let end = 0;
      calendars(true).reduce((l, c) => l.concat(c.getEvents(midnight(t, -n), midnight(t, 7 - n))), [])
        .filter(e => !e.isAllDayEvent() && !declined(e)).map(e => [e.getStartTime().getTime(), e.getEndTime().getTime()]).sort((a, b) => a[0] - b[0])
        .forEach(([a, b]) => {     // overlapping meetings count once
          const i = n + days(today, time(new Date(a), 'yyyy-MM-dd')), from = Math.max(a, end);
          if (i >= 0 && i < 7 && b > from) { h[i] += (b - from) / 3600000; end = b; }
        });
      const sum = h.reduce((a, b) => a + b, 0), max = h.indexOf(Math.max.apply(null, h));
      if (!sum) return null;
      return {
        title: 'Meetings this week', value: Math.round(sum * 10) / 10, unit: 'h', chart: h.map(x => Math.round(x * 10) / 10), mark: n,
        text: 'busiest: ' + WEEKDAYS[(max + 1) % 7] + ', ' + Math.round(h[max] * 10) / 10 + ' h'
      };
    }
  },

  // Next public transport departures from address to address. Data: Google Maps.
  departures: {
    minutes: 5,
    make: (_, t) => {
      if (!DEPARTURES.from || !DEPARTURES.to) throw new Error('set the addresses in DEPARTURES');
      const h = Number(time(t, 'H'));
      if (h < DEPARTURES.start || h >= DEPARTURES.end) return null;
      const routes = Maps.newDirectionFinder().setOrigin(DEPARTURES.from).setDestination(DEPARTURES.to).setMode(Maps.DirectionFinder.Mode.TRANSIT)
        .setDepart(t).setAlternatives(true).setLanguage('en').getDirections().routes || [];
      const list = routes.map(x => x.legs[0].steps.filter(s => s.transit_details)[0]).filter(Boolean).map(s => s.transit_details)
        .map(d => ({ t: d.departure_time.value * 1000, line: d.line.short_name || d.line.name || '', stop: d.departure_stop.name }))
        .filter(x => x.t >= t.getTime()).sort((a, b) => a.t - b.t).filter((x, i, l) => !i || x.t !== l[i - 1].t || x.line !== l[i - 1].line);
      if (!list.length) return null;
      const first = clock(new Date(list[0].t)).split(' ');
      return {
        title: 'Departure: ' + list[0].line, value: first[0], unit: first[1] || '',
        text: plain(list[0].stop) + (list.length > 1 ? '. Then ' + list.slice(1, 3).map(x => clock(new Date(x.t)) + ' (' + x.line + ')').join(', ') : '') + ' · Google Maps'
      };
    }
  },

  // Official weather warnings. Data: US National Weather Service (US), Deutscher Wetterdienst via Bright Sky (DE).
  warnings: {
    minutes: 15,
    urls: () => COUNTRY === 'US' ? ['https://api.weather.gov/alerts/active?point=' + PLACE.lat + ',' + PLACE.lon]
      : COUNTRY === 'DE' ? ['https://api.brightsky.dev/alerts?lat=' + PLACE.lat + '&lon=' + PLACE.lon] : [],
    make: ([d], t) => {
      if (!d) return null;
      const order = ['minor', 'moderate', 'severe', 'extreme'], rank = x => order.indexOf(x.level.toLowerCase());
      const list = (d.features ? d.features.map(f => f.properties).filter(p => p.status === 'Actual').map(p => ({ level: p.severity, name: p.event, from: p.onset || p.effective, to: p.ends || p.expires }))
        : d.alerts.map(a => ({ level: a.severity, name: a.event_en, from: a.onset || a.effective, to: a.expires })))
        .filter(x => !x.to || new Date(x.to) > t).sort((a, b) => rank(b) - rank(a));
      if (!list.length) return null;
      const x = list[0], when = s => (time(new Date(s), 'yyyy-MM-dd') === time(t, 'yyyy-MM-dd') ? '' : time(new Date(s), 'EEE') + ' ') + clock(new Date(s));
      return {
        title: 'Weather warning', value: x.level.toLowerCase(),
        text: upper(x.name) + (new Date(x.from) > t ? ' from ' + when(x.from) : '') + (x.to ? ' until ' + when(x.to) : '') + (list.length > 1 ? ' and ' + (list.length - 1) + ' more' : '')
      };
    }
  },

  // Will the car windows need scraping in the morning; hidden when it is warmer than 5 °C. Data: DWD / Bright Sky.
  // An approximate rule: frost, or a clear night down to 3 °C (glass gets colder than the air), and enough humidity.
  frost: {
    minutes: 60,
    urls: t => [forecast(t)],
    make: ([d], t) => {
      const h = byHour(d, t), now = Number(time(t, 'H')), next = now >= 9, morning = next ? 31 : 7;  // 7:00
      let min = 99, ice = false, snow = 0;
      for (let i = next ? Math.max(now, 22) : Math.min(now, morning); i <= morning; i++) {
        const x = h[i];
        if (!x) continue;
        min = Math.min(min, x.temp);
        if (x.snow) snow += x.rain;        // 1 mm of water is about 1 cm of snow
        ice = ice || x.humidity >= 75 && (x.temp <= 0 || x.temp <= 3 && x.clouds < 40);
      }
      if (min > 5) return null;
      return {
        title: next ? 'Car tomorrow' : 'Car this morning', value: Math.round(IMPERIAL ? min * 1.8 + 32 : min), unit: IMPERIAL ? '°F' : '°C',
        text: snow >= 0.5 ? 'Snow to clear: about ' + (IMPERIAL ? Math.ceil(snow / 2.54) + ' in' : Math.ceil(snow) + ' cm') : ice ? 'Frost: leave 5 minutes earlier' : 'No scraping needed'
      };
    }
  },

  // When to hang the laundry outside (from 17:00: tomorrow). Bars: how fast it dries hour by hour. Data: DWD / Bright Sky.
  laundry: {
    minutes: 60,
    urls: t => [forecast(t)],
    make: ([d], t) => {
      const h = byHour(d, t), now = Number(time(t, 'H')), shift = now >= 17 ? 24 : 0, start = shift + (shift ? 7 : Math.max(7, now));
      const speed = [], reasons = { 'rain expected': 0, 'too cold': 0, 'too humid': 0 };
      let from = -1, best = [0, 0];
      for (let i = start; i <= shift + 20; i++) {
        const x = i < shift + 20 && h[i], wet = x && x.rain >= 0.1, cold = x && x.temp < 5;
        const good = x && !wet && !cold && x.dries >= 0.3;
        if (x) speed.push(wet ? 0 : Math.round(x.dries * 100) / 100);
        if (x && !good) reasons[wet ? 'rain expected' : cold ? 'too cold' : 'too humid']++;
        if (good && from < 0) from = i;
        if (!good && from >= 0) { if (i - from > best[1] - best[0]) best = [from, i]; from = -1; }
      }
      if (!speed.length) throw new Error('no forecast');
      const ok = best[1] - best[0] >= 3;
      return {
        title: shift ? 'Laundry tomorrow' : 'Laundry outside', value: ok ? hours(best[0] - shift, best[1] - shift) : 'no', chart: ok ? speed : [],
        text: ok ? 'bars: drying speed' : Object.keys(reasons).sort((a, b) => reasons[b] - reasons[a])[0]
      };
    }
  },

  // The next public holiday (nationwide). Data: Nager.Date, over 100 countries.
  holiday: {
    minutes: 60,
    urls: () => ['https://date.nager.at/api/v3/NextPublicHolidays/' + COUNTRY],
    make: ([d], t) => {
      const x = d.filter(h => h.global)[0] || d[0], left = x ? days(time(t, 'yyyy-MM-dd'), x.date) : -1;
      if (left < 0) return null;
      const w = day(x.date).getDay();
      return Object.assign({ title: 'Public holiday', text: x.name + ', ' + WEEKDAYS[w].slice(0, 3) + ' ' + date(x.date) + (w === 1 || w === 5 ? ' · long weekend' : '') }, inDays(left));
    }
  },

  // Exchange rate and its change over a month. Data: European Central Bank via Frankfurter.
  rates: {
    minutes: 60,
    urls: t => ['https://api.frankfurter.dev/v1/' + time(new Date(t.getTime() - 34 * 86400000), 'yyyy-MM-dd') + '..?base=' + RATES.from + '&symbols=' + RATES.to.join(',')],
    make: ([d]) => {
      const keys = Object.keys(d.rates).sort(), all = c => keys.map(k => d.rates[k][c]), v = all(RATES.to[0]), now = v[v.length - 1];
      const show = x => x >= 100 ? x.toFixed(1) : x >= 10 ? x.toFixed(2) : x.toFixed(4), min = Math.min.apply(null, v), max = Math.max.apply(null, v), p = (now / v[0] - 1) * 100;
      return {
        title: '1 ' + RATES.from, value: show(now), unit: RATES.to[0], chart: v.slice(-24), min: Number((min - (max - min) * 0.3).toPrecision(5)), mark: Math.min(v.length, 24) - 1,
        text: 'month ' + (p >= 0 ? '+' : '-') + Math.abs(p).toFixed(1) + '%' + RATES.to.slice(1, 3).map(c => ' · ' + c + ' ' + show(all(c).pop())).join('')
      };
    }
  },

  // Wholesale electricity price this hour, for dynamic tariffs (without taxes and fees). Data: Energy-Charts.info.
  power: {
    minutes: 60,
    urls: t => ['https://api.energy-charts.info/price?bzn=' + POWER_ZONE + '&start=' + time(t, 'yyyy-MM-dd') + '&end=' + time(t, 'yyyy-MM-dd')],
    make: ([d], t) => {
      const sum = Array(24).fill(0), n = Array(24).fill(0), today = time(t, 'yyyy-MM-dd'), now = Number(time(t, 'H')), c = [];
      d.unix_seconds.forEach((s, i) => {
        const x = new Date(s * 1000), h = Number(time(x, 'H'));
        if (d.price[i] !== null && time(x, 'yyyy-MM-dd') === today) { sum[h] += d.price[i] / 10; n[h]++; }   // EUR/MWh -> cents per kWh
      });
      if (!n[now]) return null;
      sum.forEach((s, h) => c.push(n[h] ? Math.round(s / n[h] * 10) / 10 : c[h - 1] || 0));   // the day the clocks go forward has no hour 2
      let cheap = -1;
      for (let h = now; h < 23; h++) if (cheap < 0 || c[h] + c[h + 1] < c[cheap] + c[cheap + 1]) cheap = h;
      return {
        title: 'Power price now', value: c[now], unit: 'ct/kWh', chart: c, mark: now, warn: c.slice().sort((a, b) => a - b)[18],
        text: cheap < 0 ? 'wholesale price' : cheap === now ? 'cheapest right now' : 'cheapest ' + hours(cheap, cheap + 2)
      };
    }
  },

  // Chance of aurora within 24 hours. Data: NOAA SWPC (public domain).
  aurora: {
    minutes: 60,
    urls: () => ['https://services.swpc.noaa.gov/products/noaa-planetary-k-index-forecast.json'],
    make: ([d], t) => {
      const next = d.map(x => ({ kp: Number(x.kp), from: new Date(String(x.time_tag).slice(0, 19).replace(' ', 'T') + 'Z') }))
        .filter(x => x.kp >= 0 && x.from.getTime() > t.getTime() - 3 * 3600000 && x.from.getTime() < t.getTime() + 24 * 3600000);
      if (!next.length) return null;
      const m = next.reduce((a, b) => b.kp > a.kp ? b : a);
      if (m.kp < AURORA_KP) return null;
      return { title: 'Aurora', value: m.kp.toFixed(1), unit: 'Kp', chart: next.map(x => x.kp), warn: AURORA_KP, text: 'around ' + clock(m.from) + ', look ' + (PLACE.lat < 0 ? 'south' : 'north') };
    }
  },

  // The strongest earthquake nearby in the last 24 hours. Data: USGS (public domain).
  quake: {
    minutes: 15,
    urls: t => ['https://earthquake.usgs.gov/fdsnws/event/1/query?format=geojson&orderby=magnitude&limit=20&latitude=' + PLACE.lat + '&longitude=' + PLACE.lon +
      '&maxradiuskm=' + QUAKE.km + '&minmagnitude=' + QUAKE.magnitude + '&starttime=' + Utilities.formatDate(new Date(t.getTime() - 86400000), 'UTC', "yyyy-MM-dd'T'HH:00:00")],
    make: ([d], t) => {
      if (!d.features.length) return null;
      const p = d.features[0].properties, h = Math.max(0, Math.round((t.getTime() - p.time) / 3600000));
      return { title: 'Earthquake', value: Number(p.mag).toFixed(1), unit: 'magnitude', text: plain(p.place || '') + ', ' + (h ? h + ' h ago' : 'just now') + (d.features.length > 1 ? ' (' + d.features.length + ' in 24 h)' : '') };
    }
  },

  // Bikes at the nearest station (up to 5 km). Data: the operator's GBFS feed, versions 1 to 3.
  bikes: {
    minutes: 5,
    urls: () => {        // the addresses of the station lists are in the discovery file; they rarely change
      const cache = CacheService.getScriptCache(), key = 'gbfs-' + BIKES.slice(-200), ready = cache.get(key);
      if (ready) return JSON.parse(ready);
      const d = JSON.parse(UrlFetchApp.fetch(BIKES, { muteHttpExceptions: true, timeoutSeconds: 8 }).getContentText()).data;
      const feeds = d.feeds || (d.en || d[Object.keys(d)[0]]).feeds;
      const list = ['station_information', 'station_status'].map(n => feeds.filter(f => f.name === n)[0].url);
      cache.put(key, JSON.stringify(list), 6 * 3600);
      return list;
    },
    make: ([info, status]) => {
      const n = {}, name = s => plain(Array.isArray(s.name) ? s.name[0].text : s.name).replace(/\s*\/\s*/g, ' / ').trim();
      status.data.stations.forEach(s => n[s.station_id] = s.is_renting === false || s.is_renting === 0 ? 0 : s.num_bikes_available !== undefined ? s.num_bikes_available : s.num_vehicles_available);
      const km = s => Math.hypot((s.lat - PLACE.lat) * 111, (s.lon - PLACE.lon) * 111 * Math.cos(PLACE.lat * Math.PI / 180));
      const near = info.data.stations.filter(s => n[s.station_id] !== undefined).sort((a, b) => km(a) - km(b)).slice(0, 6);
      if (!near.length || km(near[0]) > 5) return null;
      const s = near[0], k = n[s.station_id], other = near.find(x => n[x.station_id] > 0), m = km(s) * 1000;
      return {
        title: 'Bike sharing', value: k, unit: k === 1 ? 'bike' : 'bikes',
        text: name(s) + (k ? ', ' + (IMPERIAL ? Math.round(m / 80.5) / 20 + ' mi' : Math.round(m / 10) * 10 + ' m') + ' away' : other ? '. Nearest: ' + name(other) + ' (' + n[other.station_id] + ')' : '')
      };
    }
  }
};

function midnight(t, n) {  // midnight in n days, in your time zone
  const noon = new Date(Utilities.parseDate(time(t, 'yyyy-MM-dd') + ' 12', zoneCache, 'yyyy-MM-dd HH').getTime() + n * 86400000);
  return Utilities.parseDate(time(noon, 'yyyy-MM-dd'), zoneCache, 'yyyy-MM-dd');
}

function calendars(chosen) {  // chosen in the device panel (or the main one), or all that are not hidden
  if (!chosen) return CalendarApp.getAllCalendars().filter(c => !c.isHidden());
  const ids = (PropertiesService.getScriptProperties().getProperty('cals') || '').split(',').filter(String);
  const list = ids.map(x => CalendarApp.getCalendarById(x)).filter(Boolean);
  return list.length ? list : [CalendarApp.getDefaultCalendar()];
}

function declined(e) { try { return e.getMyStatus() === CalendarApp.GuestStatus.NO; } catch (x) { return false; } }

// Events from day "from" to day "to" (0 = today) in all calendars: { title, description, date, left (days), birthday }, in order.
function calendarEvents(t, from, to, search) {
  const today = time(t, 'yyyy-MM-dd'), options = search ? { search: search } : {}, list = [];
  calendars().forEach(c => c.getEvents(midnight(t, from), midnight(t, to), options).forEach(e => {
    if (declined(e)) return;
    const d = e.isAllDayEvent() ? Utilities.formatDate(e.getAllDayStartDate(), Session.getScriptTimeZone(), 'yyyy-MM-dd') : time(e.getStartTime(), 'yyyy-MM-dd');
    let b = false;
    try { b = e.getEventType() === CalendarApp.EventType.BIRTHDAY; } catch (x) {}
    list.push({ title: e.getTitle().trim(), description: e.getDescription() || '', date: d, left: days(today, d), birthday: b });
  }));
  return list.sort((a, b) => a.left - b.left);
}

function titles(list) { return list.map(e => plain(e.title)).filter((x, i, l) => l.indexOf(x) === i); }

// Hourly forecast from today to the day after tomorrow, from the nearest weather station (up to 100 km away).
function forecast(t) {
  return 'https://api.brightsky.dev/weather?lat=' + PLACE.lat + '&lon=' + PLACE.lon + '&max_dist=100000&date=' + time(t, 'yyyy-MM-dd') +
    '&last_date=' + time(new Date(t.getTime() + 48 * 3600000), 'yyyy-MM-dd') + '&tz=' + encodeURIComponent(zoneCache);
}

// Array [hours since midnight today] -> temp (°C), clouds (%), rain in that hour (mm), snow, humidity (%), dries (vapour deficit, kPa)
function byHour(d, t) {
  const h = [], today = time(t, 'yyyy-MM-dd'), vapour = c => 0.6108 * Math.exp(17.27 * c / (c + 237.3));
  const n = x => days(today, x.timestamp) * 24 + Number(x.timestamp.slice(11, 13));
  d.weather.forEach(x => {
    if (x.temperature === null || x.dew_point === null) return;
    const max = vapour(x.temperature), is = Math.min(max, vapour(x.dew_point));
    h[n(x)] = { temp: x.temperature, clouds: x.cloud_cover === null ? 100 : x.cloud_cover, rain: 0, humidity: 100 * is / max, dries: max - is };
  });
  d.weather.forEach(x => {  // precipitation at 14:00 is the sum from 13:00 to 14:00
    const g = h[n(x) - 1];
    if (g) { g.rain = x.precipitation || 0; g.snow = x.condition === 'snow'; }
  });
  return h;
}

function allCards() {
  return Object.assign({}, CARDS_BASE, typeof CARDS_GMAIL === 'undefined' ? {} : CARDS_GMAIL, typeof CARDS_SHEETS === 'undefined' ? {} : CARDS_SHEETS,
    typeof CARDS_DRIVE === 'undefined' ? {} : CARDS_DRIVE, typeof CARDS_YOUTUBE === 'undefined' ? {} : CARDS_YOUTUBE,
    typeof MY_OWN_CARDS === 'undefined' ? {} : MY_OWN_CARDS);
}

// All addresses at once; when a service does not exist or hangs, fetchAll fails as a whole, so then one by one.
function download(urls, deadline) {
  const options = { muteHttpExceptions: true, timeoutSeconds: 8 }, res = {};
  if (!urls.length) return res;
  try {
    UrlFetchApp.fetchAll(urls.map(u => Object.assign({ url: u }, options))).forEach((r, i) => res[urls[i]] = r.getContentText());
  } catch (x) {
    urls.forEach(u => { try { if (Date.now() < deadline) res[u] = UrlFetchApp.fetch(u, options).getContentText(); } catch (y) { Logger.log(y.message); } });
  }
  return res;
}

// The calendar script calls this function, so it must be named karty ("cards" in Polish).
// The device waits 15 s for an answer, so finished cards wait in the cache, and when time runs out
// the previous version of a card stays and is refreshed next time.
function karty() {
  const t = new Date(), deadline = Date.now() + 8000, cache = CacheService.getScriptCache(), sources = allCards(), result = {}, jobs = [];
  time(t, 'H');  // sets the time zone
  const have = cache.getAll([].concat.apply([], MY_CARDS.map(n => ['card-' + n, 'old-' + n])));
  MY_CARDS.forEach(n => {
    if (!sources[n]) throw new Error('unknown card: ' + n + ' (missing file?)');
    if (have['card-' + n]) { result[n] = JSON.parse(have['card-' + n]); return; }
    const j = { n: n, c: sources[n], old: have['old-' + n], urls: [] };
    try { j.urls = j.c.urls ? j.c.urls(t) : []; } catch (x) { j.error = x; }
    jobs.push(j);
  });
  const res = download([].concat.apply([], jobs.map(j => j.urls)).filter((u, i, l) => l.indexOf(u) === i), deadline);
  jobs.sort((a, b) => (a.old ? 1 : 0) - (b.old ? 1 : 0)).forEach(j => {
    try {
      if (j.error) throw j.error;
      if (j.old && Date.now() > deadline) throw new Error('out of time, will refresh next time');
      const c = j.c.make(j.urls.map(u => { if (!res[u]) throw new Error('no answer'); return JSON.parse(res[u]); }), t), s = j.c.minutes * 60;
      result[j.n] = c;
      cache.put('card-' + j.n, JSON.stringify(c), Math.min(s, 3601 - Math.floor(t.getTime() / 1000) % 3600));
      cache.put('old-' + j.n, JSON.stringify(c), s * 2);
    } catch (x) {  // an error: the previous card for a while, then it disappears; the others are not affected
      Logger.log('ERROR ' + j.n + ': ' + x.message);
      result[j.n] = JSON.parse(j.old || 'null');
    }
  });
  const ready = MY_CARDS.filter(n => result[n]), list = ready.slice(0, 6).map(n => Object.assign({ id: n, ttl: 4 * 3600 }, result[n]));
  Logger.log('On the device: ' + JSON.stringify(list, null, 1) + '\nWaiting in the queue: ' + (ready.slice(6).join(', ') || '–') +
    '\nNothing to show: ' + (MY_CARDS.filter(n => !result[n]).join(', ') || '–'));
  return list;
}
