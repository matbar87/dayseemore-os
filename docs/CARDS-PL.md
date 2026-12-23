# Gotowe własne karty z otwartych danych

[English](CARDS.md) · **Polski**

Plik [examples/karty.gs](../examples/karty.gs) zawiera 8 kart. Nie wymagają kluczy ani kont poza kontem Google,
które masz już połączone z kalendarzem ([CALENDAR-PL.md](CALENDAR-PL.md)).

![Karty: prąd, ostrzeżenie, szyby, pranie, sklepy, zorza, rowery, pyłki](img/karty.png)

| Nazwa | Co pokazuje | Kiedy jej nie ma | Źródło |
|---|---|---|---|
| `prad` | cena rynkowa (RCE) w tej godzinie, wykres doby, najtańsze 2 godziny | – | PSE S.A. |
| `ostrzezenia` | ostrzeżenie meteorologiczne dla powiatu | brak ostrzeżeń | IMGW-PIB |
| `szyby` | czy rano trzeba skrobać szyby | rano powyżej 5 °C | DWD przez Bright Sky, CC BY 4.0 |
| `pranie` | w jakich godzinach pranie wyschnie na dworze (od 17:00: jutro) | – | DWD przez Bright Sky, CC BY 4.0 |
| `sklepy` | czy sklepy są otwarte w najbliższą niedzielę i kiedy jest święto | – | liczone z ustawy, bez internetu |
| `zorza` | szansa na zorzę w ciągu doby | Kp poniżej 5 | NOAA SWPC, domena publiczna |
| `rower` | wolne rowery na najbliższej stacji Nextbike | brak stacji w promieniu 5 km, przerwa zimowa | nextbike GBFS, CC0 |
| `pylki` | najsilniej pylący gatunek | poza sezonem | Open-Meteo, CC BY 4.0, tylko niekomercyjnie |

## Instalacja

1. Otwórz projekt kalendarza na [script.google.com](https://script.google.com).
2. **Pliki + → Skrypt**, nazwa `Karty`. Wklej całą zawartość `karty.gs`. Jeśli masz już własną funkcję `karty()`, usuń ją: może być tylko jedna.
3. Na górze pliku ustaw wybrane karty (najwyżej 6), współrzędne i kod powiatu. Kod to 4 pierwsze cyfry TERYT ([wyszukiwarka GUS](https://eteryt.stat.gov.pl)).
4. Wybierz funkcję **autoryzuj**, kliknij **Uruchom** i zgódź się na „połączenie z usługą zewnętrzną”. W dzienniku zobaczysz gotowe karty.
5. **Wdróż → Zarządzaj wdrożeniami → Edytuj → Wersja: Nowa wersja → Wdróż**.
6. W panelu urządzenia: **Własne karty → Pobieraj karty ze skryptu Google**, odświeżanie co 15 min.

## Warto wiedzieć

* `prad` to cena hurtowa bez opłat i podatków. Ma znaczenie przy taryfie dynamicznej i fotowoltaice, nie przy zwykłej G11.
* `szyby` i `pranie` to proste reguły liczone z prognozy (temperatura, wilgotność, opady, zachmurzenie), a nie gwarancja.
* `ostrzezenia` odświeżają się co kilkanaście minut. Nie zastępują alertów RCB ani komunikatów służb.
* `pylki`: darmowy limit Open-Meteo liczy się na adres IP, a adresy serwerów Google są wspólne, więc ta karta może czasem zniknąć.
* Gdy serwis nie odpowiada, przez chwilę widać poprzednią kartę, potem ona znika. Pozostałe działają dalej.
* `rower`: systemy Nextbike i ich nazwy (`nextbike_…`) są w [spisie GBFS](https://github.com/MobilityData/gbfs/blob/master/systems.csv).

Źródłem pochodzenia danych jest Instytut Meteorologii i Gospodarki Wodnej – Państwowy Instytut Badawczy.
Dane Instytutu Meteorologii i Gospodarki Wodnej – Państwowego Instytutu Badawczego zostały przetworzone.
Dane DWD i Open-Meteo również zostały przetworzone. Regulamin IMGW-PIB pozwala bezpłatnie używać danych do celów prywatnych.
