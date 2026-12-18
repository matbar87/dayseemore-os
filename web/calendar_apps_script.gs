// Dayseemore OS – most do usług Google (Apps Script): kalendarz, opcjonalnie poczta i zadania.
// Wklej do nowego projektu na https://script.google.com i wdróż jako aplikację internetową:
//   Wdróż → Nowe wdrożenie → Aplikacja internetowa, „Wykonaj jako: Ja”, „Kto ma dostęp: Każdy”.
// Skrypt działa na Twoim koncie; urządzenie dostaje wyłącznie dzisiejsze wydarzenia
// i tylko wtedy, gdy poda poprawny TOKEN (ustaw długi, losowy ciąg – panel urządzenia go podpowiada).
const TOKEN = '__TOKEN__';
const MAX_EVENTS = 8;

function doGet(e) {
  const p = (e && e.parameter) || {};
  if (!TOKEN || TOKEN.indexOf('__') === 0 || p.token !== TOKEN) return out({ error: 'zły token' });
  const props = PropertiesService.getScriptProperties();

  // Lista kalendarzy do wyboru w panelu
  if (p.list) {
    const sel = selected(props);
    return out({
      calendars: CalendarApp.getAllCalendars().map(c => ({
        id: c.getId(), name: c.getName(), color: c.getColor(),
        on: sel.length ? sel.indexOf(c.getId()) >= 0 : c.isMyPrimaryCalendar()
      }))
    });
  }
  // Zapis wyboru (identyfikatory rozdzielone przecinkami)
  if (p.select !== undefined) {
    props.setProperty('cals', String(p.select));
    return out({ ok: true });
  }

  // Wydarzenia z zakresu [from, to) podanego przez urządzenie (lokalna doba), które jeszcze trwają
  const now = Date.now();
  const from = p.from ? new Date(Number(p.from) * 1000) : startOfDay();
  const to = p.to ? new Date(Number(p.to) * 1000) : new Date(from.getTime() + 86400000);
  const ids = selected(props);
  const cals = ids.length ? ids.map(id => CalendarApp.getCalendarById(id)).filter(Boolean)
                          : [CalendarApp.getDefaultCalendar()];
  let events = [];
  cals.forEach(cal => {
    const color = cal.getColor();
    cal.getEvents(from, to).forEach(ev => {
      if (ev.getEndTime().getTime() <= now) return;                          // już się skończyło
      try { if (ev.getMyStatus() === CalendarApp.GuestStatus.NO) return; } catch (x) {}  // odrzucone
      events.push({
        t: ev.getTitle().slice(0, 60),
        s: Math.floor(ev.getStartTime().getTime() / 1000),
        e: Math.floor(ev.getEndTime().getTime() / 1000),
        a: ev.isAllDayEvent() ? 1 : 0,
        c: color
      });
    });
  });
  events.sort((x, y) => (y.a - x.a) || (x.s - y.s));
  const res = { events: events.slice(0, MAX_EVENTS) };
  //MAIL{
  if (p.mail) res.mail = mail();
  //}MAIL
  //TASKS{
  if (p.tasks) res.tasks = tasks();
  //}TASKS
  return out(res);
}
//MAIL{

// Gmail: liczba nieprzeczytanych w Odebranych i 3 najnowsze nieprzeczytane wątki (nadawca, temat).
function mail() {
  try {
    const items = GmailApp.search('in:inbox is:unread', 0, 3).map(t => {
      const m = t.getMessages().filter(x => x.isUnread()).pop() || t.getMessages().pop();
      const from = m.getFrom().replace(/\s*<[^>]*>\s*$/, '').replace(/^"|"$/g, '') || m.getFrom();
      return { f: from.slice(0, 28), s: (t.getFirstMessageSubject() || '').slice(0, 60) };
    });
    return { n: GmailApp.getInboxUnreadCount(), m: items };
  } catch (x) {
    return { error: String(x.message || x).slice(0, 60) };
  }
}
//}MAIL
//TASKS{

// Google Tasks (wymaga usługi „Google Tasks API”: edytor → Usługi + → Google Tasks API → Dodaj).
// Termin zadania to sam dzień (Google zapisuje go jako północ UTC).
function tasks() {
  try {
    const tz = Session.getScriptTimeZone(), today = Utilities.formatDate(new Date(), tz, 'yyyy-MM-dd');
    let n = 0, od = 0, td = 0, list = [], next = null;
    (Tasks.Tasklists.list({ maxResults: 20 }).items || []).forEach(l => {
      let page;
      do {
        const r = Tasks.Tasks.list(l.id, { showCompleted: false, showHidden: false, maxResults: 100, pageToken: page });
        (r.items || []).forEach(t => {
          if (t.status === 'completed' || !t.title) return;
          n++;
          if (!t.due) return;
          const d = t.due.slice(0, 10);
          if (d < today) { od++; list.push({ t: t.title.slice(0, 60), o: 1, d }); }
          else if (d === today) { td++; list.push({ t: t.title.slice(0, 60), o: 0, d }); }
          else if (!next || d < next.d) next = { t: t.title.slice(0, 60), d };
        });
        page = r.nextPageToken;
      } while (page);
    });
    list.sort((a, b) => (b.o - a.o) || (a.d < b.d ? -1 : a.d > b.d ? 1 : 0));
    const res = { n, od, td, i: list.slice(0, 5).map(x => ({ t: x.t, o: x.o })) };
    if (next) {
      const [y, m, d] = next.d.split('-').map(Number);
      res.nx = { t: next.t, d: Math.floor(new Date(y, m - 1, d, 12).getTime() / 1000) };  // południe danego dnia
    }
    return res;
  } catch (x) {
    return { error: String(x.message || x).slice(0, 60) };
  }
}
//}TASKS

function selected(props) {
  return (props.getProperty('cals') || '').split(',').filter(String);
}

function startOfDay() {
  const d = new Date();
  d.setHours(0, 0, 0, 0);
  return d;
}

function out(o) {
  return ContentService.createTextOutput(JSON.stringify(o)).setMimeType(ContentService.MimeType.JSON);
}
