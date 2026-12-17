// Strony WWW trzymane w PROGMEM (we flash, nie w RAM).
#pragma once
#include <Arduino.h>

#include "config.h"
#define GM_STR2(x) #x
#define GM_STR(x) GM_STR2(x)

static const char PAGE_CSS[] PROGMEM = R"CSS(
body{font-family:system-ui,sans-serif;max-width:720px;margin:1em auto;padding:0 1em;background:#111;color:#eee}
a{color:#6cf}h1{font-size:1.4em}fieldset{border:1px solid #444;border-radius:8px;margin:1em 0}
input,select,button{font-size:1em;margin:.2em 0;padding:.3em}button{cursor:pointer}
.ok{color:#6f6}.bad{color:#f66}.warn{color:#fc6}pre{white-space:pre-wrap;background:#222;padding:.5em;border-radius:6px}
label{display:block}button:disabled{opacity:.45;cursor:default}button.danger{background:#7a1f1f;color:#fff;border:1px solid #c44}
button{display:block;width:100%;max-width:420px}fieldset p{margin:.8em 0 .3em}
)CSS";

// Panel główny: web/panel.html -> web_panel.h (gzip, tools/make_web.py).

static const char PAGE_UPDATE[] PROGMEM = R"HTML(<!DOCTYPE html><html lang="pl"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1"><title>Aktualizacja</title>
<link rel="stylesheet" href="/style.css"></head><body>
<h1>Aktualizacja firmware</h1>
<p>Można wgrać: ten firmware (nowszą wersję; jeśli nie zmieści się obok obecnego, strona podpowie drogę przez oryginał), <b>oryginalny firmware GeekMagic</b>
(plik <code>FW-Smalltv-Ultra-V9.x.bin</code> z repozytorium producenta, wypakowany z .zip) lub inny obraz
Arduino ESP8266 (np. ESPHome). Pliki <code>.bin</code> i <code>.bin.gz</code>.</p>
<fieldset>
<p>1. Wybierz plik &ndash; zostanie od razu sprawdzony (nic jeszcze nie jest wgrywane).</p>
<input type="file" id="f" accept=".bin,.gz" onchange="check()"><br>
<label><input type="checkbox" id="force" onchange="check()"> Wymuś (pomiń blokady &ndash; tylko jeśli wiesz, co robisz)</label>
<p>2. Wybierz, co zrobić z plikiem:</p>
<button id="keep" onclick="keepCopy()" disabled>Zapisz jako kopię oryginału (obecny firmware zostaje)</button>
<button id="btn" onclick="flash()" disabled>Wgraj jako firmware</button>
<progress id="p" max="100" value="0" style="width:100%"></progress>
<pre id="log"></pre></fieldset>
<p><a href="/">&larr; Powrót</a></p>
<script>
const RET=)HTML" GM_STR(RETURN_PATH_BYTES) R"HTML(;
const L=(m,c)=>{log.innerHTML+=`<span class="${c||''}">${m}</span>\n`};
const kb=v=>(v/1024).toFixed(1)+' KB';
const u32=(d,o)=>(d[o]|d[o+1]<<8|d[o+2]<<16|d[o+3]<<24)>>>0;
// MD5 (RFC 1321): urządzenie porównuje sumę przed zleceniem kopii obrazu bootloaderowi.
const md5=d=>{const K=[],S=[7,12,17,22,5,9,14,20,4,11,16,23,6,10,15,21];for(let i=0;i<64;i++)K[i]=Math.floor(Math.abs(Math.sin(i+1))*2**32)>>>0;
 const n=d.length,l=(((n+8)>>6)+1)*64,b=new Uint8Array(l);b.set(d);b[n]=128;const v=new DataView(b.buffer);
 v.setUint32(l-8,(n*8)>>>0,true);v.setUint32(l-4,Math.floor(n/536870912),true);let h=[0x67452301,0xefcdab89,0x98badcfe,0x10325476];
 for(let o=0;o<l;o+=64){let a=h[0],B=h[1],c=h[2],e=h[3];
  for(let i=0;i<64;i++){const r=i>>4;let f,g;
   if(r==0){f=(B&c)|(~B&e);g=i}else if(r==1){f=(e&B)|(~e&c);g=(5*i+1)&15}else if(r==2){f=B^c^e;g=(3*i+5)&15}else{f=c^(B|~e);g=(7*i)&15}
   const t=e;e=c;c=B;const x=(a+f+K[i]+v.getUint32(o+g*4,true))|0,s=S[r*4+(i&3)];B=(B+((x<<s)|(x>>>(32-s))))|0;a=t}
  h=[(h[0]+a)|0,(h[1]+B)|0,(h[2]+c)|0,(h[3]+e)|0]}
 return h.map(x=>[0,8,16,24].map(s=>((x>>>s)&255).toString(16).padStart(2,'0')).join('')).join('')};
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
let stock=null;
const crc32=d=>{let c=~0;for(let i=0;i<d.length;i++){c^=d[i];for(let k=0;k<8;k++)c=(c>>>1)^(0xEDB88320&-(c&1))}return (~c)>>>0};
const same=(a,b)=>{if(a.length!==b.length)return false;for(let i=0;i<a.length;i++)if(a[i]!==b[i])return false;return true};
// Kopia oryginału w pamięci urządzenia: do przywracania jednym kliknięciem z panelu.
async function prepStock(raw,ver,orig){
 // Mniejsza z wersji: plik .gz od użytkownika (np. firmware/stock, gzip -9) albo kompresja przeglądarki.
 let gz=await pipe(raw,new CompressionStream('gzip'));if(orig&&orig.length<=gz.length)gz=orig;
 if(gz.length>RET)throw new Error(`spakowany oryginał ma ${kb(gz.length)}, więcej niż zapas na powrót (${kb(RET)})`);
 if(!same(await pipe(gz,new DecompressionStream('gzip')),raw))throw new Error('kompresja nie zgadza się z oryginałem');
 stock={gz,ver,crc:crc32(gz)};keep.disabled=false;
 L('Ten oryginał można zapisać na urządzeniu ('+kb(gz.length)+'), żeby wracać do niego jednym kliknięciem w panelu (Urządzenie → Powrót do oryginału).','ok');
}
async function keepCopy(){
 if(!stock)return;keep.disabled=true;
 const fd=new FormData();fd.append('stock',new Blob([stock.gz]),'stock.gz');
 const x=new XMLHttpRequest();
 x.open('POST','/api/stockfw?size='+stock.gz.length+'&crc='+stock.crc.toString(16).padStart(8,'0')+'&name='+encodeURIComponent(stock.ver));
 x.upload.onprogress=e=>p.value=e.loaded/e.total*100;
 x.onload=()=>{let r={};try{r=JSON.parse(x.responseText)}catch(e){}
  if(r.ok)L('Zapisano kopię oryginału ('+stock.ver+') na urządzeniu. Obecny firmware działa dalej bez zmian. Możesz zamknąć tę stronę.','ok');
  else{L('Nie zapisano kopii: '+(r.error||x.status),'bad');keep.disabled=false}};
 x.onerror=()=>{L('Błąd połączenia przy zapisie kopii.','bad');keep.disabled=false};
 x.send(fd);
}
function describe(d){
 if(find(d,'GeekMagic-Custom')>=0)return 'Ten projekt (GeekMagic-Custom)';
 const i=find(d,'\0Ultra-V9.');
 if(i>=0){const v=new TextDecoder().decode(d.slice(i+1,i+20)).match(/^Ultra-V9\.\d+\.\d+/);if(v)return 'Oryginalny firmware GeekMagic SmallTV-'+v[0]}
 if(find(d,'esphome')>=0)return 'ESPHome';
 if(find(d,'GeekMagic')>=0||find(d,'SmallTV')>=0)return 'Firmware GeekMagic INNEGO modelu?';
 return 'Nieznany obraz Arduino ESP8266';
}
let ready=null,seq=0;
async function check(){
 const my=++seq;log.innerHTML='';p.value=0;ready=null;stock=null;btn.disabled=keep.disabled=true;btn.textContent='Wgraj jako firmware';
 const file=f.files[0];if(!file)return;
 const info=await (await fetch('/api/info')).json();
 let data=new Uint8Array(await file.arrayBuffer()),raw=data;
 const gz=data[0]===0x1F&&data[1]===0x8B;
 if(gz){try{raw=await pipe(data,new DecompressionStream('gzip'))}catch(e){return L('Uszkodzony plik .gz','bad')}}
 if(my!==seq)return;
 L(`Plik: ${file.name}, ${kb(data.length)}${gz?' (gzip, po rozpakowaniu '+kb(raw.length)+')':''}`);
 let errs=[],tooBig=false;
 const what=raw[0]===0xE9?describe(raw):'';if(what)L('Rozpoznano: '+what,'ok');
 const ver=(what.match(/Ultra-V9\.\d+\.\d+/)||[])[0];
 if(what.includes('INNEGO'))errs.push('Wygląda na firmware innego modelu GeekMagic - producent ostrzega, że może nie działać.');
 errs=errs.concat(checkFw(raw,info));
 if(data.length>info.ota_free&&!gz){L(`Za duży na OTA (${kb(data.length)} > ${kb(info.ota_free)}), kompresuję gzip...`,'warn');data=await pipe(raw,new CompressionStream('gzip'));L('Po kompresji: '+kb(data.length))}
 if(data.length>info.ota_free){tooBig=true;errs.push(`Nie zmieści się obok działającego firmware: ${kb(data.length)} > wolne ${kb(info.ota_free)}.`)}
 if(ver&&!errs.length&&info.fw==='GeekMagic-Custom'){try{await prepStock(raw,ver,gz?data:null)}catch(e){L('Kopii nie da się przygotować: '+e.message,'warn')}}
 if(my!==seq)return;
 errs.forEach(e=>L(e,'bad'));
 if(tooBig&&info.fw==='GeekMagic-Custom'){
  L('Wgraj go w dwóch krokach (bezpiecznie): 1) wróć do oryginału (panel: Urządzenie → Powrót do oryginalnego firmware), '+
    '2) na stronie aktualizacji oryginału (http://'+location.host+'/update) wgraj ten plik .bin.gz. Ustawienia tego firmware zostaną zachowane.','warn');
  return L('Nie można wgrać tego pliku tutaj. Obecny firmware pozostaje bez zmian.','bad');
 }
 if(errs.length&&!force.checked)return L('Nie można wgrać tego pliku. Obecny firmware pozostaje bez zmian.','bad');
 ready={data,name:file.name,ver};btn.disabled=false;
 if(ver){btn.textContent='Wgraj oryginał teraz (zastąpi ten firmware)';btn.className='danger'}else btn.className='';
 L(ver?'Plik gotowy. „Zapisz jako kopię” tylko przechowa oryginał na później; „Wgraj oryginał teraz” od razu przełączy urządzenie na firmware producenta.'
      :'Plik gotowy do wgrania. Kliknij „Wgraj jako firmware”.','ok');
}
function flash(){
 if(!ready)return;const {data,name,ver}=ready;
 if(!confirm(ver?'Wgrać ORYGINALNY firmware producenta zamiast tego? Urządzenie przełączy się na oryginał. Nie odłączaj zasilania przez ok. 1 minutę.'
                :'Wgrać? Nie odłączaj zasilania przez ok. 1 minutę.'))return;
 L('Liczę sumę MD5...');const sum=md5(data);
 const fd=new FormData();fd.append('firmware',new Blob([data]),name);
 const x=new XMLHttpRequest();
 x.open('POST','/update?size='+data.length+'&md5='+sum+(force.checked?'&force=1':''));
 x.upload.onprogress=e=>p.value=e.loaded/e.total*100;
 x.onload=()=>{L(x.responseText,x.status==200?'ok':'bad');if(x.status==200)L('Urządzenie się restartuje. Odśwież stronę za ok. 30 s (adres IP może się zmienić).');else btn.disabled=false};
 x.onerror=()=>{L('Błąd połączenia - jeśli nie było komunikatu OK, firmware nie został zmieniony.','bad');btn.disabled=false};
 btn.disabled=keep.disabled=true;f.disabled=true;x.send(fd);
}
</script></body></html>)HTML";
