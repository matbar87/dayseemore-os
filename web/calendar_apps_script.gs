// Dayseemore OS – bridge to Google services (Apps Script): calendar, optionally mail, tasks and custom cards.
// Paste it into a new project at https://script.google.com and deploy it as a web app:
//   Deploy → New deployment → Web app, "Execute as: Me", "Who has access: Anyone".
// The script runs in your account; the device gets only today's events, and only when it sends
// the correct TOKEN (use a long random string – the device panel suggests one).
// The script only reads data (it sends, changes and deletes nothing; the Google Sheets cards create their own new spreadsheet).
// After pasting a new version with more services, choose the function "authorize" at the top and click
// "Run" – Google then asks for the new permissions (deploying a new version alone does not ask).
const TOKEN = '__TOKEN__';
const MAX_EVENTS = 8;

// Run once in the editor after every change of services: it calls each service, so Google asks for access.
function authorize() {
  CalendarApp.getDefaultCalendar();
  //MAIL{
  GmailApp.getInboxUnreadCount();
  //}MAIL
  //TASKS{
  Tasks.Tasklists.list({ maxResults: 1 });
  //}TASKS
  if (typeof STORE !== 'undefined') STORE.authorize();
  if (typeof cards === 'function') cards();
  Logger.log('OK – access granted. Now: Deploy → Manage deployments → Edit → Version: New version.');
}

function doGet(e) {
  const p = (e && e.parameter) || {};
  if (!TOKEN || TOKEN.indexOf('__') === 0 || p.token !== TOKEN) return out({ error: 'wrong token' });
  const props = PropertiesService.getScriptProperties();

  // Calendars to choose from in the panel
  if (p.list) {
    const sel = selected(props);
    return out({
      calendars: CalendarApp.getAllCalendars().map(c => ({
        id: c.getId(), name: c.getName(), color: c.getColor(),
        on: sel.length ? sel.indexOf(c.getId()) >= 0 : c.isMyPrimaryCalendar()
      }))
    });
  }
  // Save the choice (ids separated by commas)
  if (p.select !== undefined) {
    props.setProperty('cals', String(p.select));
    return out({ ok: true });
  }

  const res = {};
  // Events that are not over yet, from the range [from, to) sent by the device (its local day)
  // (ev=0: the device refreshes only mail or tasks).
  if (p.ev !== '0') res.events = events(p, props);
  //MAIL{
  if (p.mail) res.mail = mail(p);
  //}MAIL
  //TASKS{
  if (p.tasks) res.tasks = tasks();
  //}TASKS
  if (p.cards) res.cards = cardList();
  // Cards from the Store (panel → Modules); their part of the script is at the end of this file.
  if (p.st && typeof STORE !== 'undefined') res.st = STORE.answer(e.parameters.st, p);
  return out(res);
}

// Custom cards: the function cards() in a separate project file (panel → Cards shows an example),
// so pasting a new version of this script does not overwrite it.
function cardList() {
  if (typeof cards !== 'function') return { error: 'no cards() function' };
  try {
    return cards();
  } catch (x) {
    return { error: String(x.message || x).slice(0, 60) };
  }
}

function events(p, props) {
  const now = Date.now();
  const from = p.from ? new Date(Number(p.from) * 1000) : startOfDay();
  const to = p.to ? new Date(Number(p.to) * 1000) : new Date(from.getTime() + 86400000);
  const ids = selected(props);
  const cals = ids.length ? ids.map(id => CalendarApp.getCalendarById(id)).filter(Boolean)
                          : [CalendarApp.getDefaultCalendar()];
  const list = [];
  cals.forEach(cal => {
    const color = cal.getColor();
    cal.getEvents(from, to).forEach(ev => {
      if (ev.getEndTime().getTime() <= now) return;                          // already over
      try { if (ev.getMyStatus() === CalendarApp.GuestStatus.NO) return; } catch (x) {}  // declined
      list.push({
        t: ev.getTitle().slice(0, 60),
        s: Math.floor(ev.getStartTime().getTime() / 1000),
        e: Math.floor(ev.getEndTime().getTime() / 1000),
        a: ev.isAllDayEvent() ? 1 : 0,
        c: color
      });
    });
  });
  list.sort((x, y) => (y.a - x.a) || (x.s - y.s));
  return list.slice(0, MAX_EVENTS);
}
//MAIL{

// Gmail: today's unread threads in the inbox (up to 100), all unread ones
// and the 3 newest from today (sender, subject).
function mail(p) {
  try {
    // Start of the day on the device (from, unix seconds) - Gmail accepts it in after:
    const from = p.from ? Number(p.from) : Math.floor(startOfDay().getTime() / 1000);
    const today = GmailApp.search('in:inbox is:unread after:' + from, 0, 100);
    const items = today.slice(0, 3).map(t => {
      const m = t.getMessages().filter(x => x.isUnread()).pop() || t.getMessages().pop();
      const from = m.getFrom().replace(/\s*<[^>]*>\s*$/, '').replace(/^"|"$/g, '') || m.getFrom();
      return { f: from.slice(0, 28), s: (t.getFirstMessageSubject() || '').slice(0, 60) };
    });
    return { n: GmailApp.getInboxUnreadCount(), t: today.length, m: items };
  } catch (x) {
    return { error: String(x.message || x).slice(0, 60) };
  }
}
//}MAIL
//TASKS{

// Google Tasks (needs the "Google Tasks API" service: editor → Services + → Google Tasks API → Add).
// A due date is a day without time (Google stores it as midnight UTC).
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
      res.nx = { t: next.t, d: Math.floor(new Date(y, m - 1, d, 12).getTime() / 1000) };  // noon of that day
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
