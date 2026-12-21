# Kolekcja wygaszaczy ekranu

Eksperymentalne wygaszacze Windows (.scr) oraz ich niezależne podglądy przeglądarkowe. Repozytorium pozostaje prywatne.


## Zestawienie wygaszaczy

| Nazwa | Miniatura / podgląd | Bezpośrednie pobranie |
|---|---|---|
| MateriumClock 1.0.2 | <img src="MateriumClock/docs/previews/ferrofluid.gif" width="160" alt="MateriumClock CPU preview"> | [MateriumClock.scr](https://github.com/codemonkey2137/wygaszacze/releases/download/materium-v1.0.2/MateriumClock.scr) |
| Ignis Horologium 0.3 | podgląd: `ignis/preview.html` | [IgnisHorologium.scr](https://github.com/codemonkey2137/wygaszacze/releases/download/ignis-v0.3-310ff8df/IgnisHorologium.scr) |
| Cosmic Lava 0.1 | <img src="CosmicLava/preview/cosmic_lava.gif" width="160" alt="Cosmic Lava CPU preview"> | [CosmicLava.scr](https://github.com/codemonkey2137/wygaszacze/releases/download/cosmic-lava-v0.1/CosmicLava.scr) |
| Chronolej XIX | podgląd: `Chronolej/index.html` | brak zweryfikowanego assetu SCR w Releases |
| LiquidClock 1.5 | podgląd: `LiquidClock/web/index.html` | brak stałego, zweryfikowanego assetu SCR w Releases |
| Łaciaty Zegar 1.0.0 | [żywy podgląd HTML](LaciatyZegar/web/index.html) | [LaciatyZegar.scr](https://github.com/codemonkey2137/wygaszacze/releases/download/laciaty-v1.0.0/LaciatyZegar.scr) |
| MateriaLab | dokumentacja: `MateriaLab/README.md` | brak zweryfikowanego assetu SCR w Releases |

GIF-y oznaczone jako podgląd CPU nie są nagraniami plików `.scr`; pochodzą z referencji numerycznych danego projektu.

## Ignis Horologium 0.3

[**Pobierz IgnisHorologium.scr (Windows x64)**](https://github.com/codemonkey2137/wygaszacze/releases/download/ignis-v0.3-310ff8df/IgnisHorologium.scr)

Zegar na podartych skrawkach papieru, spalanie termochemiczne i symulacja płynu. Wersja badawcza; kompilacja Windows x64 i HLSL przeszła, uruchomienie na fizycznym Windows nie zostało sprawdzone. Podgląd HTML nie wykonuje plików SCR.

## Chronolej XIX

[Chronolej — płynny czas](Chronolej/README.md). Oryginalny podgląd HTML XIX.3 i wersja tapetowa; natywna wersja Windows XIX.2 pozostaje osobnym plikiem SCR do przesłania. Projekt Android znajduje się w repozytorium [Chronolej](https://github.com/codemonkey2137/Chronolej).

## Galeria przeglądarkowa

[Pobierz ZIP całej kolekcji](https://github.com/codemonkey2137/wygaszacze/archive/refs/heads/main.zip), rozpakuj wszystkie pliki i otwórz `index.html`. Katalog ma 7 projektów i działa offline dzięki `catalog.js`; nie wymaga fetch ani dostępu do GitHub, aby wyświetlić lokalne porty. Przy dodawaniu projektów aktualizuj zarówno `catalog.js`, jak i `catalog.json`.

- Na żywo: Ignis, Chronolej, LiquidClock i Łaciaty Zegar.
- Podglądy zapisanych obliczeń CPU: MateriumClock (12 materiałów) i Cosmic Lava.
- MateriaLab: dokumentacja, bez osobnego webowego renderera.

Wybór przez URL: `?saver=ignis`, `?saver=chronolej`, `?saver=liquidclock`, `?saver=materiumclock`, `?saver=cosmiclava`, `?saver=laciatyzegar` lub `?saver=materialab`. Parametr `?preview=URL` przyjmuje HTTPS do portu HTML, GIF-a lub rozpoznanego pliku SCR. Nieznane EXE/SCR są odrzucane. Zewnętrzny serwer może blokować iframe. Przeglądarka nie wykonuje binariów Windows.

Jeżeli przeglądarka blokuje lokalne pliki, uruchom w katalogu repozytorium `python -m http.server 8000 --bind 127.0.0.1` i otwórz `http://127.0.0.1:8000/`. Na Androidzie najpierw rozpakuj ZIP w całości; nie otwieraj samego HTML z archiwum.

Repozytorium pozostaje prywatne. Linki do SCR w Releases wymagają uprawnień, publiczna strona GitHub Pages nie została włączona. Wygaszacze są plikami wykonywalnymi; przed uruchomieniem sprawdzaj źródło i sumy kontrolne.

## Ignis — pliki i budowa

- [Dokumentacja i ograniczenia](ignis/README.md), [zmiany 0.3](ignis/CHANGES_03.md), [podgląd HTML](ignis/preview.html).
- C++20/D3D11: `ignis/main.cpp`, `ignis/simulation.hlsl`; referencja CPU: `ignis/reference.py`.
- Na Windows uruchom `ignis/build.cmd` w konsoli x64 Visual Studio 2022. Wynik: `ignis/build/IgnisHorologium.scr`.
- [GitHub Actions – Build Ignis SCR](https://github.com/codemonkey2137/wygaszacze/actions/workflows/ignis-build.yml) kompiluje, zapisuje artefakt `IgnisHorologium-win64` i publikuje wersjonowany asset SCR. Wydanie `ignis-v0.3-310ff8df` zostało potwierdzone w logu CI. [Pierwszy zweryfikowany artefakt Windows x64](https://github.com/codemonkey2137/wygaszacze/actions/runs/50803571448/artifacts/17437654646), [wydania SCR](https://github.com/codemonkey2137/wygaszacze/releases). Brak potwierdzenia działania na fizycznym Windows. Podgląd Canvas 2D jest uproszczonym portem numerycznym, nie nagraniem natywnego SCR.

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

## Łaciaty Zegar

[Podgląd HTML](LaciatyZegar/web/index.html) · [Dokumentacja](LaciatyZegar/README.md) · [Wydanie Windows x64](https://github.com/codemonkey2137/wygaszacze/releases/tag/laciaty-v1.0.0). Webowy port Canvas jest niezależny od renderera GDI+.

## Nocturne 1954 — Maszyna do pisania

[**Pobierz TypewriterSaver.scr**](https://github.com/codemonkey2137/wygaszacze/releases/download/typewriter-v0.1.0/TypewriterSaver.scr) · [SHA256](https://github.com/codemonkey2137/wygaszacze/releases/download/typewriter-v0.1.0/SHA256SUMS.txt) · [Dokumentacja i źródła](TypewriterSaver/README.md) · [Status CI](https://github.com/codemonkey2137/wygaszacze/actions/workflows/typewriter-build.yml)

<img src="TypewriterSaver/docs/previews/typewriter.gif" width="480" alt="Maszyna do pisania — referencja CPU">

Podgląd z referencyjnej symulacji CPU, nie nagranie .scr. Plik GIF i SCR pojawią się po pomyślnym CI. Model przekrojowy, nie fotorealizm 3D.
