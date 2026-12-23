// Panel: menu, „Moduły” i „Ekrany”, instalowanie ze Store, skrypt Google, kopia ustawień (uruchamia run.sh). Jeden test: node modules.js <część nazwy>
const { chromium } = require('playwright'), fs = require('fs'), path = require('path'), vm = require('vm'), { open } = require('./device.js');
const OUT = process.env.SHOTS, CATALOG = JSON.parse(fs.readFileSync(path.join(process.env.STORE_DATA, 'catalog.json'))).modules;
let n = 0, bad = 0;
const ok = (c, what, x) => { n++; if (!c) { bad++; console.log('ŹLE:', what, x === undefined ? '' : JSON.stringify(x)); } };
const eq = (a, b, what) => ok(JSON.stringify(a) === JSON.stringify(b), what, a);
const BASE = ['pogoda', 'zegar', 'minutnik', 'stoper', 'karty', 'moduly', 'ekrany', 'wyglad', 'ustawienia'], ALL = ['kalendarz', 'zadania', 'gmail', 'pomodoro', 'przypomnienia', 'kursy', 'powiadomienia'];
const def = id => CATALOG.find(c => c.id === id), text = (d, s) => d.p.innerText(s), shot = (d, f) => OUT && d.p.screenshot({ path: path.join(OUT, f + '.png'), fullPage: true });
const PRAD = { id: 'prad', v: 1, name: { pl: 'Cena prądu', en: 'Electricity price' }, every: 60, url: 'https://raw.githubusercontent.com/matbar87/dayseemore-store/data/prad/PL.json', p: { strefa: 'PL' } };
// Drugi kraj w katalogu inny niż Polska: źródło czasem nie podaje któregoś kraju, więc nie jest wpisany na stałe.
const KRAJ = def('prad').set[0].opt.map(o => o[0]).find(x => x !== 'PL');
const script = d => d.p.evaluate(() => scriptText());

const tests = {
  async 'nowe urządzenie'(b) {
    const d = await open(b, { lang: 'pl' });
    eq(await d.menu(), BASE, 'menu'); eq(await d.view(), 'pogoda', 'pierwsza strona');
    await d.go('moduly'); eq(await d.tiles('modOn'), [], 'nic nie zainstalowane'); eq((await d.tiles('modIn')).length, 9, 'wbudowane'); eq((await d.tiles('modGet')).length, CATALOG.length, 'do pobrania');
    await shot(d, 'moduly_pl'); await d.go('ekrany');
    eq(await d.shown(), [0, 1, 2, 4, 8, 14, 15], 'ekrany tylko tego, co jest'); await shot(d, 'ekrany_pl');
    for (const [old, now] of [['przeglad', 'pogoda'], ['urzadzenie', 'ustawienia'], ['kalendarz', 'moduly'], ['nieznane', 'pogoda']]) { await d.go(old); eq(await d.view(), now, 'adres #' + old); }
    return d;
  },
  async 'wbudowane: instalacja i odinstalowanie'(b) {
    const d = await open(b, { lang: 'pl', page: '#moduly' });
    await d.pick('pomodoro'); await d.act('add'); eq(d.set.mods, '2', 'bit'); eq(d.set.s6_en, '1', 'ekran'); ok((await d.menu()).includes('pomodoro'), 'w menu'); eq(await d.tiles('modOn'), ['pomodoro'], 'zainstalowane');
    ok(/Ustawienia są już w menu/.test(await text(d, '#modBox')), 'opis'); await d.pick('pomodoro'); await d.pick('kursy'); await d.act('add'); eq([d.set.mods, d.set.fx_codes], ['10', 'EUR,GBP,USD,GOLD'], 'kursy');
    await d.pick('kursy'); await d.pick('zadania'); await d.act('add'); eq(d.set.tasks_en, '1', 'zadania'); ok(/Najpierw połącz konto Google/.test(await text(d, '#modBox')) && await d.p.isVisible('#modBox .gneed'), 'konto Google');
    await d.go('ekrany'); eq(await d.shown(), [0, 1, 2, 4, 6, 8, 9, 10, 14, 15], 'ekrany');
    await d.go('moduly'); await d.pick('pomodoro'); await d.act('del'); eq(d.set.mods, '8', 'bez pomodoro'); eq(d.set.pomo_work, '25', 'ustawienia zostają'); ok(d.sent('/api/pomodoro').length === 1 && !(await d.menu()).includes('pomodoro'), 'zatrzymane');
    await d.go('kursy'); eq(await d.view(), 'kursy', 'strona kursów'); await d.go('pomodoro'); eq(await d.view(), 'moduly', 'strona odinstalowanej'); return d;
  },
  async 'po aktualizacji nic nie znika'(b) {
    const d = await open(b, { lang: 'pl', settings: { mods: '127', mail_en: '1', tasks_en: '1' } });
    eq(await d.menu(), [...BASE.slice(0, 4), ...ALL, ...BASE.slice(4)], 'menu'); await d.go('moduly'); eq((await d.tiles('modOn')).length, 9, 'zainstalowane'); ok(!await d.p.isVisible('#modInBox'), 'pusta sekcja'); return d;
  },
  async 'ze Store: gotowe dane'(b) {
    const d = await open(b, { lang: 'pl', page: '#moduly', card: x => ({ title: 'Prąd teraz', value: '46', unit: 'gr/kWh' }) });
    await d.pick('get:prad'); const t = await text(d, '#modBox'); ok(/Bundesnetzagentur/.test(t) && /CC BY 4\.0/.test(t) && /co godzinę/.test(t) && /Wysyła\s+nic/.test(t), 'opis', t); await shot(d, 'prad_pl');
    await d.p.selectOption('#ms_strefa', KRAJ); await d.act('add');
    const [m] = d.sent('/api/modules'); eq([m.i, JSON.parse(m.def)], ['0', { ...PRAD, url: PRAD.url.replace('PL.json', KRAJ + '.json'), p: { strefa: KRAJ } }].map((x, i) => i ? { id: x.id, v: x.v, name: x.name, every: x.every, url: x.url, p: x.p } : x), 'definicja');
    eq([d.set.s16_en, d.set.s16_sec, d.set.s16_from, d.set.s16_to, d.set.scr_order.split(',').pop()], ['1', '6', '0', '0', '16'], 'ekran'); eq(d.state.screen, 16, 'karta na ekranie');
    ok(/Na ekranie: Prąd teraz · 46 gr\/kWh/.test(await text(d, '#modBox')), 'stan', await text(d, '#modSt')); ok(!(await d.tiles('modGet')).includes('get:prad') && (await d.tiles('modOn')).includes('s0'), 'przeniesiony');
    await d.p.selectOption('#ms_strefa', 'PL'); await d.act('save'); eq(d.mods[0].url, PRAD.url, 'zmiana kraju'); eq(d.sent('/api/modules').map(x => x.i), ['0', '0'], 'to samo miejsce');
    await d.go('ekrany'); eq(await d.p.textContent('#sn16'), 'Cena prądu', 'nazwa w Ekranach'); await d.go('moduly'); await d.act('del'); eq(d.mods[0], null, 'odinstalowany'); eq(await d.tiles('modOn'), [], 'lista'); return d;
  },
  async 'ustawienia: różne rodzaje pól'(b) {
    const d = await open(b, { lang: 'en', page: '#moduly' });
    await d.pick('get:shelly'); await d.p.fill('#ms_host', 'zly adres/'); await d.act('add'); eq(d.sent('/api/modules').length, 0, 'zły adres nie przechodzi');
    ok(/nothing outside your network/.test(await text(d, '#modBox')), 'co wysyła'); await d.p.fill('#ms_name', 'Kettle & "tea" <b>'); await d.p.fill('#ms_host', '192.168.1.7'); await d.act('add');
    eq([d.mods[0].url, d.mods[0].p.name], ['http://192.168.1.7/rpc/Switch.GetStatus?id=0', 'Kettle & "tea" <b>'], 'adres'); ok((await text(d, '#modOn')).includes('Kettle & "tea" <b>'), 'nazwa', await text(d, '#modOn'));
    ok((await d.tiles('modGet')).includes('get:shelly'), 'można dodać drugi raz'); await d.pick('get:shelly'); await d.act('add'); eq(d.mods.filter(Boolean).length, 2, 'dwa gniazdka');
    await d.pick('get:pylki'); ok(/approximate location to air-quality-api\.open-meteo\.com/.test(await text(d, '#modBox')), 'położenie'); await d.act('add'); ok(d.mods[2].url.includes('$lat'), 'współrzędne wstawia urządzenie');
    await d.pick('get:trzesienia'); await d.p.fill('#ms_km', '5'); await d.act('add'); eq(d.mods[3], null, 'liczba poniżej minimum'); await d.p.fill('#ms_km', '500'); await d.act('add'); eq(d.mods[3].g, 'trzesienia~' + encodeURIComponent('{"km":500,"sila":3}'), 'ustawienia karty Google');
    const t = await d.p.innerText('#v-moduly'); ok(!/[ąęłńśźż]/i.test(t), 'polskie napisy', t.match(/.*[ąęłńśźż].*/gi)); await shot(d, 'moduly_en'); return d;
  },
  async 'każdy moduł z katalogu daje się otworzyć i zainstalować'(b) {
    for (const lang of ['pl', 'en']) {
      const d = await open(b, { lang, page: '#moduly' }), fill = { odjazdy: { skad: 'A', dokad: 'B' } };
      for (const c of CATALOG) {
        await d.p.click(`[data-mod="get:${c.id}"]`); for (const [k, v] of Object.entries(fill[c.id] || {})) await d.p.fill('#ms_' + k, v);
        await d.p.click('#modBox [data-act=add]'); await d.p.waitForFunction(() => MODS[0] && $('modBox').querySelector('[data-act=del]'));
        const m = d.mods[0]; ok(m.id === c.id && Buffer.byteLength(JSON.stringify(m)) <= 2000 && !/\$(?!lat|lon|day)/.test(m.url || ''), c.id, m);
        ok(!/undefined|\[object|null/.test(await d.p.innerText('#modBox')), c.id + ': opis', await d.p.innerText('#modBox')); await d.p.click('#modBox [data-act=del]'); await d.p.waitForFunction(() => !MODS[0] && $('modBox').hidden);
      }
      if (d.errs.length || lang === 'en') return d;
    }
  },
  async 'osiem miejsc'(b) {
    const d = await open(b, { lang: 'pl', page: '#moduly', modules: Array(8).fill(0).map((_, i) => ({ ...PRAD, id: 'm' + i, name: 'Moduł ' + i })) });
    ok(/8 \/ 8/.test(await text(d, '#modCnt')), 'licznik'); await d.pick('get:zorza'); await d.act('add'); eq(d.sent('/api/modules').length, 0, 'dziewiąty'); ok(/Masz już 8 modułów/.test(await text(d, '#modBox')), 'opis', await text(d, '#modBox')); return d;
  },
  async 'nowa wersja modułu'(b) {
    const d = await open(b, { lang: 'pl', page: '#moduly', modules: [{ ...PRAD, v: 0, p: { strefa: KRAJ } }] });
    await d.pick('s0'); eq(await d.p.textContent('[data-act=save]'), 'Zaktualizuj', 'przycisk'); eq(await d.p.inputValue('#ms_strefa'), KRAJ, 'zapamiętane ustawienia'); await d.act('save'); eq([d.mods[0].v, d.mods[0].p.strefa], [1, KRAJ], 'po aktualizacji'); eq(await d.p.textContent('[data-act=save]'), 'Zapisz', 'przycisk po'); return d;
  },
  async 'wybrany kraj chwilowo zniknął z katalogu'(b) {
    const c = CATALOG.map(x => x.id === 'prad' ? { ...x, set: [{ ...x.set[0], opt: [['PL', { pl: 'Polska', en: 'Poland' }]] }] } : x), store = { 'catalog.json': JSON.stringify({ modules: c }) };
    const d = await open(b, { lang: 'pl', page: '#moduly', store, modules: [{ ...PRAD, v: 0, url: PRAD.url.replace('PL.json', 'CZ.json'), p: { strefa: 'CZ' } }] });
    await d.pick('s0'); eq(await d.p.inputValue('#ms_strefa'), 'CZ', 'wybór zostaje'); await d.act('save'); eq([d.mods[0].v, d.mods[0].p.strefa, d.mods[0].url], [1, 'CZ', PRAD.url.replace('PL.json', 'CZ.json')], 'zapis nie zmienia kraju');
    await d.p.selectOption('#ms_strefa', 'PL'); await d.act('save'); eq(d.mods[0].p.strefa, 'PL', 'zmiana na inny'); eq(await d.p.$$eval('#ms_strefa option', l => l.map(o => o.value)), ['PL'], 'bez dopisanego'); return d;
  },
  async 'brak internetu i za stary firmware'(b) {
    let d = await open(b, { lang: 'pl', page: '#moduly', offline: true, modules: [PRAD] });
    ok(/Nie udało się pobrać listy ze Store/.test(await text(d, '#modErr')), 'komunikat'); eq(await d.tiles('modOn'), ['s0'], 'zainstalowane dalej widać'); await d.pick('s0'); await d.act('del'); eq(d.mods[0], null, 'odinstalowanie bez Store'); eq(d.errs, [], 'błędy');
    const c = JSON.stringify({ modules: [{ ...def('zorza'), min: '0.11.0' }, { ...def('szyby'), min: '0.10.0' }] }); d = await open(b, { lang: 'pl', page: '#moduly', store: { 'catalog.json': c } }); eq(await d.tiles('modGet'), ['get:szyby'], 'moduł dla nowszego firmware'); return d;
  },
  async 'błąd z urządzenia'(b) {
    let d = await open(b, { lang: 'pl', page: '#moduly', reply: (u, f) => u === '/api/modules' && f.def ? [400, { ok: false, error: 'za długi opis' }] : null });
    await d.pick('get:zorza'); await d.act('add'); ok(/Błąd: za długi opis/.test(await text(d, '#modBox')), 'treść błędu', await text(d, '#modBox'));
    d = await open(b, { lang: 'pl', page: '#moduly', card: () => ({ on: 0, error: 'HTTP 404', value: '', text: 'HTTP 404' }) }); await d.pick('get:zorza'); await d.act('add'); ok(/HTTP 404/.test(await text(d, '#modSt')) && /HTTP 404/.test(await text(d, '#modOn')), 'błąd pobierania'); eq(d.sent('/api/screen').length, 0, 'bez przełączania ekranu'); return d;
  },
  async 'własny moduł'(b) {
    const d = await open(b, { lang: 'pl', page: '#moduly' });
    await d.p.click('#ownPut'); ok(/Błąd w JSON/.test(await text(d, '#v-moduly')), 'puste pole'); await d.p.click('#ownEx'); await d.p.click('#ownPut'); await d.p.waitForTimeout(400); eq([d.mods[0].id, d.state.screen], ['weekend', 16], 'przykład');
    ok(await d.p.isVisible('[data-act=edit]'), 'edycja'); await d.act('edit'); await d.p.fill('#ownDef', (await d.p.inputValue('#ownDef')).replace('"every": 30', '"every": 15')); await d.p.click('#ownPut'); await d.p.waitForTimeout(400); eq([d.mods[0].every, d.mods.filter(Boolean).length], [15, 1], 'zmiana w tym samym miejscu');
    for (const f of ['szyby', 'zorza', 'tasmota']) { await d.p.fill('#ownDef', fs.readFileSync(path.join(process.env.STORE_MODULES, f + '.json'), 'utf8')); await d.p.click('#ownPut'); await d.p.waitForTimeout(300); }
    eq(d.mods.slice(1, 4).map(m => [m.id, m.set, (m.url || '').split('?')[0]]), [['szyby', undefined, 'http://api.open-meteo.com/v1/forecast'], ['zorza', undefined, PRAD.url.replace('prad/PL', 'zorza/5')], ['tasmota', undefined, 'http://192.168.1.41/cm']].map(x => [x[0], x[1], x[2]]), 'plik przygotowany do Store');
    ok(/MODULES-PL\.md$/.test(await d.p.getAttribute('#modDoc', 'href')), 'instrukcja'); return d;
  },
  async 'skrypt Google'(b) {
    const g = (id, grp) => ({ id, v: 1, name: id, every: 60, grp, g: id });
    let d = await open(b, { lang: 'pl', page: '#ustawienia', settings: { cal_token: 'abc' } }); let s = await script(d); ok(s.includes("'abc'") && !s.includes('STORE = ') && !/GmailApp|Tasks\.|\/\/[A-Z]+\{/.test(s), 'sam kalendarz');
    const uses = { NET: 'UrlFetchApp', GMAIL: 'GmailApp', SHEETS: 'SpreadsheetApp', DRIVE: 'Drive.', YOUTUBE: 'YouTube.' };
    for (const k of ['BASE', ...Object.keys(uses)]) {
      d = await open(b, { lang: 'pl', page: '#ustawienia', modules: [g('x', k)] }); await d.p.waitForFunction(() => GS); s = await script(d);
      ok(s.includes('STORE = ') && !/\/\/[A-Z]+\{|\/\/\}/.test(s), k + ': część ze Store'); Object.keys(uses).forEach(x => ok(s.includes(uses[x]) === (x === k), k + ' i ' + uses[x])); try { new vm.Script(s); } catch (e) { ok(0, k + ': składnia', e.message); }
      const svc = await d.p.$$eval('.gsvc', l => l.map(e => e.hidden ? '' : e.textContent)); ok(svc.every(x => k === 'DRIVE' ? /Google Drive API/.test(x) : k === 'YOUTUBE' ? /YouTube Data API v3/.test(x) : x === ''), k + ': usługi do dodania', svc);
    }
    d = await open(b, { lang: 'en', page: '#moduly', settings: { mail_en: '1' }, state: { calendar: { configured: true, events: [], error: '', mail: {}, tasks: {} } }, card: () => ({ on: 0, error: 'paste the script again (Settings · Google account)', value: '', text: '' }) });
    await d.pick('get:paczki'); await d.act('add'); await d.p.waitForTimeout(200); ok(await d.p.$eval('#modUpd', e => e.open) && /paste the script again/.test(await text(d, '#modSt')), 'instrukcja wklejenia'); s = await script(d); ok(/function mail\(/.test(s) && s.includes('parcels'), 'poczta i paczki');
    await d.p.evaluate(() => document.addEventListener('copy', e => { window.copied = e.target.value; })); await d.p.click('#modUpd [data-copy]'); await d.p.waitForTimeout(200); ok(await d.p.evaluate(() => window.copied) === s, 'skopiowany skrypt'); await shot(d, 'paczki_en');
    d = await open(b, { lang: 'pl', page: '#moduly', offline: true, modules: [g('paczki', 'GMAIL')], state: { calendar: { configured: true, events: [], error: '', mail: {}, tasks: {} } } }); await d.pick('s0'); await d.p.$eval('#modUpd', e => { e.open = true; }); await d.p.click('#modUpd [data-copy]'); await d.p.waitForTimeout(100); ok(/Brak kart ze Store/.test(await text(d, '#modBox')), 'bez internetu nie kopiuje niepełnego skryptu'); return d;
  },
  async 'kopia ustawień'(b) {
    const d = await open(b, { lang: 'pl', page: '#ustawienia', settings: { mods: '2' }, modules: [PRAD, null, { ...PRAD, id: 'zorza' }] }); await d.p.waitForTimeout(200);
    const copy = await d.p.evaluate(() => bkAll()); eq(JSON.parse(copy.modules).map(m => m && m.id), ['prad', null, 'zorza', null, null, null, null, null], 'moduły w kopii'); eq(copy.mods, '2', 'wbudowane w kopii');
    const load = async x => { await d.p.setInputFiles('#bkImport', { name: 'a.json', mimeType: 'application/json', buffer: Buffer.from(JSON.stringify(x)) }); await d.p.waitForTimeout(700); };
    d.mods = Array(8).fill(null); d.mods[1] = { ...PRAD, id: 'inny' }; await load(copy); eq(d.mods.map(m => m && m.id), ['prad', null, 'zorza', null, null, null, null, null], 'przywrócone'); ok(!d.posts.some(x => x[0] === '/api/settings' && 'modules' in x[1]), 'modules nie trafia do ustawień');
    const old = { ...copy, cal_url: 'https://script.google.com/x', s9_en: '1', fx_codes: 'EUR', s12_en: '0', s13_en: '1', rm2_name: 'Leki' }; delete old.mods; delete old.modules; await load(old); eq(+d.set.mods & ~2, 1 | 4 | 8 | 32 | 64, 'kopia z 0.9.1'); return d;
  },
  async 'telefon i jasny motyw'(b) {
    for (const [page, name] of [['#moduly', 'moduly_tel'], ['#ekrany', 'ekrany_tel'], ['#pogoda', 'pogoda_tel'], ['#ustawienia', 'ustawienia_tel']]) {
      const d = await open(b, { lang: 'pl', page, mobile: 1, dpr: 1, modules: [PRAD], settings: { mods: '127' } }); if (page === '#moduly') await d.pick('s0');
      const w = await d.p.evaluate(() => document.documentElement.scrollWidth - innerWidth); ok(w <= 0, page + ': szerokość', w); await shot(d, name); if (d.errs.length || page === '#ustawienia') return d;
    }
  }
};
(async () => {
  const b = await chromium.launch(), only = process.argv[2], list = Object.entries(tests).filter(([k]) => !only || k.includes(only));
  const work = async () => { while (list.length) { const [k, f] = list.shift(); try { const d = await f(b); ok(!d.errs.length, k + ': błędy strony', d.errs); } catch (e) { ok(0, k, e.message.slice(0, 400)); } } };
  await Promise.all(Array(4).fill(0).map(work));
  await b.close(); console.log(`panel: ${n} sprawdzeń, błędów: ${bad}`); process.exit(bad ? 1 : 0);
})();
