# Zasady pracy w tym repozytorium

* Firmware buduje się (GitHub Actions) **tylko** po pushu na `main`, tagu `v*` albo ręcznym uruchomieniu.
  Push na gałęzie robocze niczego nie buduje.
* Merge/push na `main` (a więc build i wydanie `v<FW_VERSION>`) **dopiero po wyraźnym potwierdzeniu
  właściciela**. Bez potwierdzenia zmiany zostają na gałęzi roboczej.
* Bezpieczeństwo urządzenia przede wszystkim: każdy obraz musi przejść `tools/check_image.py`
  z wynikiem „BEZPIECZNY”, surowy obraz ≤ 671 744 B (zachowana droga powrotu do oryginału).
* Aktualizacja firmware na urządzeniu jest dwuetapowa: przywróć oryginał, potem wgraj `.bin.gz`
  przez `/update` oryginału.
* Bootloader (`bootloader/boot.bin`) i układ zadania (`firmware/geekmagic_custom/boot_job.h`) są zamrożone: raz wgrany zostaje na
  urządzeniach na zawsze, więc nowy firmware musi być z nim zgodny. `bootloader/build.sh --write` tylko z kompletem testów
  `tools/test_boot/run.sh` (małe obrazy i prawdziwe pliki w obie strony).
* Przed merge na `main`: `./build.sh`, potem `tools/update_release.sh` i commit katalogu `release/`
  (aktualny `.bin.gz`). CI ostrzega, gdy plik nie zgadza się z buildem.
* Repozytorium jest publiczne (MIT): **nigdy** nie commituj firmware GeekMagic (`release/stock/` jest w .gitignore;
  pobiera go `tools/get_stock.sh`) ani danych osobistych (tokeny, adresy, SSID, e-mail).
* Dokumentacja i README po angielsku; polskie wersje w plikach z dopiskiem `-PL` – zmieniaj obie.
