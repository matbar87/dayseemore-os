# Dayseemore Store

*[English version](README.md)*

Moduły do [Dayseemore OS](https://github.com/matbar87/dayseemore-os), otwartego firmware do GeekMagic SmallTV Ultra.
Instaluje się je w panelu urządzenia: **Moduły**. Nowy moduł pojawia się tam bez aktualizacji firmware.

![Karty: cena prądu, zorza, kurs waluty, pyłki](preview.png)

## Jak to działa

| Rodzaj | Skąd są dane | Przykłady |
|---|---|---|
| **gotowe dane** | to repozytorium pyta publiczne źródło, przygotowuje krótkie pliki i odkłada je w gałęzi [`data`](../../tree/data); urządzenie pobiera jeden plik | cena prądu, zorza, święta, kursy walut |
| **przepis** | urządzenie samo pyta źródło i liczy kartę | szyby rano, pranie, pyłki, gniazdka Shelly i Tasmota |
| **Google** | własny skrypt Google użytkownika; panel składa go z wybranych kart | wywóz śmieci, paczki, rachunki, budżet, ostrzeżenia pogodowe |

* Urządzenie niczego tu nie wysyła: tylko pobiera pliki, tak jak przeglądarka. GitHub to jedynie miejsce, w którym leżą pliki.
* Przepisy zależne od miejsca wysyłają do serwisu pogodowego współrzędne zaokrąglone do ok. 1 km.
* Karty Google działają na koncie Google użytkownika. Maile, kalendarze i arkusze nigdy tu nie trafiają.
* Tylko dane, których każdy może użyć bez pytania o zgodę. Każdy moduł podaje źródło i licencję. Gdy źródło się zamknie
  albo zmieni licencję, moduł sam znika z katalogu.

## Co jest w repozytorium

```
modules/      jeden plik na moduł: nazwy, opis, źródło, ustawienia, definicja
feeds/        gotowe dane: jak je przygotować (JavaScript, bez zależności)
google.gs     karty, które potrzebują Google
img/          podglądy narysowane kodem urządzenia
test/         testy na prawdziwym silniku ekranu i na atrapach usług Google
build.js      robi katalog i dane: node build.js <poprzednie> <wynik>
```

Zadanie [`data`](.github/workflows/data.yml) działa co godzinę. Format definicji opisuje
[docs/MODULES-PL.md](https://github.com/matbar87/dayseemore-os/blob/main/docs/MODULES-PL.md).

## Własny moduł

* **Masz pomysł?** [Opisz go](../../issues/new?template=module.yml), nie trzeba umieć programować.
* **Masz gotowy?** Zobacz [CONTRIBUTING-PL.md](CONTRIBUTING-PL.md). Moduł można najpierw wypróbować na swoim urządzeniu: panel → Moduły → Własny moduł.

## Źródła i licencje

Kod jest na [licencji MIT](LICENSE). Dane należą do ich źródeł:

* ceny prądu: Bundesnetzagentur | SMARD.de przez [Energy-Charts](https://energy-charts.info/), [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/); uśrednione co godzinę i przeliczone na lokalną walutę;
* kursy walut: Europejski Bank Centralny, przez [Frankfurter](https://frankfurter.dev/);
* prognoza indeksu Kp: [NOAA SWPC](https://www.swpc.noaa.gov/), domena publiczna;
* święta: [Nager.Date](https://date.nager.at/), MIT;
* imieniny: pakiet npm [imieniny](https://www.npmjs.com/package/imieniny), MIT.

Te źródła urządzenie albo skrypt użytkownika pyta bezpośrednio: [Open-Meteo](https://open-meteo.com/) i CAMS (CC BY 4.0), IMGW-PIB (dane przetworzone),
Deutscher Wetterdienst przez [Bright Sky](https://brightsky.dev/) (CC BY 4.0), US National Weather Service, USGS i dane GBFS operatorów rowerów.

Projekt nie jest związany z GeekMagic ani z autorami danych.
