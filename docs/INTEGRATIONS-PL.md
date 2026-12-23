# Własne karty, powiadomienia i MQTT

[English](INTEGRATIONS.md) · **Polski**

Wszystko działa w sieci domowej. `IP` to adres urządzenia (np. `192.168.1.23` albo `dayseemore.local`;
urządzenia skonfigurowane przed wersją 0.8.4 mają nazwę `geekmagic.local`, dopóki jej nie zmienisz w panelu).
Gdy panel ma hasło, dodaj do zapytań użytkownika `admin` i to hasło (`curl -u admin:hasło …`).
Gotowe przykłady z adresem Twojego urządzenia są w panelu: **Własne karty** i **Powiadomienia**.

## Własne karty

Karta to osobny ekran: tytuł, duża wartość z jednostką, opis i wykres słupkowy. Najwyżej 6 kart; każda jest
pokazywana przez czas ustawiony dla ekranu „Własne karty” (panel → Ekrany).

```bash
curl -X POST http://IP/api/card -H "Content-Type: application/json" \
  -d '{"id":"prad","title":"Prąd teraz","value":"42","unit":"gr/kWh","text":"najtaniej do 16:00","chart":[22,20,18,34,48,24],"mark":2,"warn":45}'
curl -X POST http://IP/api/card -d id=prad -d remove=1      # usunięcie
```

| Pole | Znaczenie |
|---|---|
| `id` | nazwa karty; wysłanie karty o tym samym `id` zastępuje ją w całości |
| `title`, `value`, `unit`, `text` | teksty (za długie są przycinane); potrzebne jest co najmniej jedno z `title`, `value`, `text`, `chart` |
| `chart` | liczby: tablica albo napis `"1,2,3"`; powyżej 24 sąsiednie są łączone (pokazywana jest największa) |
| `mark` | numer wyróżnionego słupka, od 0 |
| `warn` | od tej wartości słupki są w kolorze ostrzegawczym motywu |
| `min` | podstawa wykresu (domyślnie 0) |
| `ttl` | ważność w sekundach (domyślnie doba) – karta, której nikt nie odświeża, znika |

Karty są tylko w pamięci RAM: po restarcie trzeba je przysłać ponownie.

**Ze skryptu Google** (ten sam, co kalendarz – [CALENDAR-PL.md](CALENDAR-PL.md)): w projekcie Apps Script dodaj drugi
plik i wpisz w nim funkcję `cards()`, która zwraca listę takich obiektów. Skrypt może pobierać dane skądkolwiek
(`UrlFetchApp`, Arkusze Google…). Wklejenie nowej wersji głównego skryptu nie nadpisze tego pliku.
Przed wersją 0.8.2 funkcja nazywała się `karty()`: zmień nazwę swojej, gdy wkleisz nowy główny skrypt.

```js
function cards() {
  const arkusz = SpreadsheetApp.openById('…').getSheets()[0];
  return [{ id: 'budzet', title: 'Budżet', value: arkusz.getRange('B2').getValue(), unit: 'zł', text: 'zostało w tym miesiącu' }];
}
```

Potem uruchom **authorize** (gdy funkcja używa nowych usług Google), wdróż nową wersję i włącz
**Własne karty → Pobieraj karty ze skryptu Google**.

Gotowe karty (wywóz śmieci, paczki, budżet, odjazdy, cena prądu, ostrzeżenia IMGW, pranie…): [CARDS-PL.md](CARDS-PL.md).

## Powiadomienia

```bash
curl -X POST http://IP/api/notify -d "title=Pralka" -d "message=Pranie gotowe" -d time=30
curl -X POST http://IP/api/notify -d a=dismiss              # zamknięcie bieżącego
```

| Pole | Znaczenie |
|---|---|
| `title`, `message` | co najmniej jedno z nich |
| `from` | podpis na dole ekranu |
| `time` | na ile sekund, 3–3600 (domyślnie 30) |
| `priority` | `low` – nie pokazuj w nocy, `normal`, `high` – kolor ostrzegawczy, pełna jasność, przed innymi w kolejce |

Komunikat przejmuje ekran, a potem wraca zwykła rotacja. W kolejce mieszczą się 4; gdy jest pełna,
ważny komunikat wypiera ostatni zwykły. Alarm minutnika ma pierwszeństwo.

Home Assistant bez MQTT (`configuration.yaml`):

```yaml
rest_command:
  smalltv_notify:
    url: http://IP/api/notify
    method: post
    content_type: application/json
    payload: '{"title":{{ title|tojson }},"message":{{ message|tojson }},"from":"Home Assistant"}'
```

## MQTT (Home Assistant)

Panel → **Powiadomienia → MQTT**: adres brokera (np. dodatek Mosquitto), port, użytkownik i hasło. Home Assistant sam
wykryje urządzenie i pokaże: wybór ekranu, jasność, rotację, powiadomienie, przyciski minutnika i Pomodoro oraz stan
minutnika, Pomodoro i siłę Wi-Fi. Puste pole brokera wyłącza MQTT.

Tematy zaczynają się od `dayseemore/<nazwa urządzenia>/`:

| Temat | Treść |
|---|---|
| `status` | `online` / `offline` |
| `state` | JSON: `screen`, `brightness`, `rotation`, `timer`, `pomodoro`, `rssi` |
| `set/screen` | `weather`, `timer`, `stopwatch`, `calendar`, `forecast`, `next`, `pomodoro`, `mail`, `air`, `rates`, `tasks`, `reminders`, `day`, `network`, `card`, `rain` |
| `set/brightness`, `set/rotation` | `0`–`100`, `ON` / `OFF` (zapisywane w ustawieniach) |
| `set/notify` | zwykły tekst albo JSON jak wyżej |
| `set/card` | JSON karty; wysłany jako „retained” wróci po restarcie urządzenia |
| `set/timer` | `start`, `pause`, `reset`, `dismiss` |
| `set/stopwatch` | `start`, `pause`, `reset` |
| `set/pomodoro` | `start`, `pause`, `reset`, `skip` |

Połączenie z brokerem **nie jest szyfrowane** (na TLS nie ma dość pamięci), więc broker powinien być w sieci domowej.
Hasło MQTT jest zapisane w urządzeniu; panel go nie pokazuje i nie trafia ono do kopii ustawień.

## Deszcz na 2 godziny

Panel → **Pogoda → Deszcz na 2 godziny**. Opady co 15 minut z Open-Meteo, odświeżane co kwadrans. W Europie Środkowej
i Ameryce Północnej dane pochodzą z modeli o takiej rozdzielczości, gdzie indziej Open-Meteo wylicza je z godzinowych.
Domyślnie ekran pojawia się w rotacji tylko wtedy, gdy pada albo zacznie padać w ciągu 2 godzin.
