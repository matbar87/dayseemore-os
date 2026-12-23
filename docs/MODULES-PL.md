# Moduły i Store

[English](MODULES.md) · **Polski**

Moduł to ekran, który dodajesz w panelu: **Moduły**. Są dwa rodzaje:

* **wbudowane** (kalendarz, zadania, Gmail, Pomodoro, przypomnienia, kursy NBP, dzień roku, internet, powiadomienia): kod jest
  już w firmware, instalacja tylko go włącza;
* **ze Store**: pobiera się krótki opis, bez kodu. Nowe moduły pojawiają się bez aktualizacji firmware. Na urządzeniu mieści się ich **8**.

![Panel: Moduły](img/moduly.png)

Po instalacji ekran jest w rotacji i ma 6 s. Kolejność, czas i godziny ustawisz w panelu w **Ekrany**. Moduł, który nie ma nic
do powiedzenia (nie ma zorzy ani mrozu), sam znika. Odinstalowanie usuwa ekran; wbudowane funkcje zachowują ustawienia.
Po aktualizacji z wersji 0.9 wszystko, z czego korzystasz, zostaje zainstalowane.

Lista pochodzi z repozytorium **[dayseemore-store](https://github.com/matbar87/dayseemore-store)**. Pobiera ją przeglądarka, więc to ona potrzebuje
dostępu do internetu.

## Skąd są dane

| Rodzaj | Jak działa | Co wychodzi z domu |
|---|---|---|
| **gotowe dane** | Store co godzinę pyta publiczne źródło i przygotowuje małe pliki; urządzenie pobiera jeden z GitHuba | nic (zwykłe pobranie pliku) |
| **przepis** | urządzenie samo pyta źródło i liczy kartę | przybliżone położenie (ok. 1 km), tylko w modułach, które go potrzebują; przy urządzeniach domowych nic |
| **Google** | kartę robi Twój własny skrypt Google, ten sam co kalendarz | zależy od karty: panel podaje to w wierszu „Wysyła” |

Przy każdym module widać źródło, licencję i częstość odświeżania. Dozwolone są tylko dane, z których każdy może korzystać bez pytania o zgodę.
Połączenie modułu nie sprawdza certyfikatu serwera, bo ESP8266 nie ma na to dość pamięci. Dlatego moduły
tylko czytają publiczne dane i nigdy nie zawierają haseł ani kluczy.

### Karty Google

Panel składa skrypt z wybranych kart. Dodanie karty, która korzysta z nowej dla skryptu usługi (Gmail, Arkusze, Dysk…), wymaga
**ponownego wklejenia skryptu**; panel mówi, kiedy, i pokazuje kroki. Zmiana ustawień karty ani jej usunięcie tego nie wymagają.
Najpierw połącz konto Google: [CALENDAR-PL.md](CALENDAR-PL.md).

## Własny moduł

Panel → Moduły → **Własny moduł**: wklej opis w JSON i wybierz **Zapisz i pokaż**. Od razu widać kartę albo błąd.
**Wstaw przykład** daje mały moduł, który działa bez internetu.

```json
{
  "id": "wiatr",
  "name": "Wiatr",
  "every": 30,
  "url": "http://api.open-meteo.com/v1/forecast?latitude=$lat&longitude=$lon&hourly=wind_gusts_10m&forecast_days=1&timezone=auto",
  "filter": { "hourly": { "wind_gusts_10m": true } },
  "let": ["max(h, 24, d.hourly.wind_gusts_10m[i])"],
  "if": "A >= 50",
  "card": {
    "title": "Silny wiatr",
    "value": "=round(A)",
    "unit": "km/h",
    "text": "najmocniej o {imax(h, 24, d.hourly.wind_gusts_10m[i])}:00",
    "chart": "=list(0, 24, d.hourly.wind_gusts_10m[i])",
    "mark": "=h",
    "warn": 50
  }
}
```

| Pole | Znaczenie |
|---|---|
| `id` | krótka nazwa; zapisanie modułu z tym samym `id` zastępuje poprzedni |
| `name` | nazwa w panelu, tekst albo `{"pl": …, "en": …}` |
| `every` | co ile minut pobierać (1–1440); usługi w internecie pytaj najwyżej co 15 minut |
| `url` | `http://` albo `https://` (tylko serwery, które przyjmują TLS 1.2 z wymianą kluczy RSA); `$lat`, `$lon` = Twoje położenie zaokrąglone do 0,01°, `$day` = dziś (2026-12-23). Bez `url` karta liczy się z samego czasu |
| `filter` | które pola odpowiedzi zachować, w zapisie [ArduinoJson](https://arduinojson.org/v7/how-to/deserialize-a-very-large-document/). Przy długich odpowiedziach podaj go zawsze: urządzenie ma ok. 30 KB wolnej pamięci |
| `p` | własne stałe, dostępne jako `p.nazwa` |
| `let` | do 8 obliczeń; ich wyniki to `A`, `B` … `H` |
| `if` | karta pokazuje się tylko, gdy to prawda |
| `card` | `title`, `value`, `unit`, `text`, `chart`, `mark`, `warn`, `min`, jak we [własnych kartach](INTEGRATIONS-PL.md) |

Cały opis może mieć do 2000 bajtów. Po błędzie urządzenie próbuje znowu za 5 minut; poprzednia karta zostaje przez trzy okresy odświeżania.

### Teksty i liczby

* `"=…"` – całe pole to jedno wyrażenie; liczby dostają przecinek albo kropkę zależnie od języka;
* `"tekst {…} tekst"` – wyrażenia w klamrach; `{A|1}` = jedno miejsce po przecinku;
* każdy tekst może mieć dwie wersje: `{"pl": "…", "en": "…"}`.

### Wyrażenia

| Co | Jak |
|---|---|
| dane | `d` = odpowiedź, `p` = stałe, `A`…`H` = wyniki `let`; `d.lista[0].nazwa`, `d['dziwny klucz']` |
| czas i miejsce | `h` = godzina (0–23), `wd` = dzień tygodnia (0 = niedziela), `lat`, `lon` |
| działania | `+ - * / %`, `== != < <= > >=`, `&& \|\| !`, `a ? b : c`, `'tekst'` |
| funkcje | `round(x)` `floor(x)` `abs(x)` `len(lista)` `has(pole)` `min(a, b)` `max(a, b)` |
| pętle | `nazwa(od, do, wyrażenie)`, gdzie `i` idzie od `od` do `do` − 1 |

Pętle: `min` `max` `sum` `avg`; `imin` `imax` – gdzie jest najmniej albo najwięcej; `cnt` – ile razy wyrażenie jest prawdziwe;
`first` – pierwsze `i`, dla którego jest prawdziwe (−1 = nie ma); `run`, `runlen` – początek i długość najdłuższego ciągu;
`list` – słupki do `chart`.

## Pliki z gotowymi danymi

Bez `card` adres musi zwracać oś czasu. Dzięki temu urządzenie rzadko pobiera plik i samo zmienia kartę o właściwej porze:

```json
{ "until": 1798088400,
  "card": { "title": "Sklep", "value": "otwarty", "text": "do 21:00" },
  "at": [[1798056000, { "value": "zamknięty", "text": "" }], [1798070000, null]] }
```

Czas to sekundy uniksowe. Krok zmienia tylko podane pola; `null` ukrywa kartę do następnego kroku. Po `until` karta znika.
Plik powinien mieć mniej niż 4 KB.

## Podzielenie się modułem

Opisz pomysł albo przyślij gotowy moduł w [repozytorium Store](https://github.com/matbar87/dayseemore-store/blob/main/CONTRIBUTING-PL.md).
Test uruchamia się sam, a właściciel zatwierdza każdy moduł ręcznie.

## Dla programów

| Zapytanie | Wynik |
|---|---|
| `GET /api/modules` | 8 miejsc: `null` albo `{"def", "on", "in", "error", "title", "value", "unit", "text"}`; `on` = karta ma co pokazać, `in` = sekundy do odświeżenia |
| `POST /api/modules` `i=0…7`, `def=<JSON>` | zapisuje moduł; puste `def` go usuwa |
| `POST /api/modules` `i=0…7` | odświeża teraz |

Moduł na miejscu `i` ma ekran o numerze 16 + `i` (`/api/screen`, ustawienia `s16_…`–`s23_…`).
