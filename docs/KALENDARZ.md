# Kalendarz, Gmail i Google Tasks w Dayseemore OS – instrukcja

Ekran **Kalendarz** pokazuje bieżące albo najbliższe dzisiejsze wydarzenie i kilka kolejnych,
z kalendarzy, które wybierzesz. Do Google łączy się mały skrypt **Google Apps Script**, który
uruchamiasz na **swoim** koncie Google (bez opłat, bez serwera, bez dawania urządzeniu hasła do konta).

```
SmallTV ──HTTPS + token──▶ Twój skrypt Apps Script (script.google.com) ──▶ Kalendarz Google
          ◀── tylko dzisiejsze wydarzenia (tytuł, godziny, kolor) ──
```

## Dlaczego skrypt, a nie „zaloguj przez Google”?

Logowanie dla urządzeń bez klawiatury (OAuth „device flow”) **nie pozwala** na dostęp do Kalendarza.
Skrypt Apps Script działa jako Ty, ma dostęp do Twoich kalendarzy, a urządzeniu udostępnia
tylko to, co jest w kodzie: dzisiejsze wydarzenia. Kod jest krótki – możesz go przeczytać
(`web/calendar_apps_script.gs`).

## Co skrypt potrafi

| Zapytanie (z urządzenia/panelu) | Co robi |
|---|---|
| `…/exec?token=…&from=…&to=…` | zwraca wydarzenia z zakresu doby, które jeszcze trwają (max 8; bez odrzuconych zaproszeń) |
| `…/exec?token=…&list=1` | lista Twoich kalendarzy (nazwa, kolor, czy wybrany) – do wyboru w panelu |
| `…/exec?token=…&select=id1,id2` | zapamiętuje wybrane kalendarze (we właściwościach skryptu) |
| `…&mail=1` (gdy włączony Gmail) | dokłada liczbę nieprzeczytanych w Odebranych oraz nadawcę i temat 3 najnowszych |
| `…&tasks=1` (gdy włączone zadania) | dokłada zadania Google Tasks: na dziś, zaległe (max 5 tytułów), liczbę otwartych i najbliższy termin |

Panel wstawia do skryptu tylko te części, które są włączone (Gmail, zadania) – bez nich Google nie prosi
o dostęp do poczty ani zadań.

**Zadania (Google Tasks)** wymagają włączenia usługi zaawansowanej: w edytorze Apps Script po lewej
**Usługi +** → **Google Tasks API** → **Dodaj**. Potem wdróż nową wersję (poniżej). Termin zadania
w Google Tasks to sam dzień, więc „na dziś” i „zaległe” liczą się według strefy czasowej projektu skryptu
(Ustawienia projektu → Strefa czasowa).

Bez poprawnego tokenu skrypt odpowiada tylko `{"error":"zły token"}`.

## Krok po kroku

1. **Otwórz panel urządzenia** → zakładka **Kalendarz**. Panel wylosował już **token** – zostaw go
   albo kliknij „Losuj nowy”.
2. Kliknij **Kopiuj skrypt** (skrypt ma już wpisany ten token).
3. Wejdź na **https://script.new** (albo script.google.com → *Nowy projekt*), zaloguj się kontem,
   którego kalendarz chcesz pokazywać. Nazwij projekt, np. „SmallTV kalendarz”.
4. Usuń przykładową funkcję `myFunction` i **wklej skrypt**. Zapisz (Ctrl+S / ikona dyskietki).
5. **Wdróż → Nowe wdrożenie** → przy „Wybierz typ” kliknij koło zębate → **Aplikacja internetowa**:
   * Opis: dowolny,
   * **Wykonaj jako: Ja** (Twoje konto – dzięki temu skrypt widzi Twoje kalendarze),
   * **Kto ma dostęp: Każdy** (urządzenie nie loguje się do Google; chroni je token),
   * **Wdróż**.
6. Google poprosi o **autoryzację dostępu do kalendarza**. Pojawi się ostrzeżenie „Google nie zweryfikował
   tej aplikacji” – to normalne dla własnych skryptów: *Zaawansowane → Przejdź do SmallTV kalendarz
   (niebezpieczne) → Zezwól*. Skrypt prosi tylko o dostęp do kalendarzy.
7. Skopiuj **URL aplikacji internetowej** – wygląda tak:
   `https://script.google.com/macros/s/AKfycb…długi-identyfikator…/exec`
   (ważne: końcówka **/exec**, nie /dev).
8. W panelu wklej go w pole **URL aplikacji internetowej**, kliknij **Zapisz i połącz**.
9. Sekcja **3. Kalendarze** → **Pobierz listę kalendarzy** → zaznacz właściwe → **Zapisz wybór**.
   Bez wyboru używany jest kalendarz główny.
10. Zakładka **Ekrany**: włącz „Kalendarz” w rotacji albo przełącz na niego od razu.

Sprawdzenie w przeglądarce (zamiast `TOKEN` wpisz swój token):
`https://script.google.com/macros/s/…/exec?token=TOKEN&list=1` – powinna pokazać się lista kalendarzy w JSON.

## Zmiany i utrzymanie

* **Zmiana kodu lub tokenu**: wklej nową wersję, zapisz, potem **Wdróż → Zarządzaj wdrożeniami → ołówek →
  Wersja: Nowa wersja → Wdróż**. Adres `/exec` zostaje ten sam. (Samo zapisanie kodu nie zmienia
  działającego wdrożenia!)
* **Odcięcie dostępu**: Wdróż → Zarządzaj wdrożeniami → Archiwizuj, albo usuń projekt. Uprawnienia
  możesz też odebrać na https://myaccount.google.com/permissions.
* **Limity Google** (konto prywatne): kilkadziesiąt tysięcy wywołań dziennie – odświeżanie co 10 minut
  to ok. 150 wywołań na dobę.
* **Strefa czasowa**: urządzenie wysyła granice swojej doby (`from`/`to`), więc „dziś” liczy się wg strefy
  ustawionej w panelu (zakładka Zegar), niezależnie od strefy projektu Apps Script.

## Prywatność i bezpieczeństwo

* Każdy, kto zna **adres /exec i token**, może odczytać dzisiejsze wydarzenia z wybranych kalendarzy
  (tytuł, godziny, kolor). Nic więcej – skrypt nie zapisuje niczego w kalendarzu i nie zwraca opisów,
  miejsc ani uczestników. Traktuj token jak hasło.
* Token jest zapisany w urządzeniu i widoczny w panelu – jeśli inni domownicy nie powinni go znać,
  ustaw **hasło panelu** (Urządzenie → Hasło panelu).
* Urządzenie łączy się przez HTTPS i **sprawdza certyfikat** Google (Google Trust Services: GTS Root R1/R4,
  ważne do 2036 r.). Gdyby Google zmienił urząd certyfikacji, kalendarz pokaże błąd TLS – pomoże
  aktualizacja firmware.

## Gdy coś nie działa

| Komunikat | Co zrobić |
|---|---|
| `skrypt: zły token` | token w panelu ≠ token w skrypcie; wklej skrypt ponownie i wdróż **nową wersję** |
| `HTTP 401/403` | wdrożenie ma dostęp inny niż „Każdy” albo nie zostało autoryzowane |
| `odpowiedź nie jest JSON-em` | adres nie kończy się na `/exec` albo wdrożenie zostało zarchiwizowane |
| `… / TLS: …` | problem z połączeniem szyfrowanym (czas urządzenia? certyfikat?) – sprawdź zegar w panelu |
| `za mało pamięci` | chwilowy brak RAM (szyfrowanie potrzebuje ~25 KB); urządzenie ponowi próbę za 2 minuty |
| `brak synchronizacji czasu` | urządzenie nie ma jeszcze czasu z internetu – bez niego nie da się sprawdzić certyfikatu |
