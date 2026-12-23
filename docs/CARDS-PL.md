# Gotowe własne karty

[English](CARDS.md) · **Polski**

Karty na ekran „Własne karty”: dane z Twojego konta Google i z otwartych serwisów, bez kluczy. Potrzebny jest skrypt
kalendarza z [CALENDAR-PL.md](CALENDAR-PL.md), połączony już z urządzeniem.

Te same karty zainstalujesz bez kodu: panel → **Moduły** ([MODULES-PL.md](MODULES-PL.md)). Ustawienia wpisujesz w formularzu, a każda karta ma
własny ekran. Pliki z tej strony są dla osób, które chcą zmieniać kod albo pokazywać wiele kart na jednym ekranie.

Są dwa osobne zestawy, wybierz jeden:

* **polski**: pliki `karty….gs`, opisane na tej stronie,
* **angielski, dla dowolnego kraju**: pliki `cards….gs`, opisane w [CARDS.md](CARDS.md) (m.in. święta w ponad 100 krajach, kursy walut, trzęsienia ziemi).

![Wywóz śmieci, paczki, ostrzeżenie, cena prądu, pranie, budżet, urodziny, oszczędzanie prądu, spotkania, rzeka, nawyk, odjazdy](img/karty.png)

## Karty

Karta jest na ekranie tylko wtedy, gdy ma coś do pokazania. Wpisz ich dowolnie dużo, zaczynając od najważniejszej:
urządzenie dostaje 6 pierwszych, które nie są ukryte.

**[examples/karty.gs](../examples/karty.gs)**: główny plik, zawsze potrzebny.

| Nazwa | Co pokazuje | Kiedy jej nie ma | Źródło |
|---|---|---|---|
| `smieci` | wywóz dziś (do 10:00) albo jutro | brak wywozu | wydarzenia w kalendarzu ze słowami takimi jak „odpady” |
| `urodziny` | najbliższe urodziny | brak w ciągu 14 dni | Kalendarz i Kontakty Google |
| `odliczanie` | ile dni do wydarzenia | brak wydarzenia z `#odlicz` w tytule albo opisie | Kalendarz Google |
| `tydzien` | godziny spotkań w tym tygodniu, dzień po dniu | brak spotkań | kalendarze wybrane w panelu |
| `odjazdy` | najbliższy autobus, tramwaj lub pociąg między dwoma adresami | poza ustawionymi godzinami | Mapy Google |
| `prad` | cena giełdowa w tej godzinie, najtańsze 2 godziny; bez podatków i opłat | brak cen na dziś | Bundesnetzagentur \| SMARD.de |
| `oszczedzaj` | godziny, w których prąd na giełdzie jest dziś wyraźnie droższy albo tańszy niż średnio | zwykły dzień | Bundesnetzagentur \| SMARD.de |
| `ostrzezenia` | ostrzeżenie meteorologiczne dla powiatu | brak ostrzeżeń | IMGW-PIB |
| `szyby` | czy rano trzeba skrobać szyby | rano powyżej 5 °C | DWD przez Bright Sky |
| `pranie` | w jakich godzinach pranie wyschnie na dworze | – | DWD przez Bright Sky |
| `rzeka` | stan wody na wybranym wodowskazie i zmiana w ciągu doby | brak świeżego pomiaru | IMGW-PIB |
| `sklepy` | czy sklepy są otwarte w najbliższą niedzielę i kiedy jest święto | – | liczone z ustawy, bez internetu |
| `zorza` | szansa na zorzę w ciągu doby | Kp poniżej 5 | NOAA SWPC |
| `rower` | wolne rowery na najbliższej stacji Nextbike | brak stacji w promieniu 5 km, przerwa zimowa | nextbike |
| `pylki` | najsilniej pylący gatunek | poza sezonem | Open-Meteo |

**Dodatki**: weź tylko te, których chcesz. Przy każdym oprócz imienin Google zapyta o dostęp do kolejnej usługi.

| Plik | Karty | Co przygotować |
|---|---|---|
| [karty-imieniny.gs](../examples/karty-imieniny.gs) | `imieniny`: kto obchodzi dziś i jutro | nic; działa bez internetu |
| [karty-gmail.gs](../examples/karty-gmail.gs) | `paczki`: do odbioru albo dziś u kuriera; `rachunki`: najbliższy termin płatności | do `rachunki`: etykieta **Rachunki** w Gmailu; po zapłaceniu zdejmij ją z maila |
| [karty-arkusz.gs](../examples/karty-arkusz.gs) | `budzet`, `nawyk`, `waga`, `akcje` | uruchom raz **przygotujArkusz**; w dzienniku będzie adres nowego arkusza |
| [karty-dysk.gs](../examples/karty-dysk.gs) | `dysk`: konto Google zajęte w ponad 80% | w edytorze: **Usługi + → Google Drive API → Dodaj** |
| [karty-youtube.gs](../examples/karty-youtube.gs) | `youtube`: subskrypcje i dzienne wyświetlenia kanału | w edytorze: **Usługi + → YouTube Data API v3 → Dodaj** |

## Instalacja

1. Otwórz projekt kalendarza na [script.google.com](https://script.google.com). Jeśli skrypt kalendarza pochodzi z panelu starszego
   niż 0.8.3, najpierw wklej aktualny (panel → **Ustawienia → Konto Google**).
2. **Pliki + → Skrypt**, nazwa `Karty`. Usuń to, co tam jest, i wklej całą zawartość [karty.gs](../examples/karty.gs)
   (na GitHubie: przycisk **Copy raw file**). Jeśli masz już własną funkcję `cards()`, usuń ją: może być tylko jedna.
3. Dodatki wklej tak samo, każdy jako osobny plik, i zrób to, co podaje tabela wyżej.
4. Na górze pliku `Karty` uzupełnij część **USTAW U SIEBIE**: listę kart (`WYBRANE_KARTY`), współrzędne i kod powiatu, czyli
   4 pierwsze cyfry TERYT ([wyszukiwarka GUS](https://eteryt.stat.gov.pl)). Niepotrzebne karty usuń z listy.
   Ustawienia dodatków są na górze ich plików.
5. Wybierz funkcję **authorize**, kliknij **Uruchom** i zezwól na dostęp. W dzienniku zobaczysz gotowe karty,
   te czekające w kolejce i błędy.
6. **Wdróż → Zarządzaj wdrożeniami → Edytuj → Wersja: Nowa wersja → Wdróż**. Powtórz ten krok po każdej zmianie w skrypcie.
7. W panelu urządzenia: **Własne karty → Pobieraj karty ze skryptu Google**, co 15 minut (co 5 przy `odjazdy` i `rower`).

Jak długo widać kartę: panel → **Ekrany → Własne karty → Czas (s)**. Czas jest wspólny dla wszystkich kart.

## Dopisywanie danych do arkusza

Na telefonie najwygodniej przez formularz: w arkuszu wybierz **Narzędzia → Utwórz nowy formularz**, dodaj pytania i umieść
skrót do niego na ekranie głównym. Odpowiedzi trafiają do nowej zakładki z datą w pierwszej kolumnie. Wpisz jej nazwę
w `karty-arkusz.gs` (`zakladka: '…'`) i zachowaj kolejność dalszych kolumn podaną w komentarzach.

## Warto wiedzieć

* **Prywatność**: skrypt działa na Twoim koncie Google, a wynik trafia tylko do Twojego urządzenia. Serwisy pogody i pyłków
  dostają współrzędne z ustawień, więc możesz je podać w przybliżeniu. Kody odbioru z maili nigdy nie trafiają na ekran.
* Google opisuje uprawnienia szeroko („czytanie, tworzenie, wysyłanie…”), bo węższych dla skryptów nie ma. Karty tylko
  czytają; wyjątki to `przygotujArkusz`, które tworzy jeden arkusz, i krótka historia w pamięci samego skryptu.
* `paczki` i `rachunki` szukają typowych zwrotów w mailach. Firmy je zmieniają, więc może być potrzebne dopisanie kuriera
  albo słów na górze pliku.
* `prad` to cena hurtowa bez opłat i podatków. Ma znaczenie przy taryfie dynamicznej i fotowoltaice, nie przy zwykłej G11.
* `szyby` i `pranie` to proste reguły liczone z prognozy, a nie gwarancja.
* `ostrzezenia` i `rzeka` nie zastępują alertów RCB ani komunikatów służb.
* `rzeka`: nazwy wodowskazów są na [hydro.imgw.pl](https://hydro.imgw.pl). Gdy nazwa się nie zgadza, dziennik podaje 5 najbliższych.
  Wykres pojawia się po kilku godzinach, bo skrypt sam zbiera historię.
* `imieniny`: kalendarze imienin różnią się między sobą, więc czyjegoś dnia może brakować. Listę możesz poprawić w pliku.
* `odjazdy` zależą od tego, czy Mapy Google mają rozkłady Twojego miasta.
* `rower`: systemy Nextbike i ich nazwy (`nextbike_…`) są w [spisie GBFS](https://github.com/MobilityData/gbfs/blob/master/systems.csv).
* `pylki`: darmowy limit Open-Meteo liczy się na adres IP, a adresy serwerów Google są wspólne, więc ta karta może czasem zniknąć.
* Gdy serwis nie odpowiada, przez chwilę widać poprzednią kartę, potem ona znika. Pozostałe działają dalej.

## Własna karta

Własne karty wpisz w kolejnym pliku. Pamięć podręczna i kolejka działają tak samo jak przy gotowych:

```js
const MOJE_KARTY = {
  probna: {
    minuty: 60,                                               // jak długo wynik jest ważny, do 60
    adresy: t => ['https://api.example.com/dane.json'],       // niekonieczne; odpowiedź musi być w JSON
    rob: ([dane], t) => dane.ile ? { title: 'Przykład', value: dane.ile, unit: 'szt.', text: 'opis' } : null
  }
};
```

Potem dopisz `'probna'` do `WYBRANE_KARTY`. Wszystkie pola karty: [INTEGRATIONS-PL.md](INTEGRATIONS-PL.md).
Testy obu zestawów na atrapach usług Google: `node tools/test_cards/test.js`.

## Źródła i licencje

Źródłem pochodzenia danych jest Instytut Meteorologii i Gospodarki Wodnej – Państwowy Instytut Badawczy.
Dane Instytutu Meteorologii i Gospodarki Wodnej – Państwowego Instytutu Badawczego zostały przetworzone.
Regulamin IMGW-PIB pozwala bezpłatnie używać danych do celów prywatnych.

Lista imienin: pakiet npm [imieniny](https://www.npmjs.com/package/imieniny) (MIT), skrócona i poprawiona ·
ceny prądu: Bundesnetzagentur \| SMARD.de przez [Energy-Charts](https://energy-charts.info) (CC BY 4.0, dane przetworzone), kurs EBC przez [Frankfurter](https://frankfurter.dev) · Deutscher Wetterdienst przez [Bright Sky](https://brightsky.dev) (CC BY 4.0, dane przetworzone) ·
[NOAA SWPC](https://www.swpc.noaa.gov) (domena publiczna) · nextbike (CC0) ·
[Open-Meteo](https://open-meteo.com) (CC BY 4.0, tylko do użytku niekomercyjnego, dane przetworzone).
