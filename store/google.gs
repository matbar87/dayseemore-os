// ===== Dayseemore Store: cards that need Google =====
// The device panel puts this part together from the cards you have installed (panel → Modules).
// Each request carries the settings of the cards, so changing them needs no new version of this script.
// Sources: Google services of your account; IMGW-PIB; Deutscher Wetterdienst via Bright Sky (CC BY 4.0, processed);
// US National Weather Service; USGS; GBFS feeds of bike operators.
// Źródłem pochodzenia danych jest Instytut Meteorologii i Gospodarki Wodnej – Państwowy Instytut Badawczy.
// Dane Instytutu Meteorologii i Gospodarki Wodnej – Państwowego Instytutu Badawczego zostały przetworzone.
const STORE = (() => {
  let pl = false, zone = '', lat = 0, lon = 0;
  const T = (a, b) => pl ? a : b;
  const time = (d, pattern) => Utilities.formatDate(d, zone || (zone = CalendarApp.getDefaultCalendar().getTimeZone()), pattern);
  const clock = d => time(d, 'H:mm');
  const WEEKDAYS = () => T('niedziela,poniedziałek,wtorek,środa,czwartek,piątek,sobota', 'Sunday,Monday,Tuesday,Wednesday,Thursday,Friday,Saturday').split(',');
  const MONTHS = 'stycznia,lutego,marca,kwietnia,maja,czerwca,lipca,sierpnia,września,października,listopada,grudnia'.split(',');
  const day = s => { const [y, m, d] = s.slice(0, 10).split('-').map(Number); return new Date(y, m - 1, d); };   // a date without a time zone
  const date = s => { const d = day(s); return T(d.getDate() + ' ' + MONTHS[d.getMonth()], 'JanFebMarAprMayJunJulAugSepOctNovDec'.substr(d.getMonth() * 3, 3) + ' ' + d.getDate()); };
  const days = (a, b) => Math.round((day(b) - day(a)) / 86400000);           // from '2026-12-24' to '2026-12-30' = 6
  const inDays = n => n > 1 ? { value: n, unit: T('dni', 'days') } : { value: n ? T('jutro', 'tomorrow') : T('dziś', 'today') };
  const num = (x, d) => { const s = x.toFixed(d === undefined ? 1 : d); return pl ? s.replace('.', ',') : s; };
  const signed = (x, d) => (x > 0 ? '+' : x < 0 ? '−' : '') + num(Math.abs(x), d);
  const plain = s => String(s).replace(/ß/g, 'ss').replace(/ø/g, 'o').replace(/Ø/g, 'O').replace(/æ/g, 'ae')      // letters the display has
    .replace(/[^\u0020-\u007e]/g, c => 'ąćęłńóśźżĄĆĘŁŃÓŚŹŻ°·–µ³−'.indexOf(c) >= 0 ? c : c.normalize('NFD').replace(/[^\u0020-\u007e]/g, '')).trim();
  const words = s => String(s).toLowerCase().split(',').map(x => x.trim()).filter(String);
  const need = (x, what) => { if (!x) throw new Error(what); return x; };

  function midnight(t, n) {  // midnight in n days, in your time zone
    const noon = new Date(Utilities.parseDate(time(t, 'yyyy-MM-dd') + ' 12', zone, 'yyyy-MM-dd HH').getTime() + n * 86400000);
    return Utilities.parseDate(time(noon, 'yyyy-MM-dd'), zone, 'yyyy-MM-dd');
  }
  function calendars(chosen) {  // chosen in the device panel (or the main one), or all that are not hidden
    if (!chosen) return CalendarApp.getAllCalendars().filter(c => !c.isHidden());
    const ids = (PropertiesService.getScriptProperties().getProperty('cals') || '').split(',').filter(String);
    const list = ids.map(x => CalendarApp.getCalendarById(x)).filter(Boolean);
    return list.length ? list : [CalendarApp.getDefaultCalendar()];
  }
  const declined = e => { try { return e.getMyStatus() === CalendarApp.GuestStatus.NO; } catch (x) { return false; } };
  // Events from day "from" to day "to" (0 = today) in all calendars, in order; left = days from today.
  function calendarEvents(t, from, to, search) {
    const today = time(t, 'yyyy-MM-dd'), list = [];
    calendars().forEach(c => c.getEvents(midnight(t, from), midnight(t, to), search ? { search: search } : {}).forEach(e => {
      if (declined(e)) return;
      const d = e.isAllDayEvent() ? Utilities.formatDate(e.getAllDayStartDate(), Session.getScriptTimeZone(), 'yyyy-MM-dd') : time(e.getStartTime(), 'yyyy-MM-dd');
      let b = false;
      try { b = e.getEventType() === CalendarApp.EventType.BIRTHDAY; } catch (x) {}
      list.push({ title: e.getTitle().trim(), description: e.getDescription() || '', date: d, left: days(today, d), birthday: b });
    }));
    return list.sort((a, b) => a.left - b.left);
  }
  const titles = list => list.map(e => plain(e.title)).filter((x, i, l) => l.indexOf(x) === i).join(', ');

  // A card: minutes = how long the result is valid (at most until the full hour), urls = data from the internet,
  // make(data, t, s) = turns the data and the settings s into a card (null = nothing to show now).
  const CARDS = {
    // Trash collection from the calendar: until 10:00 today's, then tomorrow's.
    smieci: {
      minutes: 60,
      make: (_, t, s) => {
        const w = words(s.slowa), list = calendarEvents(t, 0, 2).filter(e => w.some(x => e.title.toLowerCase().indexOf(x) >= 0));
        const today = list.filter(e => e.left === 0), tomorrow = list.filter(e => e.left === 1), these = Number(time(t, 'H')) < 10 && today.length ? today : tomorrow;
        return these.length ? { title: T('Wywóz śmieci', 'Trash collection'), value: inDays(these === today ? 0 : 1).value, text: titles(these) } : null;
      }
    },

    // Birthdays from the calendar (also from Google Contacts).
    urodziny: {
      minutes: 60,
      make: (_, t, s) => {
        const list = calendarEvents(t, 0, (s.dni || 14) + 1).filter(e => e.left >= 0 && (e.birthday || /urodzin|birthday/i.test(e.title)));
        return list.length ? Object.assign({ title: T('Urodziny', 'Birthday'), text: titles(list.filter(e => e.left === list[0].left)) }, inDays(list[0].left)) : null;
      }
    },

    // Days to the nearest event with the tag in its title or description (up to a year ahead).
    odliczanie: {
      minutes: 60,
      make: (_, t, s) => {
        const tag = s.znacznik.toLowerCase(), e = calendarEvents(t, 0, 366, tag.replace('#', '')).filter(x => (x.title + ' ' + x.description).toLowerCase().indexOf(tag) >= 0)[0];
        if (!e) return null;
        const at = e.title.toLowerCase().indexOf(tag), title = at < 0 ? e.title : e.title.slice(0, at) + e.title.slice(at + tag.length);
        return Object.assign({ title: T('Odliczanie', 'Countdown'), text: plain(title) + (e.left > 0 ? ', ' + date(e.date) : '') }, e.left < 0 ? { value: T('trwa', 'now') } : inDays(e.left));
      }
    },

    // Hours of meetings this week (calendars chosen in the panel, without all-day and declined events).
    tydzien: {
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
        return sum ? {
          title: T('Tydzień spotkań', 'Meetings this week'), value: Math.round(sum * 10) / 10, unit: 'h', chart: h.map(x => Math.round(x * 10) / 10), mark: n,
          text: T('najwięcej: ', 'busiest: ') + WEEKDAYS()[(max + 1) % 7] + ' ' + num(h[max]).replace(/[.,]0$/, '') + ' h'
        } : null;
      }
    },

    // Next public transport departures from address to address. Data: Google Maps.
    odjazdy: {
      minutes: 5,
      make: (_, t, s) => {
        const h = Number(time(t, 'H'));
        if (h < s.od || h >= s.do) return null;
        const routes = Maps.newDirectionFinder().setOrigin(s.skad).setDestination(s.dokad).setMode(Maps.DirectionFinder.Mode.TRANSIT)
          .setDepart(t).setAlternatives(true).setLanguage(T('pl', 'en')).getDirections().routes || [];
        const list = routes.map(x => x.legs[0].steps.filter(y => y.transit_details)[0]).filter(Boolean).map(y => y.transit_details)
          .map(d => ({ t: d.departure_time.value * 1000, line: d.line.short_name || d.line.name || '', stop: d.departure_stop.name }))
          .filter(x => x.t >= t.getTime()).sort((a, b) => a.t - b.t).filter((x, i, l) => !i || x.t !== l[i - 1].t || x.line !== l[i - 1].line);
        return list.length ? {
          title: T('Odjazd: ', 'Departure: ') + plain(list[0].line), value: clock(new Date(list[0].t)),
          text: plain(list[0].stop) + (list.length > 1 ? T('. Potem ', '. Then ') + list.slice(1, 3).map(x => clock(new Date(x.t)) + ' (' + plain(x.line) + ')').join(', ') : '') + ' · Google Maps'
        } : null;
      }
    },
    //NET{

    // Official weather warnings. Data: IMGW-PIB (PL, processed), Deutscher Wetterdienst via Bright Sky (DE), US National Weather Service (US).
    ostrzezenia: {
      minutes: 15,
      urls: s => [s.kraj === 'PL' ? 'https://danepubliczne.imgw.pl/api/data/warningsmeteo' : s.kraj === 'DE' ? 'https://api.brightsky.dev/alerts?lat=' + lat + '&lon=' + lon
        : 'https://api.weather.gov/alerts/active?point=' + lat + ',' + lon],
      make: ([d], t, s) => {
        const RANK = ['minor', 'moderate', 'severe', 'extreme'], utc = x => new Date(x);
        const local = x => Utilities.parseDate(x, 'Europe/Warsaw', 'yyyy-MM-dd HH:mm:ss');
        const list = (s.kraj === 'PL'     // without warnings IMGW returns an object instead of a list
          ? (Array.isArray(d) ? d : []).filter(x => [].concat(x.teryt).indexOf(s.powiat) >= 0).map(x => ({ rank: Number(x.stopien), name: x.nazwa_zdarzenia, from: local(x.obowiazuje_od), to: local(x.obowiazuje_do) }))
          : (d.features ? d.features.map(f => f.properties).filter(p => p.status === 'Actual').map(p => ({ level: p.severity, name: p.event, from: p.onset || p.effective, to: p.ends || p.expires }))
            : d.alerts.map(a => ({ level: a.severity, name: a.event_en, from: a.onset || a.effective, to: a.expires })))
            .map(x => ({ rank: RANK.indexOf(x.level.toLowerCase()), level: x.level.toLowerCase(), name: x.name, from: utc(x.from), to: x.to ? utc(x.to) : null })))
          .filter(x => !x.to || x.to > t).sort((a, b) => b.rank - a.rank);
        if (!list.length) return null;
        const x = list[0], when = d => (time(d, 'yyyy-MM-dd') === time(t, 'yyyy-MM-dd') ? '' : WEEKDAYS()[day(time(d, 'yyyy-MM-dd')).getDay()].slice(0, 3) + ' ') + clock(d);
        return Object.assign({
          title: T('Ostrzeżenie', 'Weather warning'),
          text: plain(x.name.charAt(0).toUpperCase() + x.name.slice(1)) + (x.from > t ? T(' od ', ' from ') + when(x.from) : '') + (x.to ? T(' do ', ' until ') + when(x.to) : '') +
            (list.length > 1 ? T(' i jeszcze ' + (list.length - 1), ' and ' + (list.length - 1) + ' more') : '')
        }, x.level ? { value: x.level } : { value: x.rank, unit: T('stopień', 'level') });
      }
    },

    // Water level in a river and its change in a day (the script keeps the history). Data: IMGW-PIB (processed).
    rzeka: {
      minutes: 60,
      urls: () => ['https://danepubliczne.imgw.pl/api/data/hydro'],
      make: ([d], t, s) => {
        const w = s.stacja.toLowerCase(), x = d.filter(y => y.id_stacji === s.stacja || y.stacja.toLowerCase() === w)[0];
        if (!x) {
          const km = y => Math.hypot(y.lat - lat, (y.lon - lon) * 0.62);
          throw new Error(T('nie ma takiej stacji; najbliższe: ', 'no such station; the nearest: ') + d.sort((a, b) => km(a) - km(b)).slice(0, 4).map(y => y.stacja).join(', '));
        }
        if (x.stan_wody === null || t - Utilities.parseDate(x.stan_wody_data_pomiaru, 'UTC', 'yyyy-MM-dd HH:mm:ss') > 86400000) return null;
        const now = Number(x.stan_wody), h = Math.floor(t.getTime() / 3600000), p = PropertiesService.getScriptProperties(), key = 'rzeka-' + x.id_stacji;
        const hist = JSON.parse(p.getProperty(key) || '[]').filter(z => z[0] > h - 24 && z[0] < h).concat([[h, now]]);
        p.setProperty(key, JSON.stringify(hist));
        const diff = now - hist[0][1], age = h - hist[0][0], warn = Number(x.stan_ostrzegawczy) || 0, alarm = Number(x.stan_alarmowy) || 0;
        const min = Math.min.apply(null, hist.map(z => z[1])), max = Math.max.apply(null, hist.map(z => z[1]));
        return Object.assign({
          title: plain(x.rzeka || x.stacja), value: now, unit: 'cm',
          text: (alarm && now >= alarm ? T('ALARM, ', 'ALARM, ') : warn && now >= warn ? T('Ostrzeżenie, ', 'Warning, ') : '') +
            (hist.length < 2 ? T('zmianę pokażę później', 'change: later') : diff ? signed(diff, 0) + T(' cm w ', ' cm in ') + age + ' h' : T('bez zmian od ', 'no change for ') + age + ' h')
        }, hist.length >= 6 ? { chart: hist.map(z => z[1]), min: min - Math.max(5, max - min), mark: hist.length - 1 } : {}, hist.length >= 6 && warn ? { warn: warn } : {});
      }
    },

    // The strongest earthquake nearby in the last 24 hours. Data: USGS (public domain).
    trzesienia: {
      minutes: 15,
      urls: (s, t) => ['https://earthquake.usgs.gov/fdsnws/event/1/query?format=geojson&orderby=magnitude&limit=20&latitude=' + lat + '&longitude=' + lon +
        '&maxradiuskm=' + s.km + '&minmagnitude=' + s.sila + '&starttime=' + Utilities.formatDate(new Date(t.getTime() - 86400000), 'UTC', "yyyy-MM-dd'T'HH:00:00")],
      make: ([d], t) => {
        if (!d.features.length) return null;
        const p = d.features[0].properties, h = Math.max(0, Math.round((t.getTime() - p.time) / 3600000)), n = d.features.length;
        return {
          title: T('Trzęsienie ziemi', 'Earthquake'), value: num(Number(p.mag)), unit: T('magnituda', 'magnitude'),
          text: plain(p.place || '') + ', ' + (h ? h + T(' h temu', ' h ago') : T('przed chwilą', 'just now')) + (n > 1 ? ' (' + n + T(' w 24 h)', ' in 24 h)') : '')
        };
      }
    },

    // Bikes at the nearest station (up to 5 km). Data: the operator's GBFS feed, versions 1 to 3.
    rowery: {
      minutes: 5,
      urls: s => {        // the addresses of the station lists are in the discovery file; they rarely change
        const cache = CacheService.getScriptCache(), key = 'gbfs-' + s.gbfs.slice(-200), ready = cache.get(key);
        if (ready) return JSON.parse(ready);
        const d = JSON.parse(UrlFetchApp.fetch(s.gbfs, { muteHttpExceptions: true, timeoutSeconds: 8 }).getContentText()).data;
        const feeds = d.feeds || (d.en || d[Object.keys(d)[0]]).feeds, list = ['station_information', 'station_status'].map(n => feeds.filter(f => f.name === n)[0].url);
        cache.put(key, JSON.stringify(list), 6 * 3600);
        return list;
      },
      make: ([info, status]) => {
        const n = {}, name = x => plain(Array.isArray(x.name) ? x.name[0].text : x.name).replace(/\s*\/\s*/g, ' / ');
        status.data.stations.forEach(x => n[x.station_id] = x.is_renting === false || x.is_renting === 0 ? 0 : x.num_bikes_available !== undefined ? x.num_bikes_available : x.num_vehicles_available);
        const km = x => Math.hypot((x.lat - lat) * 111, (x.lon - lon) * 111 * Math.cos(lat * Math.PI / 180));
        const near = info.data.stations.filter(x => n[x.station_id] !== undefined).sort((a, b) => km(a) - km(b)).slice(0, 6);
        if (!near.length || km(near[0]) > 5) return null;
        const x = near[0], k = n[x.station_id], other = near.find(y => n[y.station_id] > 0), few = k % 10 > 1 && k % 10 < 5 && (k % 100 < 12 || k % 100 > 14);
        return {
          title: T('Rowery miejskie', 'Bike sharing'), value: k, unit: T(k === 1 ? 'rower' : few ? 'rowery' : 'rowerów', k === 1 ? 'bike' : 'bikes'),
          text: name(x) + (k ? ', ' + Math.round(km(x) * 100) * 10 + T(' m stąd', ' m away') : other ? T('. Najbliżej: ', '. Nearest: ') + name(other) + ' (' + n[other.station_id] + ')' : '')
        };
      }
    },
    //}NET
    //GMAIL{

    // Parcels to collect and those out for delivery today. The newest e-mail about a parcel counts; pickup codes are never shown.
    paczki: {
      minutes: 15,
      make: (_, t, s) => {
        const READY = /czeka na (ciebie|odbiór|odebranie)|gotowa do odbioru|do odbioru w|możesz (już )?(ją )?odebrać|(umieszczona|dostarczona|jest już) (w|do) (paczkoma|punkc|automa)|ready (for|to) (pick ?up|collect|be collected)|ready for collection|available for (pick ?up|collection)|waiting (for you|to be collected)|(is|now) at (your|the) (pick ?up|locker|parcel ?shop)/i;
        const TODAY = /(dziś|dzisiaj)\S* (dostarczymy|doręczymy|kurier)|(doręczymy|dostarczymy|doręczona|dostarczona) (dziś|dzisiaj)|wydana (kurierowi )?do doręczenia|out for delivery|arriving today|delivered today by|will be delivered today|delivery today/i;
        const DONE = /odebrana|odebrałeś|odebrano|doręczona|doręczono|doręczyliśmy|dostarczona|dostarczono|zwrócona|has been delivered|was delivered|^delivered|delivered:|has been collected|picked up|returned to sender/i;
        const threads = GmailApp.search('newer_than:7d from:(' + words(s.kurierzy).join(' OR ') + ')', 0, 20), parcels = {};
        const state = x => READY.test(x) ? 'ready' : TODAY.test(x) ? 'today' : DONE.test(x) ? 'done' : '';
        [].concat.apply([], GmailApp.getMessagesForThreads(threads)).sort((a, b) => a.getDate() - b.getDate()).forEach(m => {
          const subject = m.getSubject() || '', body = (m.getPlainBody() || '').slice(0, 4000), x = state(subject) || state(body);
          const number = (subject + ' ' + body).match(/\b(1Z[0-9A-Z]{16}|\d{24}|\d{20,22}|\d{14,15}|\d{13}[A-Z]|\d{11,12}|[A-Z]{2}\d{9}[A-Z]{2}|\d{3}-\d{7}-\d{7})\b/);
          if (x) parcels[number ? number[1] : m.getThread().getId()] = { state: x, since: time(m.getDate(), 'yyyy-MM-dd'), from: sender(m.getFrom()) };
        });
        const today = time(t, 'yyyy-MM-dd'), list = Object.keys(parcels).map(k => parcels[k]);
        const ready = list.filter(p => p.state === 'ready').sort((a, b) => a.since < b.since ? -1 : 1), coming = list.filter(p => p.state === 'today' && p.since === today);
        const onTheWay = coming.length ? T('Dziś u kuriera: ', 'Out for delivery: ') + coming.map(p => p.from).join(', ') : '';
        if (!ready.length) return coming.length ? { title: T('Paczka', 'Parcel'), value: T('dziś', 'today'), text: onTheWay } : null;
        const n = days(ready[0].since, today), since = n > 1 ? T('od ' + n + ' dni', 'waiting ' + n + ' days') : n ? T('od wczoraj', 'since yesterday') : T('od dziś', 'since today');
        return { title: T('Paczki', 'Parcels'), value: ready.length, unit: T('do odbioru', 'to collect'), text: ready[0].from + ', ' + since + (onTheWay ? '. ' + onTheWay : '') };
      }
    },

    // The nearest due date found in e-mails with the label.
    rachunki: {
      minutes: 60,
      make: (_, t, s) => {
        const label = GmailApp.getUserLabelByName(s.etykieta), today = time(t, 'yyyy-MM-dd');
        if (!label) throw new Error(T('w Gmailu nie ma etykiety ', 'there is no Gmail label ') + s.etykieta);
        const list = GmailApp.getMessagesForThreads(label.getThreads(0, 20)).map(w => {
          const m = w[w.length - 1], x = (m.getSubject() || '') + '\n' + (m.getPlainBody() || '');
          const due = x.match(/(?:termin\w*\s+(?:płatności|zapłaty)|płatn\S*\s+do|zapłać\s+do|zapłaty\s+do|due(?: date| on| by)?|pay(?:ment)? by|payable by)[^\d\n]{0,40}?(\d{4}-\d\d-\d\d|\d{1,2}[.\/-]\d{1,2}[.\/-]\d{4}|\d{1,2}(?:st|nd|rd|th)? [a-zńśź]{3,12},? \d{4}|(?:jan|feb|mar|apr|may|jun|jul|aug|sep|oct|nov|dec)[a-z]* \d{1,2}(?:st|nd|rd|th)?,? \d{4})/i);
          const sum = x.match(/(?:do zapłaty|kwota|należność|razem|amount due|total due|balance due|total|amount|to pay)[^\d\n]{0,40}?((?:[$€£]|USD|EUR|GBP)\s?\d[\d,. ]*\d|\d[\d,.\u00a0 ]*\d\s?(?:zł|PLN|[$€£]|USD|EUR|GBP))/i);
          return { date: due && dateFromText(due[1], s.data !== 'md'), sum: sum ? plain(sum[1].replace(/PLN/i, 'zł').replace('€', ' EUR ').replace('£', ' GBP ').replace(/\s+/g, ' ')) : '', from: sender(m.getFrom()) };
        }).filter(x => x.date).map(x => Object.assign(x, { left: days(today, x.date) })).filter(x => x.left >= -14 && x.left <= 21).sort((a, b) => a.left - b.left);
        if (!list.length) return null;
        const x = list[0], more = list.length - 1;
        return Object.assign({ title: x.left < 0 ? T('Po terminie', 'Bill overdue') : T('Do zapłaty', 'Bill to pay'), text: [x.from, x.sum].filter(String).join(', ') + (more ? T(' i jeszcze ' + more, ' and ' + more + ' more') : '') },
          x.left < 0 ? { value: -x.left, unit: x.left === -1 ? T('dzień temu', 'day ago') : T('dni temu', 'days ago') } : inDays(x.left));
      }
    },
    //}GMAIL
    //SHEETS{

    // What is left of the monthly budget; bars: spending in the last 14 days.
    budzet: {
      minutes: 15,
      make: (_, t, s) => {
        const today = time(t, 'yyyy-MM-dd'), list = rows(s, 'Budżet', 'Budget').map(w => ({ date: w.date, sum: number(w.rest[0]) }));
        const spent = list.filter(x => x.date.slice(0, 7) === today.slice(0, 7) && x.date <= today).reduce((a, x) => a + x.sum, 0);
        const left = s.kwota - spent, d = day(today), daysLeft = new Date(d.getFullYear(), d.getMonth() + 1, 0).getDate() - d.getDate() + 1;
        const bars = lastDays(14, today, k => list.filter(x => x.date === k).reduce((a, x) => a + x.sum, 0));
        return Object.assign({
          title: left < 0 ? T('Ponad budżet', 'Over budget') : T('Budżet: zostało', 'Budget left'), value: Math.round(Math.abs(left)), unit: s.waluta,
          text: left < 0 ? T('wydane ', 'spent ') + Math.round(spent) + T(' z ', ' of ') + s.kwota + ' ' + s.waluta : Math.floor(left / daysLeft) + ' ' + s.waluta + T(' dziennie do końca mies.', ' a day until month end')
        }, bars.some(x => x > 0) ? { chart: bars, mark: 13 } : {});
      }
    },

    // Days in a row; bars: the last 14 days.
    nawyk: {
      minutes: 15,
      make: (_, t, s) => {
        const today = time(t, 'yyyy-MM-dd'), done = {};
        rows(s, 'Nawyk', 'Habit').forEach(w => done[w.date] = 1);
        if (!Object.keys(done).length) return null;
        let n = 0;
        for (let i = done[today] ? 0 : 1; done[before(today, i)]; i++) n++;
        return {
          title: s.nazwa, value: n, unit: n === 1 ? T('dzień z rzędu', 'day in a row') : T('dni z rzędu', 'days in a row'),
          text: done[today] ? T('dziś zrobione', 'done today') : T('dziś jeszcze nie', 'not yet today'), chart: lastDays(14, today, k => done[k] || 0), mark: 13
        };
      }
    },

    // The last measurement and the change over a month; bars: the last 24 measurements.
    waga: {
      minutes: 60,
      make: (_, t, s) => {
        const list = rows(s, 'Waga', 'Weight').map(w => ({ date: w.date, x: number(w.rest[0]) })).filter(w => w.x).sort((a, b) => a.date < b.date ? -1 : 1);
        if (!list.length) return null;
        const now = list[list.length - 1], month = before(now.date, 30), then = list.filter(w => w.date <= month).pop() || list[0];
        const w = list.slice(-24).map(z => z.x), min = Math.min.apply(null, w), max = Math.max.apply(null, w), r = Math.round((now.x - then.x) * 10) / 10;
        return Object.assign({
          title: s.nazwa, value: now.x, unit: s.jednostka,
          text: list.length < 2 ? date(now.date) : signed(r).replace(/[.,]0$/, '') + ' ' + s.jednostka + T(' od ', ' since ') + date(then.date)
        }, w.length > 2 ? { chart: w, min: min - (max - min || 1) * 0.5, mark: w.length - 1 } : {});
      }
    },

    // Prices from the GOOGLEFINANCE function (delayed up to 20 minutes). The first symbol is big, the next ones are in the description.
    akcje: {
      minutes: 15,
      make: (_, t, s) => {
        const list = tab(s, 'Akcje', 'Stocks').getDataRange().getValues().slice(1).filter(w => w[0] && typeof w[2] === 'number');
        if (!list.length) return null;
        const change = w => typeof w[3] === 'number' ? signed(w[3]) + '%' : '', [x, ...others] = list;
        return { title: plain(x[1] || x[0]), value: Math.round(x[2] * 100) / 100, unit: String(x[4] || ''), text: [T('dziś ', 'today ') + change(x)].concat(others.slice(0, 3).map(w => plain(w[1] || w[0]) + ' ' + change(w))).join(' · ') };
      }
    },
    //}SHEETS
    //DRIVE{

    // The storage of the Google account is running out.
    dysk: {
      minutes: 60,
      make: (_, t, s) => {
        if (typeof Drive === 'undefined') throw new Error(T('dodaj usługę Google Drive API', 'add the Google Drive API service'));
        const q = Drive.About.get({ fields: 'storageQuota' }).storageQuota, gb = x => x / 1073741824, used = q.limit ? Math.floor(q.usage / q.limit * 100) : 0;
        if (!q.limit || used < s.od) return null;
        return { title: T('Miejsce na koncie', 'Google storage'), value: num(gb(q.usage)), unit: T('z ', 'of ') + Math.round(gb(q.limit)) + ' GB', text: T('Zajęte ' + used + '%: Dysk, Gmail i Zdjęcia', used + '% used: Drive, Gmail and Photos') };
      }
    },
    //}DRIVE
    //YOUTUBE{

    // Subscribers and daily views of a channel.
    youtube: {
      minutes: 60,
      make: (_, t, s) => {
        if (typeof YouTube === 'undefined') throw new Error(T('dodaj usługę YouTube Data API v3', 'add the YouTube Data API v3 service'));
        const id = (s.kanal.match(/UC[\w-]{22}/) || [])[0], c = (YouTube.Channels.list('snippet,statistics', id ? { id: id } : s.kanal ? { forHandle: s.kanal.replace(/^.*@/, '@') } : { mine: true }).items || [])[0];
        if (!c) throw new Error(T('nie znaleziono kanału', 'channel not found'));
        const q = c.statistics, p = PropertiesService.getScriptProperties(), key = 'youtube-' + (c.id || ''), today = time(t, 'yyyy-MM-dd'), h = JSON.parse(p.getProperty(key) || '{}');
        h[today] = Number(q.viewCount);       // the last total of each day: the differences are daily views
        const dates = Object.keys(h).sort().slice(-15), kept = {};
        dates.forEach(d => kept[d] = h[d]);
        p.setProperty(key, JSON.stringify(kept));
        const daily = dates.slice(1).map((d, i) => Math.max(0, kept[d] - kept[dates[i]])), hidden = q.hiddenSubscriberCount;
        const short = n => n >= 1e6 ? num(n / 1e6) + T(' mln', 'M') : n >= 1e4 ? num(n / 1e3) + T(' tys.', 'K') : String(n);
        return Object.assign({
          title: plain(c.snippet.title), value: short(Number(hidden ? q.viewCount : q.subscriberCount)), unit: hidden ? T('wyświetleń', 'views') : T('subskrypcji', 'subscribers'),
          text: daily.length ? T('dziś wyświetleń: ', 'views today: ') + daily[daily.length - 1] : T('wyświetleń: ', 'views: ') + short(Number(q.viewCount))
        }, daily.length >= 3 ? { chart: daily, mark: daily.length - 1 } : {});
      }
    },
    //}YOUTUBE
  };
  //GMAIL{

  function sender(s) {  // "UPS" <info@ups.com> -> UPS
    const name = s.replace(/\s*<[^>]*>\s*$/, '').replace(/^"|"$/g, '').trim();
    return plain(name || s).slice(0, 28);
  }
  function dateFromText(s, dayFirst) {  // 2026-12-30, 30.12.2026, 30 grudnia 2026, 30 December 2026 or December 30, 2026 -> 2026-12-30
    const two = n => ('0' + n).slice(-2), month = w => MONTHS.indexOf(w.toLowerCase()) + 1 || Math.floor('janfebmaraprmayjunjulaugsepoctnovdec'.indexOf(w.slice(0, 3).toLowerCase()) / 3) + 1;
    let m = s.match(/^(\d{4})-(\d\d)-(\d\d)$/);
    if (m) return s;
    if ((m = s.match(/^(\d{1,2})[.\/-](\d{1,2})[.\/-](\d{4})$/))) return m[3] + '-' + (dayFirst || Number(m[1]) > 12 ? two(m[2]) + '-' + two(m[1]) : two(m[1]) + '-' + two(m[2]));
    if ((m = s.match(/^(\d{1,2})(?:st|nd|rd|th)? ([a-zńśź]+),? (\d{4})$/i))) return month(m[2]) ? m[3] + '-' + two(month(m[2])) + '-' + two(m[1]) : null;
    m = s.match(/^([a-z]+) (\d{1,2})\D+(\d{4})$/i);
    return m && month(m[1]) ? m[3] + '-' + two(month(m[1])) + '-' + two(m[2]) : null;
  }
  //}GMAIL
  //SHEETS{

  function sheet(s) {  // the spreadsheet from the settings, or the one made by "authorize"
    const id = s.arkusz ? (s.arkusz.match(/[\w-]{30,}/) || [])[0] : PropertiesService.getScriptProperties().getProperty('arkusz');
    return SpreadsheetApp.openById(need(id, s.arkusz ? T('wklej adres arkusza z przeglądarki', 'paste the spreadsheet address from the browser') : T('uruchom funkcję authorize, a utworzy arkusz', 'run the authorize function to create the spreadsheet')));
  }
  function tab(s, a, b) {
    const f = sheet(s);
    return need(f.getSheetByName(a) || f.getSheetByName(b), T('w arkuszu nie ma zakładki ' + a, 'the spreadsheet has no tab ' + b));
  }
  function rows(s, a, b) {  // rows with a date in the first column: { date: '2026-12-23', rest: [the other columns] }
    const f = tab(s, a, b), z = f.getParent().getSpreadsheetTimeZone();
    return f.getDataRange().getValues().slice(1).filter(w => w[0] && w[0].getTime).map(w => ({ date: Utilities.formatDate(w[0], z, 'yyyy-MM-dd'), rest: w.slice(1) }));
  }
  const number = x => typeof x === 'number' ? x : Number(String(x || 0).replace(/[^\d,.-]/g, '').replace(/[.,](?=.*[.,])/g, '').replace(',', '.')) || 0;
  const before = (d, n) => { const x = day(d); return Utilities.formatDate(new Date(x.getFullYear(), x.getMonth(), x.getDate() - n, 12), Session.getScriptTimeZone(), 'yyyy-MM-dd'); };
  const lastDays = (n, today, f) => Array(n).fill(0).map((_, i) => Math.round(f(before(today, n - 1 - i)) * 100) / 100);
  function makeSheet() {  // runs once, from "authorize"
    const p = PropertiesService.getScriptProperties();
    pl = Session.getActiveUserLocale().slice(0, 2) === 'pl';
    if (!p.getProperty('arkusz')) {
      const a = SpreadsheetApp.create(T('Dayseemore – karty', 'Dayseemore – cards')), add = (name, r) => {
        const s = a.insertSheet(name);
        s.getRange(1, 1, r.length, r[0].length).setValues(r);
        s.setFrozenRows(1);
        return s;
      };
      const [d, sum, value] = [T('Data', 'Date'), T('Kwota', 'Amount'), T('Wartość', 'Value')];
      add(T('Budżet', 'Budget'), [[d, sum, T('Na co', 'What for')]]);
      add(T('Nawyk', 'Habit'), [[d]]);
      add(T('Waga', 'Weight'), [[d, value]]);
      const s = add(T('Akcje', 'Stocks'), [T('Symbol,Nazwa,Kurs,Zmiana %,Waluta', 'Symbol,Name,Price,Change %,Currency').split(','), T('WSE:PKO,PKO BP,,,', 'NASDAQ:GOOG,Alphabet,,,').split(',')]);
      ['price', 'changepct', 'currency'].forEach((x, i) => s.getRange('CDE'[i] + '2').setFormula('=GOOGLEFINANCE(A2;"' + x + '")'));
      a.deleteSheet(a.getSheets()[0]);     // the empty tab the spreadsheet was created with
      p.setProperty('arkusz', a.getId());
    }
    Logger.log(T('Twój arkusz: ', 'Your spreadsheet: ') + sheet({}).getUrl());
  }
  //}SHEETS

  // All addresses at once; when a service does not exist or hangs, fetchAll fails as a whole, so then one by one.
  function download(urls, deadline) {
    const res = {};
    //NET{
    const options = { muteHttpExceptions: true, timeoutSeconds: 8 };
    if (urls.length) try {
      UrlFetchApp.fetchAll(urls.map(u => Object.assign({ url: u }, options))).forEach((r, i) => res[urls[i]] = r.getContentText());
    } catch (x) {
      urls.forEach(u => { try { if (Date.now() < deadline) res[u] = UrlFetchApp.fetch(u, options).getContentText(); } catch (y) { Logger.log(y.message); } });
    }
    //}NET
    return res;
  }

  // Answers for every requested card, "id~settings as JSON": a card, { hide: 1 } or { error }. The device waits 15 s, so finished
  // cards wait in the cache, and when time runs out the previous version of a card stays and is refreshed next time.
  function answer(list, p) {
    const t = new Date(), deadline = Date.now() + 8000, cache = CacheService.getScriptCache();
    pl = p.pl === '1';
    time(t, 'H');  // sets the time zone
    const hash = s => Utilities.base64EncodeWebSafe(Utilities.computeDigest(Utilities.DigestAlgorithm.MD5, s, Utilities.Charset.UTF_8));
    const jobs = list.map(x => { const i = x.indexOf('~'); return { id: i < 0 ? x : x.slice(0, i), json: i < 0 ? '{}' : x.slice(i + 1), key: hash((pl ? 'pl' : 'en') + (p.at || '') + x) }; });
    const have = cache.getAll([].concat.apply([], jobs.map(j => ['st-' + j.key, 'old-' + j.key])));
    [lat, lon] = (p.at || '0,0').split(',').map(Number);
    jobs.forEach(j => {
      j.card = CARDS[j.id];
      j.old = have['old-' + j.key];
      j.ready = have['st-' + j.key];
      j.urls = [];
      if (j.card && !j.ready) try { j.s = JSON.parse(j.json); j.urls = j.card.urls ? j.card.urls(j.s, t) : []; } catch (x) { j.error = x; }
    });
    const res = download([].concat.apply([], jobs.map(j => j.urls)).filter((u, i, l) => l.indexOf(u) === i), deadline);
    return jobs.filter(j => j.card).map(j => {      // an unknown card: no answer, so the panel asks to paste the script again
      if (!j.ready) try {
        if (j.error) throw j.error;
        if (j.old && Date.now() > deadline) throw new Error('timeout');
        const c = j.card.make(j.urls.map(u => JSON.parse(need(res[u], T('brak odpowiedzi serwisu', 'no answer from the service')))), t, j.s), s = j.card.minutes * 60;
        j.ready = JSON.stringify(c || { hide: 1 });
        cache.put('st-' + j.key, j.ready, Math.min(s, 3601 - Math.floor(t.getTime() / 1000) % 3600));
        cache.put('old-' + j.key, j.ready, s * 2);
      } catch (x) {
        Logger.log(j.id + ': ' + x.message);
        j.ready = j.old || JSON.stringify({ error: plain(x.message || x).slice(0, 160) });
      }
      return Object.assign(JSON.parse(j.ready), { id: j.id });
    });
  }

  return {
    answer: answer,
    authorize: () => {
      //SHEETS{
      makeSheet();
      //}SHEETS
    }
  };
})();
