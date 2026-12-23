#include "panel_file.h"
#include <LittleFS.h>
#include <MD5Builder.h>
#include "config.h"
#include "lang.h"
#include "web_auth.h"
#include "web_panel.h"

namespace {
const char* const FILE_NAME = OWN_DIR "/panel.gz";

ESP8266WebServer* srv = nullptr;
int8_t state = -1;  // -1: niesprawdzony, 0: brak lub inny, 1: pasuje
File file;
MD5Builder* md5 = nullptr;  // tylko podczas wysyłania pliku
uint32_t received = 0;
PGM_P error = nullptr;  // tekst we flash; nullptr = bez błędu

bool matches(MD5Builder& m) {
  uint8_t sum[16];
  m.calculate();
  m.getBytes(sum);
  return memcmp_P(sum, PANEL_MD5, sizeof sum) == 0;
}

void upload() {
  HTTPUpload& up = srv->upload();
  switch (up.status) {
    case UPLOAD_FILE_START: {
      error = nullptr;
      received = 0;
      if (!WebAuth::check(*srv)) {
        error = PSTR("401");
        return;
      }
      state = 0;  // stary panel i tak nie pasuje do tego firmware; miejsce może się przydać
      LittleFS.mkdir(OWN_DIR);
      LittleFS.remove(FILE_NAME);
      FSInfo fi;
      if (!LittleFS.info(fi) || fi.totalBytes - fi.usedBytes < PANEL_GZ_LEN + 16384) {
        error = TRP("za mało miejsca w pamięci plików", "not enough space in the file storage");
        return;
      }
      delete md5;
      md5 = new (std::nothrow) MD5Builder;
      file = LittleFS.open(FILE_NAME, "w");
      if (!md5 || !file) error = TRP("nie można utworzyć pliku", "cannot create the file");
      else md5->begin();
      break;
    }
    case UPLOAD_FILE_WRITE:
      if (error) return;
      received += up.currentSize;
      if (received > PANEL_GZ_LEN) error = TRP("to nie jest panel tej wersji", "not the panel of this version");
      else if (file.write(up.buf, up.currentSize) != up.currentSize) error = TRP("błąd zapisu", "write error");
      else md5->add(up.buf, up.currentSize);
      break;
    default:  // koniec albo przerwane połączenie
      if (up.status == UPLOAD_FILE_ABORTED && state == 1) return;  // zerwane już po odebraniu całego panelu
      if (file) file.close();
      if (!error && (up.status != UPLOAD_FILE_END || received != PANEL_GZ_LEN || !matches(*md5)))
        error = TRP("to nie jest panel tej wersji", "not the panel of this version");
      delete md5;
      md5 = nullptr;
      if (!error) state = 1;
      else if (WebAuth::check(*srv)) LittleFS.remove(FILE_NAME);
  }
  yield();
}
}  // namespace

bool PanelFile::ok() {
  if (state < 0) {
    state = 0;
    File f = LittleFS.open(FILE_NAME, "r");
    if (f && f.size() == PANEL_GZ_LEN) {
      MD5Builder m;
      m.begin();
      uint8_t buf[256];
      while (const size_t n = f.read(buf, sizeof buf)) m.add(buf, n);
      state = matches(m);
    }
  }
  return state;
}

void PanelFile::send(ESP8266WebServer& server) {
  File f = LittleFS.open(FILE_NAME, "r");
  server.sendHeader(F("Cache-Control"), F("no-cache"));
  server.streamFile(f, F("text/html; charset=utf-8"));  // nazwa *.gz: serwer sam dodaje Content-Encoding: gzip
}

void PanelFile::setup(ESP8266WebServer& server) {
  srv = &server;
  server.on(F("/api/panel"), HTTP_POST, []() {
    String j = F("{\"ok\":");
    j += error || state != 1 ? F("false,\"error\":\"") : F("true,\"error\":\"");
    if (error) j += FPSTR(error);
    j += F("\"}");
    srv->send(error && !strcmp_P("401", error) ? 401 : 200, F("application/json"), j);
  }, upload);
}
