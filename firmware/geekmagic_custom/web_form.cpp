#include "web_form.h"
#include <memory>
#include <new>
#include <utility>

#ifndef WEBSERVER_MAX_POST_ARGS
#define WEBSERVER_MAX_POST_ARGS 32
#endif
#ifndef WEB_FORM_FILE_WAIT
#define WEB_FORM_FILE_WAIT 30000  // ms ciszy w trakcie wysyłania pliku, po których uznajemy je za przerwane
#endif

namespace {
const size_t MAX_BOUNDARY = 70;  // RFC 2046

// Treść zapytania: po len bajtach (0 = nieznana długość) kończy się od razu, bez czekania na dalsze dane.
struct Body {
  WiFiClient& client;
  uint32_t left;
  const bool limited;
  Body(WiFiClient& c, uint32_t len) : client(c), left(len), limited(len) {}

  // Następny bajt; -1: koniec treści, klient się rozłączył albo milczy dłużej niż waitMs.
  int read(uint32_t waitMs) {
    if (limited && !left) return -1;
    int b = client.read();
    if (b < 0) {
      const uint32_t t0 = millis();
      do {
        yield();
        b = client.read();
      } while (b < 0 && client.connected() && millis() - t0 < waitMs);
    }
    left -= b >= 0;
    return b;
  }
};

// Wiersz bez końcowego CRLF; false: brak dalszych danych (line = to, co przyszło) albo pamięci.
bool readLine(Body& in, String& line) {
  line = String();
  for (bool cr = false;;) {
    const int b = in.read(HTTP_MAX_POST_WAIT);
    if (b < 0) return false;
    if (cr) {
      if (b == '\n') return true;
    } else if (b == '\r') {
      cr = true;
    } else if (!line.concat((char)b)) {
      return false;
    }
  }
}
}  // namespace

namespace esp8266webserver {

// Zachowanie jak w bibliotece (te same pola i ta sama kolejność wywołań obsługi pliku), z różnicami:
//  * pole "plain" z wcześniejszego zapytania przestaje się liczyć - tablica nie ma na nie miejsca,
//  * najwyżej WEBSERVER_MAX_POST_ARGS pól i separator do 70 znaków, inaczej zapytanie jest odrzucane,
//  * cisza, rozłączenie lub brak pamięci kończą czytanie; po odrzuconym zapytaniu nie zostają żadne pola.
// false: serwer zamyka połączenie bez odpowiedzi.
template <>
bool ESP8266WebServerTemplate<WiFiServer>::_parseForm(WiFiClient& client, const String& boundary, uint32_t len) {
  _currentArgsHavePlain = 0;
  bool fileSeen = false;  // obsługa pliku dostała UPLOAD_FILE_START: o przerwaniu też musi się dowiedzieć
  const auto dropFields = [this]() {
    delete[] _postArgs;
    _postArgs = nullptr;
    _postArgsLen = 0;
  };
  const auto reject = [&]() {
    if (fileSeen) _parseFormUploadAborted();
    dropFields();
    return false;
  };
  const auto passUpload = [this]() {
    if (_currentHandler && _currentHandler->canUpload(_currentUri)) _currentHandler->upload(*this, _currentUri, *_currentUpload);
  };

  dropFields();
  if (boundary.length() == 0 || boundary.length() > MAX_BOUNDARY) return false;
  char fileEnd[4 + MAX_BOUNDARY + 1];  // "\r\n--separator": koniec pliku
  const int fileEndLen = snprintf_P(fileEnd, sizeof fileEnd, PSTR("\r\n--%s"), boundary.c_str());
  const char* const delim = fileEnd + 2;
  const size_t delimLen = fileEndLen - 2;

  Body in(client, len);
  String line;
  for (int i = 0; i < 3 && line.length() == 0; i++)
    if (!readLine(in, line)) return false;
  if (line != delim) return false;
  _postArgs = new (std::nothrow) RequestArgument[WEBSERVER_MAX_POST_ARGS];
  if (!_postArgs) return false;

  for (bool last = false; !last;) {
    if (!readLine(in, line)) return reject();
    if (line.length() <= 19 || !line.substring(0, 19).equalsIgnoreCase(F("Content-Disposition"))) continue;
    const int eq = line.indexOf('=');
    if (eq == -1) continue;
    // name="pole" albo name="pole"; filename="plik"
    String name = line.substring(eq + 2), fileName;
    const int eq2 = name.indexOf('=');
    const bool isFile = eq2 != -1;
    if (isFile) {
      fileName = name.substring(eq2 + 2, name.length() - 1);
      name = name.substring(0, name.indexOf('"'));
      if (fileName == F("blob") && hasArg(F("filename"))) fileName = arg(F("filename"));
    } else {
      name = name.substring(0, name.length() - 1);
    }
    String type = F("text/plain");
    for (;;) {  // pozostałe nagłówki części, do pustego wiersza
      if (!readLine(in, line)) return reject();
      if (line.length() == 0) break;
      if (line.length() > 12 && line.substring(0, 12).equalsIgnoreCase(F("Content-Type"))) type = line.substring(line.indexOf(':') + 2);
    }

    if (!isFile) {
      if (_postArgsLen >= WEBSERVER_MAX_POST_ARGS) return reject();
      String value;
      for (;;) {
        const bool whole = readLine(in, line);
        if (strncmp(line.c_str(), delim, delimLen) == 0) {
          last = strcmp(line.c_str() + delimLen, "--") == 0;
          if (whole || last) break;  // po ostatnim separatorze CRLF nie jest wymagane (RFC 2046)
        }
        if (!whole) return reject();
        if ((value.length() && !value.concat('\n')) || !value.concat(line)) return reject();
      }
      RequestArgument& a = _postArgs[_postArgsLen++];
      a.key = std::move(name);
      a.value = std::move(value);
      continue;
    }

    if (!_currentUpload) _currentUpload.reset(new (std::nothrow) HTTPUpload());
    if (!_currentUpload) return reject();
    _currentUpload->status = UPLOAD_FILE_START;
    _currentUpload->name = name;
    _currentUpload->filename = fileName;
    _currentUpload->type = type;
    _currentUpload->totalSize = 0;
    _currentUpload->currentSize = 0;
    _currentUpload->contentLength = len;
    fileSeen = true;
    passUpload();
    _currentUpload->status = UPLOAD_FILE_WRITE;
    for (int matched = 0; matched < fileEndLen;) {
      const int b = in.read(WEB_FORM_FILE_WAIT);
      if (b < 0) return reject();
      if ((char)b == fileEnd[matched]) {
        matched++;
        continue;
      }
      for (int i = 0; i < matched; i++) _uploadWriteByte(fileEnd[i]);  // to jednak nie był separator
      matched = (char)b == fileEnd[0];
      if (!matched) _uploadWriteByte(b);
    }
    passUpload();
    _currentUpload->totalSize += _currentUpload->currentSize;
    _currentUpload->status = UPLOAD_FILE_END;
    passUpload();
    const bool whole = readLine(in, line);
    last = line == "--";
    if (!whole && !last) return reject();
  }

  // Wynik: pola formularza, potem pola z adresu.
  const int total = _postArgsLen + _currentArgCount;
  RequestArgument* all = new (std::nothrow) RequestArgument[total];
  if (!all) return reject();
  for (int i = 0; i < total; i++) all[i] = std::move(i < _postArgsLen ? _postArgs[i] : _currentArgs[i - _postArgsLen]);
  delete[] _currentArgs;
  _currentArgs = all;
  _currentArgCount = total;
  dropFields();
  return true;
}

}  // namespace esp8266webserver
