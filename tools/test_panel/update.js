// Panel i strona /update: aktualizacja, ochrona, poprzednia wersja, zdjęcia, powrót do oryginału, zegar i ekrany (uruchamia run.sh).
const T = require('./update_mock.js'), { ok, md5, zip, boot, fw, open } = T, { chromium } = require('playwright'), fs = require('fs'), zlib = require('zlib');
const st = fs.readFileSync(T.R + 'release/stock/FW-Smalltv-Ultra-V9.0.50.bin.gz');
// Zip z innym plikiem w środku: producent zmienił firmware.
const other = (() => { const bin = Buffer.alloc(512000, 0x5a), z = zlib.deflateRawSync(bin), name = Buffer.from('FW.bin'), h = Buffer.alloc(30), c = Buffer.alloc(46), e = Buffer.alloc(22);
  h.writeUInt32LE(0x04034b50, 0); h.writeUInt16LE(20, 4); h.writeUInt16LE(8, 8); h.writeUInt32LE(zlib.crc32(bin), 14); h.writeUInt32LE(z.length, 18); h.writeUInt32LE(bin.length, 22); h.writeUInt16LE(name.length, 26);
  c.writeUInt32LE(0x02014b50, 0); h.copy(c, 6, 4, 30); e.writeUInt32LE(0x06054b50, 0); e.writeUInt16LE(1, 8); e.writeUInt16LE(1, 10); e.writeUInt32LE(46 + name.length, 12); e.writeUInt32LE(30 + name.length + z.length, 16);
  return Buffer.concat([h, name, z, c, name, e]); })();
const photos = () => [['/image/boot.gif', 90000], ['/image/wakacje <b>.jpg', 21000], ['/gif/kot.gif', 700123], ['/gif/spaceman.gif', 5000]];
const vis = (p, id) => p.isVisible('#' + id), txt = async (p, id) => (await p.textContent('#' + id)).trim();
(async () => {
  const b = await chromium.launch();
  const tests = {
    async 'bez bootloadera'() {
      const { p, d } = await open(b, { lang: 'pl' });
      ok(await vis(p, 'bootGo') && !await vis(p, 'oldGo') && !await vis(p, 'photoBox'), 'przyciski');
      ok(await txt(p, 'bootSt') === 'wyłączona', 'stan', await txt(p, 'bootSt'));
      ok(!/Tryb ratunkowy/.test(await p.innerText('body')), 'przycisk trybu ratunkowego');
      ok(await vis(p, 'stockRestore') && await vis(p, 'stockSave') && !await vis(p, 'stockDel'), 'oryginał');
      await p.click('#bootGo'); await p.waitForTimeout(1500);
      const x = d.posts.find(q => q[0] === '/api/boot'); ok(x && x[1].equals(boot), 'wysłany bootloader');
      ok(d.dialogs.length === 1 && /ułamek sekundy/.test(d.dialogs[0]), 'ostrzeżenie', d.dialogs);
      ok(await txt(p, 'bootSt') === 'włączona', 'po wgraniu', await txt(p, 'bootSt')); return d;
    },
    async 'odmowa i błąd bootloadera'() {
      const a = await open(b, { lang: 'en', refuse: true }); await a.p.click('#bootGo'); await a.p.click('#stockRestore'); await a.p.waitForTimeout(300);
      ok(!a.d.posts.length && a.d.dialogs.length === 2, 'wysłano mimo odmowy', a.d.posts.length);
      const { p, d } = await open(b, { lang: 'en', bootError: 'write error' }); await p.click('#bootGo'); await p.waitForTimeout(50);
      await p.waitForFunction(() => /write error/.test(document.body.innerText), null, { timeout: 2000 }).catch(() => ok(0, 'brak komunikatu')); return d;
    },
    async 'poprzednia wersja'() {
      const { p, d } = await open(b, { lang: 'en', info: { boot: 2, free: 2e6, old: '0.8.9' } });
      ok(await txt(p, 'oldGo') === 'Restore version 0.8.9' && !await vis(p, 'bootGo') && !await vis(p, 'photoBox'), 'przycisk', await txt(p, 'oldGo'));
      await p.click('#oldGo'); await p.waitForTimeout(500); ok(d.posts.some(q => q[0] === '/api/boot/back'), 'zlecenie'); return d;
    },
    async 'zdjęcia'() {
      const { p, d, o } = await open(b, { lang: 'pl', info: { boot: 2, free: 300000, cur: 1 }, photos: photos() });
      ok(await vis(p, 'photoBox') && await p.locator('#photos input').count() === 2, 'lista', await p.locator('#photos input').count());
      ok(!await vis(p, 'photoDel') && /^Aby zachowywać poprzednią wersję przy aktualizacjach, zwolnij \d+ KB: usuń zdjęcia\.$/.test(await txt(p, 'photoSt')), 'opis', await txt(p, 'photoSt'));
      await p.locator('#photos label').first().click(); ok(await txt(p, 'photoDel') === 'Usuń zaznaczone (688 KB)', 'suma', await txt(p, 'photoDel'));
      await T.shot(p, 'photos');
      await p.click('#photoDel'); await p.waitForTimeout(500);
      ok(o.photos.length === 3 && !o.photos.some(f => /kot/.test(f[0])) && d.posts.length === 1, 'usunięte', d.posts.map(q => q[1])); ok(!await vis(p, 'photoBox'), 'karta znika'); return d;
    },
    async 'brak zdjęć i miejsca'() {
      const { p, d } = await open(b, { lang: 'en', info: { boot: 2, free: 300000, cur: 1 }, photos: photos().slice(3), stock: { present: true, name: 'Ultra-V9.0.50', size: 363816, fits: true } });
      ok(/^To keep the previous version at updates, free up \d+ KB: delete the stock copy \(below\)\.$/.test(await txt(p, 'photoSt')) && !await vis(p, 'photoDel'), 'opis', await txt(p, 'photoSt')); return d;
    },
    async 'pierwsza aktualizacja z ochroną'() {
      const M = 'Najbliższa aktualizacja odbędzie się jeszcze bez poprzedniej wersji, a każda następna już z nią.';
      const { p, d } = await open(b, { lang: 'pl', info: { boot: 2, free: 872 * 1024, cur: 0 }, photos: photos() });
      ok(await txt(p, 'photoSt') === M && !await p.locator('#photos input').count(), 'opis', await txt(p, 'photoSt'));
      const q = await open(b, { lang: 'en', info: { boot: 2, free: 500000, cur: 0 }, photos: photos(), stock: { present: true, name: 'Ultra-V9.0.50', size: 363816, fits: true } });
      ok(/^To keep the previous version at updates, free up 3[45]\d KB: delete the stock copy \(below\) or photos\.$/.test(await txt(q.p, 'photoSt')) && await q.p.locator('#photos input').count() === 2, 'mało miejsca', await txt(q.p, 'photoSt'));
      const e = await open(b, { lang: 'pl', info: { boot: 2, free: fw.length, cur: 1 }, photos: photos() }); ok(!await vis(e.p, 'photoBox'), 'wystarczy miejsca', await txt(e.p, 'photoSt'));
      const f = await open(b, { lang: 'pl', info: { boot: 2, free: 1100000, cur: 0 } }); ok(!await vis(f.p, 'photoBox'), 'mieści się kopia'); return d;
    },
    async 'jeden czas ekranów'() {
      const set = { rot: '1', scr_order: '' }; for (let i = 0; i < 24; i++) Object.assign(set, { [`s${i}_en`]: i % 3 ? '1' : '0', [`s${i}_sec`]: String(10 + i), [`s${i}_from`]: '0', [`s${i}_to`]: '0' });
      const { p, d } = await open(b, { lang: 'pl', page: '#ekrany', settings: set });
      const vals = end => p.evaluate(e => [...Array(24)].map((_, i) => { const x = document.getElementById(`s${i}_${e}`); return e === 'en' ? x.checked : x.value; }), end);
      ok((await vals('sec'))[3] === '13', 'wczytane', await vals('sec'));
      await p.click('#secSet'); await p.waitForTimeout(200); ok(!d.posts.length, 'puste pole', d.posts.map(q => q[0]));
      await p.fill('#secAll', '6'); await p.click('#secSet'); await p.waitForTimeout(500);
      ok((await vals('sec')).every(v => v === '6') && Object.keys(d.set).filter(k => /_sec$/.test(k)).every(k => d.set[k] === '6'), 'czas', d.set);
      ok(d.set.s0_en === '0' && d.posts.length === 1 && await p.inputValue('#secAll') === '6', 'tylko czas', d.posts.length);
      await p.click('#onSet'); await p.waitForTimeout(500); ok((await vals('en')).every(Boolean) && d.set.s0_en === '1' && d.set.s23_en === '1', 'włączone', d.set);
      await T.shot(p, 'ekrany'); const m = await open(b, { lang: 'en', mobile: 1, dpr: 2, page: '#ekrany', settings: set }); await T.shot(m.p, 'ekrany_en');
      ok(await m.p.evaluate(() => document.documentElement.scrollWidth <= innerWidth), 'szerokość'); return d;
    },
    async 'aktualizacja'() {
      const { p, d } = await open(b, { lang: 'pl', latest: '0.10.0', info: { boot: 2, free: 2e6 }, after: { version: '0.10.0' } });
      ok(await txt(p, 'upGo') === 'Zaktualizuj do 0.10.0', 'przycisk'); await p.click('#upGo'); await p.waitForTimeout(1200);
      const x = d.posts[0]; ok(x && x[0] === `/update?confirm=1&size=${fw.length}&md5=${md5(fw)}` && x[1].equals(fw), 'wysłany plik', x && x[0]);
      ok(/najnowszą/.test(await txt(p, 'upSt')), 'po aktualizacji', await txt(p, 'upSt')); return d;
    },
    async 'nieudana wersja'() {
      const { p, d } = await open(b, { lang: 'en', latest: '0.10.0', info: { boot: 2, free: 2e6, failed: 1 } });
      ok(/^The new version did not work.*Version available: 0.10.0/.test(await txt(p, 'upSt')), 'opis 1', await txt(p, 'upSt'));
      const q = await open(b, { lang: 'pl', info: { boot: 2, free: 2e6, failed: 2 } }); ok(/uszkodzony.*najnowszą/.test(await txt(q.p, 'upSt')), 'opis 2', await txt(q.p, 'upSt')); return d;
    },
    async 'błąd aktualizacji'() {
      const { p, d } = await open(b, { lang: 'en', latest: '0.10.0', updateError: 'MD5' });
      await p.click('#upGo'); await p.waitForTimeout(700); ok(/Not updated: ERROR: MD5/.test(await txt(p, 'upSt')), 'opis', await txt(p, 'upSt')); return d;
    },
    async 'oryginał bez kopii'() {
      const { p, d } = await open(b, { lang: 'pl' });
      await p.click('#stockRestore'); await p.waitForTimeout(900);
      const x = d.posts[0]; ok(x && d.posts.length === 1 && x[0] === '/update?size=363816&md5=' + md5(x[1]) && zlib.gunzipSync(x[1]).equals(zlib.gunzipSync(st)), 'plik', d.posts.map(q => q[0]));
      ok(d.dialogs.length === 1, 'pytanie'); return d;
    },
    async 'kopia oryginału'() {
      const { p, d } = await open(b, { lang: 'en' });
      await p.click('#stockSave'); await p.waitForTimeout(900); const x = d.posts[0], crc = zlib.crc32 ? zlib.crc32(x[1]).toString(16) : '6ae8c1';
      ok(x[0] === `/api/stockfw?size=363816&crc=${crc}&name=Ultra-V9.0.50`, 'zapis', x[0]); ok(await vis(p, 'stockDel') && !await vis(p, 'stockSave'), 'przyciski');
      await p.click('#stockRestore'); await p.waitForTimeout(500); ok(d.posts[1] && d.posts[1][0] === '/api/stockfw/restore', 'przywracanie z kopii', d.posts.map(q => q[0])); return d;
    },
    async 'zmieniony plik producenta'() {
      const { p, d } = await open(b, { lang: 'en', zip: other });
      await p.click('#stockRestore'); await p.waitForTimeout(500); ok(!d.posts.length && /manufacturer has changed/.test(await p.innerText('body')), 'wysłany', d.posts.length); return d;
    },
    async 'bez internetu'() {
      const { p, d } = await open(b, { lang: 'pl', offline: true }); await p.click('#stockRestore'); await p.click('#bootGo'); await p.waitForTimeout(500);
      ok(!d.posts.length && (await p.innerText('body')).match(/Błąd: /g)?.length === 2, 'komunikaty', d.posts.length); return d;
    },
    async 'strona /update'() {
      const { p, d } = await open(b, { lang: 'pl', page: 'update', info: { boot: 2, free: 2e6, ota_free: 2e6 } });
      const go = async (name, buffer) => { d.posts.length = 0; await p.goto('http://panel.test/update'); await p.setInputFiles('#f', { name, mimeType: 'application/octet-stream', buffer }); await p.waitForFunction(() => /gotowy|Nie można|Uszkodzony/.test(log.textContent), null, { timeout: 15000 }); const s = await p.textContent('#log'); if (await p.isEnabled('#btn')) { await p.click('#btn'); await p.waitForTimeout(600); } return [s, d.posts[0]]; };
      let [s, x] = await go('a.bin.gz', fw); ok(x && x[0] === `/update?size=${fw.length}&md5=${md5(fw)}&confirm=1`, 'nasz .gz', x ? x[0] : s);
      [s, x] = await go('v.zip', zip); ok(x && x[0] === '/update?size=363816&md5=' + md5(x[1]) && /Oryginalny.*9\.0\.50/.test(s), 'oryginał .zip', x ? x[0] : s);
      [s, x] = await go('a.bin', zlib.gunzipSync(fw)); ok(x && /confirm=1$/.test(x[0]) && x[1][0] === 0x1f, 'nasz .bin skompresowany', x ? x[0] : s);
      [s, x] = await go('084.gz', fs.readFileSync(process.env.OLD_GZ)); ok(x && !/confirm/.test(x[0]), 'stara wersja bez próby', x ? x[0] : s);
      [s, x] = await go('zly.zip', Buffer.concat([zip.subarray(0, 5000), Buffer.alloc(3000), zip.subarray(8000)])); ok(!x && /Uszkodzony/.test(s), 'uszkodzony zip', s); return d;
    },
    async 'przyciski wysyłania'() {
      const { p, d } = await open(b, { lang: 'pl', page: '#karty', settings: { mods: '64' } }); await p.click('#cdTest'); await p.waitForTimeout(300);
      ok(d.posts[0] && d.posts[0][0] === '/api/card', 'przykładowa karta', d.posts.map(q => q[0]));
      await p.evaluate(() => { location.hash = 'powiadomienia'; }); await p.waitForTimeout(200); await p.fill('#ntText', 'x'); await p.click('#ntSend'); await p.waitForTimeout(300);
      ok(d.posts.some(q => q[0] === '/api/notify'), 'powiadomienie', d.posts.map(q => q[0])); return d;
    },
    async 'obrazki'() {
      let d; for (const [lang, mobile] of [['pl', 0], ['en', 1]]) { const q = await open(b, { lang, mobile, dpr: 1, info: { boot: lang === 'pl' ? 2 : 0, free: 2e6, old: lang === 'pl' ? '0.8.9' : '' } }); d = q.d;
        const w = await q.p.evaluate(() => document.documentElement.scrollWidth - innerWidth); ok(w <= 0, 'szerokość', w); await T.shot(q.p, lang);
        if (lang === 'en') { const t = await q.p.innerText('.view:not([hidden])'); ok(!/[ąćęłńóśźż]/i.test(t.replace('Język', '')), 'polskie napisy', t.match(/.*[ąćęłńóśźż].*/gi)); } } return d;
    },
  };
  await Promise.all(Object.entries(tests).map(async ([k, f]) => { try { const d = await f(); ok(!d.errs.length, k + ': błędy strony', d.errs); } catch (e) { ok(0, k, e.message.slice(0, 300)); } }));
  await b.close(); process.exit(T.done() ? 1 : 0);
})();
