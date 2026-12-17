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

// Strona aktualizacji: web/update.html -> web_update.h (gzip, tools/make_web.py).
