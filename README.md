| Łaciaty Zegar 1.0.0 | natywny GDI+ — krowie łaty | [LaciatyZegar.scr](https://github.com/codemonkey2137/wygaszacze/releases/download/laciaty-v1.0.0/LaciatyZegar.scr) |\n# Kolekcja wygaszaczy ekranu

Eksperymentalne wygaszacze Windows (.scr) oraz ich niezależne podglądy przeglądarkowe. Repozytorium pozostaje prywatne.


## Zestawienie wygaszaczy

| Nazwa | Miniatura / podgląd | Bezpośrednie pobranie |
|---|---|---|
| MateriumClock 1.0.2 | <img src="MateriumClock/docs/previews/ferrofluid.gif" width="160" alt="MateriumClock CPU preview"> | [MateriumClock.scr](https://github.com/codemonkey2137/wygaszacze/releases/latest/download/MateriumClock.scr) |
| Ignis Horologium 0.3 | podgląd: `ignis/preview.html` | [IgnisHorologium.scr](https://github.com/codemonkey2137/wygaszacze/releases/download/ignis-v0.3-310ff8df/IgnisHorologium.scr) |
| Cosmic Lava 0.1 | <img src="CosmicLava/preview/cosmic_lava.gif" width="160" alt="Cosmic Lava CPU preview"> | [CosmicLava.scr](https://github.com/codemonkey2137/wygaszacze/releases/download/cosmic-lava-v0.1/CosmicLava.scr) |
| Chronolej XIX | podgląd: `Chronolej/index.html` | brak zweryfikowanego assetu SCR w Releases |
| LiquidClock 1.5 | podgląd: `LiquidClock/web/index.html` | brak stałego, zweryfikowanego assetu SCR w Releases |
| MateriaLab | dokumentacja: `MateriaLab/README.md` | brak zweryfikowanego assetu SCR w Releases |

GIF-y oznaczone jako podgląd CPU nie są nagraniami plików `.scr`; pochodzą z referencji numerycznych danego projektu.

## Ignis Horologium 0.3

[**Pobierz IgnisHorologium.scr (Windows x64)**](https://github.com/codemonkey2137/wygaszacze/releases/download/ignis-v0.3-310ff8df/IgnisHorologium.scr)

Zegar na podartych skrawkach papieru, spalanie termochemiczne i symulacja płynu. Wersja badawcza; kompilacja Windows x64 i HLSL przeszła, uruchomienie na fizycznym Windows nie zostało sprawdzone. Podgląd HTML nie wykonuje plików SCR.

## Chronolej XIX

[Chronolej — płynny czas](Chronolej/README.md). Oryginalny podgląd HTML XIX.3 i wersja tapetowa; natywna wersja Windows XIX.2 pozostaje osobnym plikiem SCR do przesłania. Projekt Android znajduje się w repozytorium [Chronolej](https://github.com/codemonkey2137/Chronolej).

## Galeria przeglądarkowa

Pobierz repozytorium jako ZIP, rozpakuj i otwórz `index.html`. Lista działa bez serwera dla wbudowanych portów Ignis, Chronolej i LiquidClock. Własny podgląd HTML z HTTPS można osadzić, jeśli host na to pozwala. `?saver=ignis`, `?saver=chronolej` lub `?saver=liquidclock` wybiera efekt; `?preview=URL` przyjmuje adres portu HTML albo rozpoznanego SCR. Przeglądarka nie wykonuje binariów Windows. Prywatne repozytorium nie udostępnia publicznych hotlinków; nie zmieniono jego widoczności.

## Ignis — pliki i budowa

- [Dokumentacja i ograniczenia](ignis/README.md), [zmiany 0.3](ignis/CHANGES_03.md), [podgląd HTML](ignis/preview.html).
- C++20/D3D11: `ignis/main.cpp`, `ignis/simulation.hlsl`; referencja CPU: `ignis/reference.py`.
- Na Windows uruchom `ignis/build.cmd` w konsoli x64 Visual Studio 2022. Wynik: `ignis/build/IgnisHorologium.scr`.
- [GitHub Actions – Build Ignis SCR](https://github.com/codemonkey2137/wygaszacze/actions/workflows/ignis-build.yml) kompiluje i zapisuje artefakt `IgnisHorologium-win64` (po udanej budowie). [Pierwszy zweryfikowany artefakt Windows x64](https://github.com/codemonkey2137/wygaszacze/actions/runs/50803571448/artifacts/17437654646), [wydania SCR](https://github.com/codemonkey2137/wygaszacze/releases). Brak potwierdzenia działania na fizycznym Windows. Podgląd Canvas 2D jest uproszczonym portem numerycznym, nie nagraniem natywnego SCR.

## Cosmic Lava — materia z drugiej strony

Szklana kolumna, konwekcja wosku, nierecyproczne sprzężenie faz, odd viscosity, ukryte ciała z soczewkowaniem i pamięć kształtu FENE-P.

[**Pobierz CosmicLava.scr (Windows x64)**](https://github.com/codemonkey2137/wygaszacze/releases/download/cosmic-lava-v0.1/CosmicLava.scr) · [Kompilacja i status](https://github.com/codemonkey2137/wygaszacze/actions/workflows/cosmic-lava-build.yml) · [Dokumentacja i kod](CosmicLava/README.md)

![Cosmic Lava — rzeczywisty przebieg referencji CPU, 15 s](CosmicLava/preview/cosmic_lava.gif)

Plik SCR i animowany GIF pojawiają się po udanym przebiegu GitHub Actions. GIF to 300 obliczonych klatek referencji CPU, nie nagranie Windows. [Pomiary wcześniejszej referencji](CosmicLava/measurements.json). Wersja eksperymentalna; wydajność GPU i czytelność .cc niezweryfikowane.

## LiquidClock 1.5 — Optical Emulsion

- [Windows SCR — C++20 / Direct3D 11](LiquidClock/README.md)
- [Linux — X11 / XScreenSaver](LiquidClock/linux/README.md)
- [HTML offline](LiquidClock/web/index.html)
- [GitHub Actions — kompilacja Windows i pakiet Linux](https://github.com/codemonkey2137/wygaszacze/actions)

Windows SCR jest wynikiem pomyślnej kompilacji, nie gotowym plikiem w repozytorium. Linux korzysta z fizyki referencyjnej CPU.
