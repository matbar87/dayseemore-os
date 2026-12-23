#include "photos.h"
#include <LittleFS.h>
#include "web_auth.h"

namespace {
ESP8266WebServer* srv = nullptr;

void list() {
  if (!WebAuth::check(*srv)) return WebAuth::request(*srv);
  srv->setContentLength(CONTENT_LENGTH_UNKNOWN);
  srv->send(200, F("application/json"), "[0");
  for (const char* path : {"/image/", "/gif/"}) {
    Dir d = LittleFS.openDir(path);
    while (d.next()) {
      const String n = d.fileName();
      if (!d.isFile() || n.indexOf('"') >= 0 || n.indexOf('\\') >= 0) continue;
      String j = F(",[\"");
      j += path + n;
      j += F("\",");
      j += d.fileSize();
      j += ']';
      srv->sendContent(j);
    }
  }
  srv->sendContent("]");
  srv->sendContent("");
}

void erase() {
  if (!WebAuth::check(*srv)) return WebAuth::request(*srv);
  const String n = srv->arg("n");
  const bool ok = (n.startsWith(F("/image/")) || n.startsWith(F("/gif/"))) && n.indexOf(F("..")) < 0 && LittleFS.remove(n);
  srv->send(200, F("application/json"), ok ? F("{\"ok\":true}") : F("{\"ok\":false}"));
}
}  // namespace

void Photos::setup(ESP8266WebServer& server) {
  srv = &server;
  server.on(F("/api/photos"), HTTP_GET, list);
  server.on(F("/api/photos"), HTTP_POST, erase);
}
