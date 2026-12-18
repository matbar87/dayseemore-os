// SmallTV – most do Kalendarza Google i Gmaila (Google Apps Script).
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
