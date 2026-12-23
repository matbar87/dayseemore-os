// Dayseemore OS – Gmail cards: parcels, bills. Add-on for cards.gs (paste it as a separate project file).
// Google will ask for access to Gmail. The script only reads messages and never shows pickup codes.
// Companies change the wording of their e-mails: if a card misses something, add the words below.

const COURIERS = ['ups.com', 'fedex.com', 'dhl.com', 'dhl.de', 'usps.com', 'royalmail.com', 'dpd.com', 'dpd.co.uk', 'gls-group.eu', 'evri.com', 'inpost.co.uk', 'amazon.com', 'amazon.co.uk'];
const PARCEL_READY = /ready (for|to) (pick ?up|collect|be collected)|ready for collection|available for (pick ?up|collection)|waiting (for you|to be collected)|(is|now) at (your|the) (pick ?up|locker|parcel ?shop)/i;
const PARCEL_TODAY = /out for delivery|arriving today|delivered today by|will be delivered today|delivery today/i;
const PARCEL_DONE = /has been delivered|was delivered|^delivered|delivered:|has been collected|picked up|returned to sender/i;
const BILLS_LABEL = 'Bills';             // e-mails with this label; remove the label after paying
const DAY_FIRST = true;                  // how to read 05/12/2026: true = 5 December, false = May 12

const CARDS_GMAIL = {
  // Parcels to collect and those out for delivery today. The newest e-mail about a parcel counts.
  parcels: {
    minutes: 15,
    make: (_, t) => {
      const threads = GmailApp.search('newer_than:7d from:(' + COURIERS.join(' OR ') + ')', 0, 20), parcels = {};
      const state = s => PARCEL_READY.test(s) ? 'ready' : PARCEL_TODAY.test(s) ? 'today' : PARCEL_DONE.test(s) ? 'done' : '';
      [].concat.apply([], GmailApp.getMessagesForThreads(threads)).sort((a, b) => a.getDate() - b.getDate()).forEach(m => {
        const subject = m.getSubject() || '', body = (m.getPlainBody() || '').slice(0, 4000), s = state(subject) || state(body);
        const number = (subject + ' ' + body).match(/\b(1Z[0-9A-Z]{16}|\d{20,22}|\d{14,15}|\d{12}|[A-Z]{2}\d{9}[A-Z]{2}|\d{3}-\d{7}-\d{7})\b/);
        if (s) parcels[number ? number[1] : m.getThread().getId()] = { state: s, since: time(m.getDate(), 'yyyy-MM-dd'), from: sender(m.getFrom()) };
      });
      const today = time(t, 'yyyy-MM-dd'), list = Object.keys(parcels).map(k => parcels[k]);
      const ready = list.filter(p => p.state === 'ready').sort((a, b) => a.since < b.since ? -1 : 1), coming = list.filter(p => p.state === 'today' && p.since === today);
      const onTheWay = coming.length ? 'Out for delivery: ' + coming.map(p => p.from).join(', ') : '';
      if (!ready.length) return coming.length ? { title: 'Parcel', value: 'today', text: onTheWay } : null;
      const n = days(ready[0].since, today), since = n > 1 ? 'waiting ' + n + ' days' : n ? 'since yesterday' : 'since today';
      return { title: 'Parcels', value: ready.length, unit: 'to collect', text: ready[0].from + ', ' + since + (onTheWay ? '. ' + onTheWay : '') };
    }
  },

  // The nearest due date found in e-mails with the label.
  bills: {
    minutes: 60,
    make: (_, t) => {
      const label = GmailApp.getUserLabelByName(BILLS_LABEL), today = time(t, 'yyyy-MM-dd');
      if (!label) throw new Error('there is no Gmail label ' + BILLS_LABEL);
      const list = GmailApp.getMessagesForThreads(label.getThreads(0, 20)).map(w => {
        const m = w[w.length - 1], s = (m.getSubject() || '') + '\n' + (m.getPlainBody() || '');
        const due = s.match(/(?:due(?: date| on| by)?|pay(?:ment)? by|payable by)\b[^\d\n]{0,30}?(\d{4}-\d\d-\d\d|\d{1,2}[.\/-]\d{1,2}[.\/-]\d{4}|\d{1,2}(?:st|nd|rd|th)? [a-z]{3,9},? \d{4}|(?:jan|feb|mar|apr|may|jun|jul|aug|sep|oct|nov|dec)[a-z]* \d{1,2}(?:st|nd|rd|th)?,? \d{4})/i);
        const sum = s.match(/(?:amount due|total due|balance due|total|amount|to pay)[^\d\n]{0,30}?((?:[$€£]|USD|EUR|GBP)\s?\d[\d,. ]*\d|\d[\d,. ]*\d\s?(?:[$€£]|USD|EUR|GBP))/i);
        return { date: due && dateFromText(due[1]), sum: sum ? sum[1].trim().replace('€', 'EUR ').replace('£', 'GBP ').replace(/ +/g, ' ').trim() : '', from: sender(m.getFrom()) };
      }).filter(x => x.date).map(x => Object.assign(x, { left: days(today, x.date) })).filter(x => x.left >= -14 && x.left <= 21).sort((a, b) => a.left - b.left);
      if (!list.length) return null;
      const x = list[0];
      return Object.assign({ title: x.left < 0 ? 'Bill overdue' : 'Bill to pay', text: [x.from, x.sum].filter(String).join(', ') + (list.length > 1 ? ' and ' + (list.length - 1) + ' more' : '') },
        x.left < 0 ? { value: -x.left, unit: x.left === -1 ? 'day ago' : 'days ago' } : inDays(x.left));
    }
  }
};

function sender(s) {  // "UPS" <info@ups.com> -> UPS
  const name = s.replace(/\s*<[^>]*>\s*$/, '').replace(/^"|"$/g, '').trim();
  return plain(name || s).slice(0, 28);
}

function dateFromText(s) {  // 2026-12-30, 30/12/2026, 30 December 2026 or December 30, 2026 -> 2026-12-30
  const two = n => ('0' + n).slice(-2), month = w => 'janfebmaraprmayjunjulaugsepoctnovdec'.indexOf(w.slice(0, 3).toLowerCase()) / 3 + 1;
  let m = s.match(/^(\d{4})-(\d\d)-(\d\d)$/);
  if (m) return s;
  if ((m = s.match(/^(\d{1,2})[.\/-](\d{1,2})[.\/-](\d{4})$/))) return m[3] + '-' + (DAY_FIRST ? two(m[2]) + '-' + two(m[1]) : two(m[1]) + '-' + two(m[2]));
  if ((m = s.match(/^(\d{1,2})\D* ([a-z]+),? (\d{4})$/i))) return m[3] + '-' + two(month(m[2])) + '-' + two(m[1]);
  m = s.match(/^([a-z]+) (\d{1,2})\D+(\d{4})$/i);
  return m ? m[3] + '-' + two(month(m[1])) + '-' + two(m[2]) : null;
}
