# Jak dodać moduł

*[English version](CONTRIBUTING.md)*

## 1. Czy tych danych można użyć?

Tylko dane, których **każdy może użyć bez pytania o zgodę**: otwarta licencja (CC0, CC BY, domena publiczna) albo regulamin, który wyraźnie na to pozwala.
Bez kluczy, bez kont, bez czytania zwykłych stron WWW. Gdy zasady są niejasne, moduł nie zostanie przyjęty. Źródło podaj tak, jak wymaga jego licencja.

## 2. Wybierz rodzaj

* **Przepis** – najlepszy na początek: jeden plik JSON, bez programowania. Urządzenie pyta źródło przez `http` (Open-Meteo albo sprzęt w domu) lub `https` i liczy kartę krótkimi wyrażeniami.
* **Gotowe dane** (`feeds/<nazwa>.js`) – gdy odpowiedź jest długa, taka sama dla wszystkich albo serwer nie działa z urządzeniem.
* **Google** (`google.gs`) – gdy karta potrzebuje kalendarza, poczty albo arkusza użytkownika.

Format, wszystkie pola i wyrażenia: [docs/MODULES-PL.md](https://github.com/matbar87/dayseemore-os/blob/main/docs/MODULES-PL.md).

## 3. Wypróbuj na swoim urządzeniu

Panel → **Moduły** → **Własny moduł**: wklej zawartość swojego pliku z `modules/` i wybierz **Zapisz i pokaż**. Od razu widać kartę albo błąd.

## 4. Pliki

1. `modules/<id>.json` – zacznij od kopii podobnego modułu. `id`: od 2 do 15 znaków `a-z 0-9 -`. Gdy później coś zmienisz, zwiększ `v`: urządzenia zaproponują wtedy aktualizację.
2. `test/cases/<id>.json` – czas, przykładowa odpowiedź źródła i oczekiwana karta. Pierwszy przypadek w obu językach; dodaj też taki, w którym nie ma czego pokazać (`null`).
3. Testy (Node 22, g++ i kopia dayseemore-os z ArduinoJson, zobacz [`check.yml`](.github/workflows/check.yml)):

```
export DAYSEEMORE=../dayseemore-os
node test/recipes.js       # definicje i przepisy
node test/feeds.js         # gotowe dane
node test/google.js        # karty Google
```

Możesz też po prostu otworzyć pull request: GitHub uruchomi testy i pokaże wynik, razem z obrazkiem karty w **previews**.

## 5. Pull request

Jeden moduł na zgłoszenie. Właściciel sprawdza źródło, licencję i teksty i zatwierdza ręcznie; nic nie trafia do katalogu samo.
Kod działający na koncie Google użytkownika albo w zadaniach tego repozytorium jest czytany wiersz po wierszu, więc niech będzie krótki.

Dobra karta: jedna duża wartość, tytuł do 20 znaków, jeden wiersz opisu. Znika, gdy nie ma nic do powiedzenia.
