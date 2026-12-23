// Test na PC: formularze multipart wysyłane do prawdziwego ESP8266WebServer (atrapy z tests/host rdzenia,
// prawdziwe gniazda na 127.0.0.1), z wykrywaniem wyjścia poza bufor (ASan/UBSan).
// Bez web_form.cpp (./run.sh stock) ten sam test pokazuje błędy biblioteki.
//   test <port>              wszystkie przypadki
//   test <port> <przypadek>  jeden (stan serwera z poprzednich zapytań nie przenosi się)
#include <Arduino.h>
#include <ESP8266WebServer.h>
#ifndef STOCK_PARSER
#include "web_form.h"
#endif
#include "web_auth.h"
#include "client.h"

Settings settings;
static bool physical = false;
bool SafeBoot::noPassword() { return physical; }


// Co zobaczyła obsługa zapytania: "nazwa=wartość;..." oraz pobrany plik.
static std::string seen, file;
static int starts, ends, aborts;

static void collect() {
  seen.clear();
  for (int i = 0; i < server->args(); i++) seen += std::string(server->argName(i).c_str()) + "=" + server->arg(i).c_str() + ";";
  // Tak samo pytają handleSettingsPost() i bodyTo(): brakująca nazwa = przejście przez całą tablicę.
  if (server->hasArg("nosave")) seen += "[nosave]";
  if (server->hasArg("plain")) seen += "[plain]";
  if (server->arg("brak").length()) seen += "[brak]";
  server->send(200, "text/plain", "ok");
}

static void upload() {
  HTTPUpload& up = server->upload();
  if (up.status == UPLOAD_FILE_START) {
    starts++;
    file = server->arg("size").c_str();
    file += '|';
  } else if (up.status == UPLOAD_FILE_WRITE) {
    file.append(reinterpret_cast<const char*>(up.buf), up.currentSize);
  } else if (up.status == UPLOAD_FILE_END) {
    ends++;
  } else {
    aborts++;
  }
}

// Tabela tras jak w main.cpp: własna klasa bez canUpload().
class Routes : public esp8266webserver::RequestHandler<WiFiServer> {
  bool canHandle(HTTPMethod m, const String& uri) override { return m != HTTP_GET ? uri == "/api/settings" : uri == "/get"; }
  bool handle(ESP8266WebServer&, HTTPMethod, const String&) override {
    collect();
    return true;
  }
};

// Zapytanie; seen = "-", gdy obsługa nie została wywołana.
static std::string run(const Req& r, uint32_t* ms = nullptr) {
  seen = "-";
  return ask(r, ms);
}

// ---------------------------------------------------------------- przypadki

// Zgłoszony błąd: po zwykłym POST serwer pamięta "jest też plain", a formularz multipart nie ma na to miejsca.
static void casePlain() {
  check("JSON", run(post("/api/settings", "application/json", "{}")), HTTP_200);
  check("  treść", seen, "[plain]");
  check("multipart po JSON", run(form("/api/settings", field("a", "1") + field("b", "dwa"))), HTTP_200);
  check("  pola", seen, "a=1;b=dwa;");
  check("zwykły formularz po multipart", run(post("/api/settings?q=1", "application/x-www-form-urlencoded", "c=3")), HTTP_200);
  check("  pola", seen, "q=1;c=3;[plain]");
  check("multipart z polem w adresie", run(form("/api/settings?nosave=1", field("a", "1"))), HTTP_200);
  check("  pola", seen, "a=1;nosave=1;[nosave]");
}

// Tablica na pola ma WEBSERVER_MAX_POST_ARGS miejsc; nadmiarowe pola nie mogą pisać za nią.
static void caseMany() {
  std::string b, want;
  for (int i = 0; i < WEBSERVER_MAX_POST_ARGS; i++) b += field("k" + std::to_string(i), "v"), want += "k" + std::to_string(i) + "=v;";
  check("32 pola", run(form("/api/settings", b)), HTTP_200);
  check("  pola", seen, want);
  for (int i = 0; i < 200; i++) b += field("n" + std::to_string(i), "v");
  check("232 pola: odrzucone", run(form("/api/settings", b)), "");
  check("  obsługa niewywołana", seen, "-");
  check("następne zapytanie", run(form("/api/settings", field("a", "1"))), HTTP_200);
  check("  bez pól z odrzuconego", seen, "a=1;");
}

// Separator z nagłówka trafia do tablicy na stosie (4 KB na całe urządzenie).
static void caseBoundary() {
  const std::string ok70(70, 'b'), big(6000, 'b');
  check("separator 70 znaków", run(form("/upload?size=3", "--" + ok70 + filePart("abc").substr(4), ok70)), HTTP_200);
  check("  plik", file, "3|abc");
  starts = 0;
  check("separator 6000 znaków: odrzucony", run(form("/upload", "--" + big + filePart("abc").substr(4), big)), "");
  check("  obsługa pliku niewywołana", std::to_string(starts), "0");
  check("pusty separator: odrzucony", run(form("/api/settings", field("a", "1", ""), "")), "");
}

// Urwany formularz nie może zatrzymać urządzenia (biblioteka czeka w nieskończonej pętli).
static void caseCut() {
  uint32_t ms = 0;
  const std::string h = head("/api/settings", "multipart/form-data; boundary=XX", 500);
  run({{h + field("a", "1").substr(0, 60)}, 0, true}, &ms);
  check("rozłączenie w nagłówku pola", ms < 8000 ? "wolny" : "zajęty", "wolny");
  run({{h + "--XX\r\nContent-Disposition: form-data; name=\"a\"\r\n\r\nwartosc"}, 0, true}, &ms);
  check("rozłączenie w wartości pola", ms < 8000 ? "wolny" : "zajęty", "wolny");
  check("cisza zamiast końca: zamknięte", run({{h + field("a", "1") + field("b", "2")}}, &ms), "");
  check("  po limicie czasu", ms < 8000 ? "wolny" : "zajęty", "wolny");
  check("  obsługa niewywołana", seen, "-");
  check("następne zapytanie", run(post("/api/settings", "application/x-www-form-urlencoded", "c=3")), HTTP_200);
  check("  bez pól z urwanego", seen, "c=3;[plain]");
}

// Wgrywanie plików (firmware, panel, kopia oryginału) działa jak w bibliotece.
static void caseUpload() {
  std::string data;
  for (int i = 0; i < 300000; i++) data += char((i * 31 + i / 251) & 0xFF);
  data += "\r\n--X\r\n\r\n--XY\r";  // prawie separator
  starts = ends = 0;
  check("JSON przed plikiem", run(post("/api/settings", "application/json", "{}")), HTTP_200);
  check("plik 300 KB", run(form("/upload?size=7", filePart(data))), HTTP_200);
  check("  zawartość", file == "7|" + data ? "zgodna" : "inna", "zgodna");
  check("  start/koniec", std::to_string(starts) + "/" + std::to_string(ends), "1/1");
  check("  pola po pliku", seen, "size=7;");
  check("pole, plik, pole", run(form("/upload", field("a", "1") + filePart("abc") + field("b", "2"))), HTTP_200);
  check("  pola", seen, "a=1;b=2;");
  check("  plik", file, "|abc");
  check("pusty plik", run(form("/upload", filePart(""))), HTTP_200);
  check("  plik", file, "|");
  Req slow = form("/upload?size=3", filePart("abcdefgh"));
  std::string all = slow.parts[0];
  slow.parts.clear();
  for (size_t i = 0; i < all.size(); i += 9) slow.parts.push_back(all.substr(i, 9));
  slow.gapMs = 15;
  check("plik w porcjach po 9 bajtów", run(slow), HTTP_200);
  check("  plik", file, "3|abcdefgh");
  aborts = 0;
  run({{head("/upload", "multipart/form-data; boundary=XX", 9000) + field("stare", "1") + filePart(std::string(3000, 'z')).substr(0, 2500)}, 0, true});
  check("urwany plik: zgłoszony", std::to_string(aborts), "1");
  check("następne zapytanie", run({{"GET /get HTTP/1.1\r\nHost: x\r\nConnection: close\r\n\r\n"}}), HTTP_200);
  check("  bez pól z urwanego", server->hasArg("stare") ? "stare" : "", "");
  uint32_t ms = 0;
  aborts = 0;
  check("cisza w trakcie pliku: zamknięte",
        run({{head("/upload", "multipart/form-data; boundary=XX", 9000) + filePart("abc")}}, &ms), "");
  check("  zgłoszona po limicie czasu", std::to_string(aborts) + (ms < 9000 ? " wolny" : " zajęty"), "1 wolny");
  check("plik na trasę bez wgrywania", run(form("/api/settings", filePart("abc") + field("a", "1"))), HTTP_200);
  check("  pola", seen, "a=1;");
}

static void caseText() {
  check("wartość wielowierszowa", run(form("/api/settings", field("a", "x\r\n\r\ny"))), HTTP_200);
  check("  pola", seen, "a=x\n\ny;");
  check("pole z Content-Type",
        run(form("/api/settings", "--XX\r\nContent-Disposition: form-data; name=\"a\"\r\nContent-Type: text/plain\r\n\r\nzażółć\r\n")), HTTP_200);
  check("  pola", seen, "a=zażółć;");
  check("separator w cudzysłowie", run(post("/api/settings", "multipart/form-data; boundary=\"XX\"", field("a", "1") + "--XX--\r\n")), HTTP_200);
  check("  pola", seen, "a=1;");
  // CRLF po ostatnim separatorze jest opcjonalne; bez niego odpowiedź ma przyjść od razu.
  uint32_t ms = 0;
  check("koniec bez CRLF, pole", run(post("/api/settings", "multipart/form-data; boundary=XX", field("a", "1") + "--XX--"), &ms), HTTP_200);
  check("  pola", seen + (ms < 2000 ? "" : " wolno"), "a=1;");
  starts = ends = aborts = 0;
  check("koniec bez CRLF, plik", run(post("/upload", "multipart/form-data; boundary=XX", filePart("abc") + "--XX--"), &ms), HTTP_200);
  check("  plik", file + (ms < 2000 ? "" : " wolno"), "|abc");
  check("  start/koniec/przerwane", std::to_string(starts) + "/" + std::to_string(ends) + "/" + std::to_string(aborts), "1/1/0");
  check("urwany ostatni separator: odrzucony", run(post("/api/settings", "multipart/form-data; boundary=XX", field("a", "1") + "--XX")), "");
  check("treść bez separatora: odrzucona", run(post("/api/settings", "multipart/form-data; boundary=XX", "a=1\r\nb=2\r\n")), "");
}

// Hasło panelu i zapytania z obcych stron (web_auth.h).
static void caseAuth() {
  const auto get = [](const std::string& extra, const std::string& host = "192.168.1.5") {
    return run({{"GET /auth HTTP/1.1\r\nHost: " + host + "\r\nConnection: close\r\n" + extra + "\r\n"}});
  };
  const char NO[] = "HTTP/1.1 401 Unauthorized", FORBIDDEN[] = "HTTP/1.1 403 Forbidden";
  check("bez hasła w ustawieniach", get(""), HTTP_200);
  settings.adminPass = "zażółć: gęślą";
  check("brak hasła", get(""), NO);
  check("dobre hasło", get("Authorization: Basic YWRtaW46emHFvMOzxYLEhzogZ8SZxZtsxIU=\r\n"), HTTP_200);
  check("inny użytkownik", get("Authorization: Basic cm9vdDp6YcW8w7PFgsSHOiBnxJnFm2zEhQ==\r\n"), NO);
  check("początek hasła", get("Authorization: Basic YWRtaW46emHFvMOzxYLEhw==\r\n"), NO);
  check("samo Basic", get("Authorization: Basic \r\n"), NO);
  check("Digest", get("Authorization: Digest username=\"admin\"\r\n"), NO);
  physical = true;
  check("tryb ratunkowy z cykli zasilania", get(""), HTTP_200);
  physical = false;
  settings.adminPass = "";
  check("obca strona", get("Origin: http://zlo.example\r\n"), FORBIDDEN);
  check("własna strona", get("Origin: http://192.168.1.5\r\n"), HTTP_200);
  check("obca nazwa: na adres IP", get("", "zlo.example"), "HTTP/1.1 302 Found");
}

int main(int argc, char** argv) {
  port = argc > 1 ? atoi(argv[1]) : 18080;
  const std::string only = argc > 2 ? argv[2] : "";
  global_ipv4_netfmt = NO_GLOBAL_BINDING;
  millis();
  server = new ESP8266WebServer(port);
  server->addHandler(new Routes());
  server->on("/upload", HTTP_POST, collect, upload);
  server->on("/auth", HTTP_GET, [] { WebAuth::check(*server) ? server->send(200, "text/plain", "ok") : WebAuth::request(*server); });
  WebAuth::setup(*server);
  server->begin();
  const struct {
    const char* name;
    void (*fn)();
  } cases[] = {{"plain", casePlain}, {"many", caseMany}, {"boundary", caseBoundary}, {"cut", caseCut}, {"upload", caseUpload}, {"text", caseText}, {"auth", caseAuth}};
  for (const auto& c : cases)
    if (only.empty() || only == c.name) c.fn();
  if (failed) printf("BŁĘDY: %d\n", failed);
  return failed != 0;
}
