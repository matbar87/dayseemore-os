# Zasady pracy w tym repozytorium

* Firmware buduje się (GitHub Actions) **tylko** po pushu na `main`, tagu `v*` albo ręcznym uruchomieniu.
  Push na gałęzie robocze niczego nie buduje.
* Merge/push na `main` (a więc build i wydanie `v<FW_VERSION>`) **dopiero po wyraźnym potwierdzeniu
  właściciela**. Bez potwierdzenia zmiany zostają na gałęzi roboczej.
* Bezpieczeństwo urządzenia przede wszystkim: każdy obraz musi przejść `tools/check_image.py`
  z wynikiem „BEZPIECZNY”, surowy obraz ≤ 671 744 B (zachowana droga powrotu do oryginału).
* Aktualizacja firmware na urządzeniu jest dwuetapowa: przywróć oryginał, potem wgraj `.bin.gz`
  przez `/update` oryginału.
