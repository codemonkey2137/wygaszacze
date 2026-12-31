# Łaciaty Zegar

Natywny wygaszacz Windows `.scr`: spokojna, animowana krowia skóra i zegar HH:MM:SS zbudowany z odwróconych łat.

## Wygląd

- kremowa skóra z organicznymi czarnymi, brązowymi lub rudymi łatami,
- cyfry są wektorowym kształtem wypełnianym osobnym wzorem krowich łat,
- delikatny ruch i „oddychanie” plam; bez migotania,
- każdy monitor dostaje własny wycentrowany zegar,
- tryb nocny odwraca umaszczenie,
- render jest buforowany i może pracować w 2560×1440, 1600×900 lub 960×540 niezależnie od rozdzielczości ekranu.

## Parametry SCR

- `/s` — pełny wygaszacz,
- `/c` — ustawienia,
- `/p HWND` — podgląd w panelu Windows.

Bez argumentu plik zachowuje się jak `/s`.

## Ustawienia

Zapisywane są tylko pod `HKCU\Software\LaciatyZegar`; program nie wymaga uprawnień administratora do działania.

- umaszczenie: czarno-białe, brązowo-białe, rudo-białe, nocne,
- jakość renderowania,
- sekundy,
- format 24 h,
- ruch łat,
- tryb spokojny.

## Budowanie

Wymagany Windows 10/11, Visual Studio 2022 z Desktop development with C++ i CMake 3.24+.

```powershell
powershell -ExecutionPolicy Bypass -File scripts\build.ps1
```

Wynik: `out\LaciatyZegar.scr` i `out\SHA256SUMS.txt`.

## Instalacja

```powershell
powershell -ExecutionPolicy Bypass -File scripts\install.ps1
```

Albo prawy klik na `LaciatyZegar.scr` → **Zainstaluj**.

## Odinstalowanie

```powershell
powershell -ExecutionPolicy Bypass -File scripts\uninstall.ps1
```

## Bezpieczeństwo

`.scr` jest normalnym programem wykonywalnym Windows. Niepodpisany plik może wywołać SmartScreen; pobieraj go wyłącznie z wydania repozytorium i porównuj SHA-256.

## Licencja

MIT.


## Ciekła materia — nowy tryb eksperymentalny

[Uruchom samodzielny port HTML](web/liquid.html). Klasyczny tryb skóry pozostaje w `web/index.html`.

Trzy pola fazowe (krem, czarny pigment, tło) ewoluują według zdyskretyzowanego zachowawczego równania Cahn–Hilliarda na siatce 144×90. Przepływy na ścianach mają przeciwne znaki, a ogranicznik nie pozwala zużyć więcej niż 24,9% lokalnej fazy na ścianę. Krok 0,045 < konserwatywne ograniczenie 0,07716. Maska zegara jest potencjałem chemicznym, nie warstwą tekstową renderowaną na wierzchu. Optyka wykorzystuje pochodne wysokości i odbicia. Test lokalnego Chromium: 490 kroków, dryf maks. 0,000002807%, błąd sumy faz 0,000007835, brak błędów JS i NaN. Drobne wartości ujemne na poziomie FP32. Nie jest to pełna hydrodynamika ani port tej funkcji do natywnego SCR; nie ma gwarancji czasu przeformowania cyfr. Zastosowano umowną studnię utrzymującą kształt i przybliżone oświetlenie. GIF generuje workflow real-previews z faktycznego kodu.
