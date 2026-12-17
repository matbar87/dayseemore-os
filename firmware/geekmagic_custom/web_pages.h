// Strony WWW trzymane w PROGMEM (we flash, nie w RAM).
#pragma once
#include <Arduino.h>

// Ile miejsca na OTA musi zostać po wgraniu obrazu, aby dało się wrócić do oryginału.
// Oryginalny firmware SmallTV-Ultra 9.0.24..9.0.50 po "gzip -9" ma 357..364 KB -> 0x5A000 z zapasem.
#define RETURN_PATH_BYTES "368640"

static const char PAGE_CSS[] PROGMEM = R"CSS(
body{font-family:system-ui,sans-serif;max-width:720px;margin:1em auto;padding:0 1em;background:#111;color:#eee}
a{color:#6cf}h1{font-size:1.4em}fieldset{border:1px solid #444;border-radius:8px;margin:1em 0}
input,select,button{font-size:1em;margin:.2em 0;padding:.3em}button{cursor:pointer}
.ok{color:#6f6}.bad{color:#f66}.warn{color:#fc6}pre{white-space:pre-wrap;background:#222;padding:.5em;border-radius:6px}
label{display:block}
)CSS";

static const char PAGE_INDEX[] PROGMEM = R"HTML(<!DOCTYPE html><html lang="pl"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1"><title>GeekMagic Custom</title>
<link rel="stylesheet" href="/style.css"></head><body>
<h1>GeekMagic SmallTV Ultra &ndash; custom firmware</h1>
<div id="rescue"></div>
<fieldset><legend>Status</legend><pre id="st">...</pre></fieldset>
<fieldset><legend>Ustawienia</legend>
<form method="POST" action="/api/settings">
<label>WiFi SSID <input name="ssid" id="ssid"></label>
<label>WiFi hasło <input name="pass" type="password" placeholder="(bez zmian)"></label>
<label>Nazwa hosta <input name="hostname" id="hostname"></label>
<label>Strefa czasowa (POSIX TZ) <input name="tz" id="tz" placeholder="CET-1CEST,M3.5.0,M10.5.0/3"></label>
<label>Hasło panelu (użytkownik admin, puste = brak) <input name="admin" type="password" placeholder="(bez zmian)"></label>
<label>Jasność <input name="brightness" id="brightness" type="range" min="0" max="100"
 oninput="fetch('/api/brightness?v='+this.value)"></label>
<button>Zapisz i uruchom ponownie</button></form></fieldset>
<fieldset><legend>Firmware i kopie zapasowe</legend>
<p><a href="/update"><b>Aktualizacja / powrót do oryginalnego firmware</b></a></p>
<p><a href="/backup/flash.bin">Pobierz pełny zrzut flash (4 MB)</a> &ndash; do przywrócenia przez UART (esptool).</p>
<p><a href="/backup/fs.bin">Pobierz obraz systemu plików LittleFS</a> (zdjęcia, GIF-y, ustawienia stocku).</p>
<button onclick="if(confirm('Restart?'))fetch('/api/reboot',{method:'POST'})">Restart</button>
<button onclick="if(confirm('Restart w trybie ratunkowym?'))fetch('/api/rescue',{method:'POST'})">Tryb ratunkowy</button>
</fieldset>
<script>
fetch('/api/info').then(r=>r.json()).then(i=>{
 const kb=v=>(v/1024).toFixed(1)+' KB';
 st.textContent=`${i.fw} ${i.version}  (core ${i.core}, SDK ${i.sdk})
IP: ${i.ip}  RSSI: ${i.rssi} dBm  uptime: ${i.uptime}s  reset: ${i.reset}
Flash: ${i.flash_real/1048576} MB  firmware: ${kb(i.sketch)}  wolne na OTA: ${kb(i.ota_free)}
Układ flash zgodny ze stockiem: ${i.layout_ok?'TAK':'NIE!'}  wolny RAM: ${i.heap} B`;
});
fetch('/api/settings').then(r=>r.json()).then(s=>{ssid.value=s.ssid;hostname.value=s.hostname;tz.value=s.tz;brightness.value=s.brightness;
 if(s.rescue)rescue.innerHTML='<p class="bad"><b>TRYB RATUNKOWY</b> ('+s.rescue+'). Działa tylko WiFi i aktualizacja.</p>'});
</script></body></html>)HTML";

static const char PAGE_UPDATE[] PROGMEM = R"HTML(<!DOCTYPE html><html lang="pl"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1"><title>Aktualizacja</title>
<link rel="stylesheet" href="/style.css"></head><body>
<h1>Aktualizacja firmware</h1>
<p>Można wgrać: ten firmware (nowszą wersję), <b>oryginalny firmware GeekMagic</b>
(plik <code>FW-Smalltv-Ultra-V9.x.bin</code> z repozytorium producenta, wypakowany z .zip) lub inny obraz
Arduino ESP8266 (np. ESPHome). Pliki <code>.bin</code> i <code>.bin.gz</code>.</p>
<fieldset>
<label><select id="t"><option value="fw">Firmware</option><option value="fs">System plików (obraz LittleFS)</option></select></label>
<input type="file" id="f" accept=".bin,.gz"><br>
<label><input type="checkbox" id="force"> Wymuś (pomiń blokady &ndash; tylko jeśli wiesz, co robisz)</label>
<button id="btn" onclick="go()">Sprawdź i wgraj</button>
<progress id="p" max="100" value="0" style="width:100%"></progress>
<pre id="log"></pre></fieldset>
<p><a href="/">&larr; Powrót</a></p>
<script>
const RET=)HTML" RETURN_PATH_BYTES R"HTML(;
const L=(m,c)=>{log.innerHTML+=`<span class="${c||''}">${m}</span>\n`};
const kb=v=>(v/1024).toFixed(1)+' KB';
const u32=(d,o)=>(d[o]|d[o+1]<<8|d[o+2]<<16|d[o+3]<<24)>>>0;
const pipe=async(d,s)=>new Uint8Array(await new Response(new Blob([d]).stream().pipeThrough(s)).arrayBuffer());
const find=(d,s)=>{const b=new TextEncoder().encode(s);outer:for(let i=0;i<=d.length-b.length;i++){for(let j=0;j<b.length;j++)if(d[i+j]!==b[j])continue outer;return i}return -1};
function checkFw(d,info){
 const e=[];
 if(d[0]!==0xE9){e.push('To nie jest obraz ESP8266 (magic).');return e}
 const fsz={0:512<<10,1:256<<10,2:1<<20,3:2<<20,4:4<<20,8:8<<20,9:16<<20}[d[3]>>4];
 if(!fsz||fsz>info.flash_real)e.push('Obraz dla innego rozmiaru flash ('+(fsz||'?')+' B).');
 const entry=u32(d,4),load0=u32(d,8);
 if(load0!==0x4010F000||entry<0x4010F000||entry>=0x40110000)e.push('Brak bootloadera eboot (Arduino ESP8266) albo obraz dla ESP32 - urządzenie NIE wystartuje.');
 if(d.length>info.fs_start)e.push('Obraz większy niż obszar firmware (1 MB).');
 // Droga powrotu: po wgraniu tego obrazu musi zostać miejsce na spakowany oryginał.
 const after=info.fs_start-Math.ceil(d.length/4096)*4096;
 if(after<RET)e.push(`Po wgraniu zostałoby tylko ${kb(after)} na OTA, a powrót do oryginału wymaga ${kb(RET)}. To byłaby droga w jedną stronę!`);
 return e;
}
function describe(d){
 if(find(d,'GeekMagic-Custom')>=0)return 'Ten projekt (GeekMagic-Custom)';
 const i=find(d,'\0Ultra-V9.');
 if(i>=0){const v=new TextDecoder().decode(d.slice(i+1,i+20)).match(/^Ultra-V9\.\d+\.\d+/);if(v)return 'Oryginalny firmware GeekMagic SmallTV-'+v[0]}
 if(find(d,'esphome')>=0)return 'ESPHome';
 if(find(d,'GeekMagic')>=0||find(d,'SmallTV')>=0)return 'Firmware GeekMagic INNEGO modelu?';
 return 'Nieznany obraz Arduino ESP8266';
}
async function go(){
 log.innerHTML='';const file=f.files[0];if(!file)return L('Wybierz plik.','bad');
 const info=await (await fetch('/api/info')).json();
 const fs=t.value==='fs';let data=new Uint8Array(await file.arrayBuffer()),raw=data;
 const gz=data[0]===0x1F&&data[1]===0x8B;
 if(gz){try{raw=await pipe(data,new DecompressionStream('gzip'))}catch(e){return L('Uszkodzony plik .gz','bad')}}
 L(`Plik: ${file.name}, ${kb(data.length)}${gz?' (gzip, po rozpakowaniu '+kb(raw.length)+')':''}`);
 let errs=[];
 if(fs){
  if(find(raw.subarray(0,64),'littlefs')<0)errs.push('To nie wygląda na obraz LittleFS.');
  if(raw.length>info.fs_size)errs.push('Obraz większy niż partycja FS.');
  if(gz){data=raw;L('Obraz FS wysyłam rozpakowany.')}
 }else{
  const what=raw[0]===0xE9?describe(raw):'';if(what)L('Rozpoznano: '+what,'ok');
  if(what.includes('INNEGO'))errs.push('Wygląda na firmware innego modelu GeekMagic - producent ostrzega, że może nie działać.');
  errs=errs.concat(checkFw(raw,info));
  if(data.length>info.ota_free&&!gz){L(`Za duży na OTA (${kb(data.length)} > ${kb(info.ota_free)}), kompresuję gzip...`,'warn');data=await pipe(raw,new CompressionStream('gzip'));L('Po kompresji: '+kb(data.length))}
  if(data.length>info.ota_free)errs.push(`Za duży nawet po kompresji: ${kb(data.length)} > wolne ${kb(info.ota_free)}.`);
 }
 errs.forEach(e=>L(e,'bad'));
 if(errs.length&&!force.checked)return L('Przerwano. Obecny firmware pozostaje bez zmian.','bad');
 if(!confirm('Wgrać? Nie odłączaj zasilania przez ok. 1 minutę.'))return;
 const fd=new FormData();fd.append(fs?'filesystem':'firmware',new Blob([data]),file.name);
 const x=new XMLHttpRequest();
 x.open('POST','/update?size='+data.length+(force.checked?'&force=1':''));
 x.upload.onprogress=e=>p.value=e.loaded/e.total*100;
 x.onload=()=>{L(x.responseText,x.status==200?'ok':'bad');if(x.status==200)L('Urządzenie się restartuje. Odśwież stronę za ok. 30 s (adres IP może się zmienić).')};
 x.onerror=()=>L('Błąd połączenia - jeśli nie było komunikatu OK, firmware nie został zmieniony.','bad');
 btn.disabled=true;x.send(fd);
}
</script></body></html>)HTML";
