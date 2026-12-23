// Dayseemore OS – Google Sheets cards: budget, habit, weight, stocks. Add-on for cards.gs (separate project file).
// Run the prepareSheet function once: it creates a spreadsheet with ready tabs in your Drive and logs its address.
// After that the script only reads. Add rows in the Sheets app or with a form (Tools → Create a new form).

const SHEET = '';           // empty = the spreadsheet made by prepareSheet; or the ID of your own (from its address, between /d/ and /edit)
const BUDGET = { tab: 'Budget', monthly: 1000, currency: 'EUR' };         // columns: date, amount, what for
const HABIT = { tab: 'Habit', title: 'Exercise' };                        // columns: date (one row = done that day)
const WEIGHT = { tab: 'Weight', title: 'Weight', unit: 'kg' };            // columns: date, value (any measurement will do)
const STOCKS = { tab: 'Stocks' };                                         // columns: symbol, name, price, change %, currency

function prepareSheet() {
  const p = PropertiesService.getScriptProperties();
  if (!p.getProperty('sheet')) {
    const a = SpreadsheetApp.create('Dayseemore – cards'), add = (name, rows) => {
      const s = a.insertSheet(name);
      s.getRange(1, 1, rows.length, rows[0].length).setValues(rows);
      s.setFrozenRows(1);
      return s;
    };
    add(BUDGET.tab, [['Date', 'Amount', 'What for']]);
    add(HABIT.tab, [['Date']]);
    add(WEIGHT.tab, [['Date', 'Value']]);
    const s = add(STOCKS.tab, [['Symbol', 'Name', 'Price', 'Change %', 'Currency'], ['NASDAQ:GOOG', 'Alphabet', '', '', '']]);
    s.getRange('C2').setFormula('=GOOGLEFINANCE(A2;"price")');
    s.getRange('D2').setFormula('=GOOGLEFINANCE(A2;"changepct")');
    s.getRange('E2').setFormula('=GOOGLEFINANCE(A2;"currency")');
    a.deleteSheet(a.getSheets()[0]);     // the empty tab the spreadsheet was created with
    p.setProperty('sheet', a.getId());
  }
  Logger.log('Your spreadsheet: ' + openSheet().getUrl());
}

const CARDS_SHEETS = {
  // What is left of the monthly budget; bars: spending in the last 14 days.
  budget: {
    minutes: 15,
    make: (_, t) => {
      const today = time(t, 'yyyy-MM-dd'), list = rows(BUDGET.tab).map(w => ({ date: w.date, sum: number(w.rest[0]) }));
      const spent = list.filter(x => x.date.slice(0, 7) === today.slice(0, 7) && x.date <= today).reduce((s, x) => s + x.sum, 0);
      const left = BUDGET.monthly - spent, d = day(today), daysLeft = new Date(d.getFullYear(), d.getMonth() + 1, 0).getDate() - d.getDate() + 1;
      const bars = lastDays(14, today, k => list.filter(x => x.date === k).reduce((s, x) => s + x.sum, 0));
      return Object.assign({
        title: left < 0 ? 'Over budget' : 'Budget left', value: Math.round(Math.abs(left)), unit: BUDGET.currency,
        text: left < 0 ? 'spent ' + Math.round(spent) + ' of ' + BUDGET.monthly + ' ' + BUDGET.currency : Math.floor(left / daysLeft) + ' ' + BUDGET.currency + ' a day until month end'
      }, bars.some(x => x > 0) ? { chart: bars, mark: 13 } : {});
    }
  },

  // Days in a row; bars: the last 14 days.
  habit: {
    minutes: 15,
    make: (_, t) => {
      const today = time(t, 'yyyy-MM-dd'), done = {};
      rows(HABIT.tab).forEach(w => done[w.date] = 1);
      if (!Object.keys(done).length) return null;
      let streak = 0;
      for (let i = done[today] ? 0 : 1; done[before(today, i)]; i++) streak++;
      return { title: HABIT.title, value: streak, unit: streak === 1 ? 'day in a row' : 'days in a row', text: done[today] ? 'done today' : 'not yet today', chart: lastDays(14, today, k => done[k] || 0), mark: 13 };
    }
  },

  // The last measurement and the change over a month; bars: the last 24 measurements.
  weight: {
    minutes: 60,
    make: () => {
      const list = rows(WEIGHT.tab).map(w => ({ date: w.date, x: number(w.rest[0]) })).filter(w => w.x).sort((a, b) => a.date < b.date ? -1 : 1);
      if (!list.length) return null;
      const now = list[list.length - 1], month = before(now.date, 30), then = list.filter(w => w.date <= month).pop() || list[0];
      const w = list.slice(-24).map(z => z.x), min = Math.min.apply(null, w), max = Math.max.apply(null, w), r = Math.round((now.x - then.x) * 10) / 10;
      return Object.assign({
        title: WEIGHT.title, value: String(now.x), unit: WEIGHT.unit,
        text: list.length < 2 ? date(now.date) : (r > 0 ? '+' : r < 0 ? '−' : '') + Math.abs(r) + ' ' + WEIGHT.unit + ' since ' + date(then.date)
      }, w.length > 2 ? { chart: w, min: min - (max - min || 1) * 0.5, mark: w.length - 1 } : {});
    }
  },

  // Prices from the GOOGLEFINANCE function (delayed up to 20 minutes). The first symbol is big, the next ones are in the description.
  stocks: {
    minutes: 15,
    make: () => {
      const list = tab(STOCKS.tab).getDataRange().getValues().slice(1).filter(w => w[0] && typeof w[2] === 'number');
      if (!list.length) return null;
      const change = w => typeof w[3] === 'number' ? (w[3] > 0 ? '+' : w[3] < 0 ? '−' : '') + Math.abs(w[3]).toFixed(1) + '%' : '';
      const [x, ...others] = list;
      return { title: plain(x[1] || x[0]), value: String(Math.round(x[2] * 100) / 100), unit: String(x[4] || ''), text: ['today ' + change(x)].concat(others.slice(0, 3).map(w => plain(w[1] || w[0]) + ' ' + change(w))).join(' · ') };
    }
  }
};

function openSheet() {
  const id = SHEET || PropertiesService.getScriptProperties().getProperty('sheet');
  if (!id) throw new Error('run the prepareSheet function once');
  return SpreadsheetApp.openById(id);
}

function tab(name) {
  const s = openSheet().getSheetByName(name);
  if (!s) throw new Error('the spreadsheet has no tab ' + name);
  return s;
}

function rows(name) {  // rows with a date in the first column: { date: '2026-12-23', rest: [the other columns] }
  const s = tab(name), zone = s.getParent().getSpreadsheetTimeZone();
  return s.getDataRange().getValues().slice(1).filter(w => w[0] && w[0].getTime).map(w => ({ date: Utilities.formatDate(w[0], zone, 'yyyy-MM-dd'), rest: w.slice(1) }));
}

function number(x) { return typeof x === 'number' ? x : Number(String(x || 0).replace(/[^\d,.-]/g, '').replace(/[.,](?=.*[.,])/g, '').replace(',', '.')) || 0; }

function before(d, n) { const x = day(d); return Utilities.formatDate(new Date(x.getFullYear(), x.getMonth(), x.getDate() - n, 12), Session.getScriptTimeZone(), 'yyyy-MM-dd'); }

function lastDays(n, today, f) { return Array(n).fill(0).map((_, i) => Math.round(f(before(today, n - 1 - i)) * 100) / 100); }
