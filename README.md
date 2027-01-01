# Kolekcja wygaszaczy ekranu

**[Otwórz działającą galerię WWW — podglądy na żywo i GIF-y](https://gabinet-wygaszaczy.vercel.app/)**


Eksperymentalne wygaszacze Windows (.scr) oraz ich niezależne podglądy przeglądarkowe. Repozytorium jest publiczne.


## Najnowsza przebudowa rendererów

[Łaciaty Zegar — nowy tryb ciekłej materii](LaciatyZegar/web/liquid.html) · [Test i opis](LaciatyZegar/README.md).

Ukończone kompilacje Windows (artefakty ZIP):
- [IgnisHorologium.scr — wydanie](https://github.com/codemonkey2137/wygaszacze/releases/download/ignis-v0.3-673a1142/IgnisHorologium.scr)
- [LiquidClock — SCR](https://github.com/codemonkey2137/wygaszacze/actions/runs/53031501379/artifacts/18357950091)
- [Łaciaty Zegar — SCR, klasyczny renderer](https://github.com/codemonkey2137/wygaszacze/actions/runs/53031501233/artifacts/18357436305)
- [MateriaLab — SCR](https://github.com/codemonkey2137/wygaszacze/actions/runs/53031501235/artifacts/18356347974)

Kompilacja nie potwierdza jeszcze wyglądu na fizycznym Windows. [Status generowania rzeczywistych GIF-ów](https://github.com/codemonkey2137/wygaszacze/actions/workflows/real-previews.yml).

## Zestawienie wygaszaczy

| Nazwa | Miniatura / podgląd | Bezpośrednie pobranie |
|---|---|---|
| MazeBallSaver 1.0.0 | [GIF 50 fps](#mazeballsaver--labirynt-2d--3d) | [MazeBallSaver.scr](https://github.com/codemonkey2137/wygaszacze/releases/download/maze-ball-v1.0.0/MazeBallSaver.scr) |
| MateriumClock 1.0.2 | [12 GIF-ów](#materiumclock--12-materiałów) | [MateriumClock.scr](https://github.com/codemonkey2137/wygaszacze/releases/download/materium-v1.0.2/MateriumClock.scr) |
| Ignis Horologium 0.3 | podgląd: `ignis/preview.html` | [IgnisHorologium.scr](https://github.com/codemonkey2137/wygaszacze/releases/download/ignis-v0.3-673a1142/IgnisHorologium.scr) |
| Cosmic Lava 0.1 | [GIF](#cosmic-lava--kosmiczna-lampa) | brak SCR; [wydanie GIF](https://github.com/codemonkey2137/wygaszacze/releases/tag/cosmic-lava-v0.1) |
| Chronolej XIX | podgląd: `Chronolej/index.html` | brak zweryfikowanego assetu SCR w Releases |
| LiquidClock 1.5 | podgląd: `LiquidClock/web/index.html` | brak stałego, zweryfikowanego assetu SCR w Releases |
| Łaciaty Zegar 1.0.0 | [żywy podgląd HTML](LaciatyZegar/web/index.html) | [LaciatyZegar.scr](https://github.com/codemonkey2137/wygaszacze/releases/download/laciaty-v1.0.0/LaciatyZegar.scr) |
| MateriaLab | dokumentacja: `MateriaLab/README.md` | brak zweryfikowanego assetu SCR w Releases |
| Nocturne 1954 | [GIF](#nocturne-1954--maszyna-do-pisania) | [TypewriterSaver.scr](https://github.com/codemonkey2137/wygaszacze/releases/download/typewriter-v0.1.0/TypewriterSaver.scr) |
| PaintMixSaver | [GIF](#paintmixsaver--mieszanie-farb) | brak SCR w Releases |

GIF-y oznaczone jako podgląd CPU nie są nagraniami plików `.scr`; pochodzą z referencji numerycznych danego projektu.

<!-- real-previews-start -->
## Podglądy z uruchomionego kodu

Animacje poniżej pochodzą z rzeczywistego wykonania silnika; nie są wizualizacjami AI ani potwierdzonymi nagraniami Windows SCR.

### Ignis Horologium

Referencja CPU spalania.

<img src="ignis/docs/previews/ignis.gif" width="480" alt="Ignis Horologium">

[Kod i dokumentacja](ignis/README.md)


### LiquidClock

Referencja CPU cieczy.

<img src="LiquidClock/docs/previews/liquidclock.gif" width="480" alt="LiquidClock">

[Kod i dokumentacja](LiquidClock/README.md)


### Łaciaty Zegar

Nagranie działającego portu Canvas 2D.

<img src="LaciatyZegar/docs/previews/laciaty.gif" width="480" alt="Łaciaty Zegar">

[Kod i dokumentacja](LaciatyZegar/README.md)


### Łaciaty Zegar — ciekła materia

Nagranie nowej trójfazowej symulacji CPU w przeglądarce.

<img src="LaciatyZegar/docs/previews/laciaty-liquid.gif" width="480" alt="Łaciaty Zegar — ciekła materia">

[Kod i dokumentacja](LaciatyZegar/README.md)


### MateriaLab

Ten sam solver C++ co SCR, tryb ferrofluidu.

<img src="MateriaLab/docs/previews/materialab.gif" width="480" alt="MateriaLab">

[Kod i dokumentacja](MateriaLab/README.md)


<!-- real-previews-end -->

## Galeria wszystkich animowanych GIF-ów

21 animacji zapisanych w repozytorium. Wszystkie są osadzone bezpośrednio, bez zewnętrznego hostingu. Są to podglądy referencji CPU, nie nagrania natywnych wygaszaczy Windows.

### MateriumClock — 12 materiałów

[Dokumentacja](MateriumClock/README.md) · [Pobierz MateriumClock.scr](https://github.com/codemonkey2137/wygaszacze/releases/download/materium-v1.0.2/MateriumClock.scr)

| Ferrofluid | Gal – ciekły metal |
| --- | --- |
| <img src="MateriumClock/docs/previews/ferrofluid.gif" width="320" alt="Ferrofluid"> | <img src="MateriumClock/docs/previews/gallium.gif" width="320" alt="Gal – ciekły metal"> |

| Miód / smoła | Piasek / śnieg |
| --- | --- |
| <img src="MateriumClock/docs/previews/honey.gif" width="320" alt="Miód / smoła"> | <img src="MateriumClock/docs/previews/sand-snow.gif" width="320" alt="Piasek / śnieg"> |

| Żel | Topione szkło |
| --- | --- |
| <img src="MateriumClock/docs/previews/gel.gif" width="320" alt="Żel"> | <img src="MateriumClock/docs/previews/molten-glass.gif" width="320" alt="Topione szkło"> |

| Piana mydlana | Oobleck |
| --- | --- |
| <img src="MateriumClock/docs/previews/soap-foam.gif" width="320" alt="Piana mydlana"> | <img src="MateriumClock/docs/previews/oobleck.gif" width="320" alt="Oobleck"> |

| Lawa | Kryształy |
| --- | --- |
| <img src="MateriumClock/docs/previews/lava.gif" width="320" alt="Lawa"> | <img src="MateriumClock/docs/previews/crystals.gif" width="320" alt="Kryształy"> |

| Wyładowania | Jedwab |
| --- | --- |
| <img src="MateriumClock/docs/previews/electric.gif" width="320" alt="Wyładowania"> | <img src="MateriumClock/docs/previews/silk.gif" width="320" alt="Jedwab"> |

### MazeBallSaver — labirynt 2D → 3D

<img src="MazeBallSaver/docs/previews/maze-ball.gif" width="480" alt="MazeBallSaver — referencyjna symulacja CPU 50 fps">

[Dokumentacja](MazeBallSaver/README.md) · [Pobierz MazeBallSaver.scr](https://github.com/codemonkey2137/wygaszacze/releases/download/maze-ball-v1.0.0/MazeBallSaver.scr)

Podgląd z referencyjnej symulacji CPU, nie nagranie `.scr`; 725 klatek, 14.5 s, 50 fps.

### Cosmic Lava — kosmiczna lampa

<img src="CosmicLava/preview/cosmic_lava.gif" width="400" alt="Cosmic Lava — symulacja CPU">

[Dokumentacja](CosmicLava/README.md) · [Wydanie z GIF-em](https://github.com/codemonkey2137/wygaszacze/releases/tag/cosmic-lava-v0.1) — brak SCR w wydaniu.

### Nocturne 1954 — maszyna do pisania

<img src="TypewriterSaver/docs/previews/typewriter.gif" width="640" alt="Maszyna do pisania — symulacja CPU">

[Dokumentacja](TypewriterSaver/README.md) · [Pobierz TypewriterSaver.scr](https://github.com/codemonkey2137/wygaszacze/releases/download/typewriter-v0.1.0/TypewriterSaver.scr)

### PaintMixSaver — mieszanie farb

<img src="PaintMixSaver/docs/previews/paint-mixing.gif" width="640" alt="Mieszanie farb — symulacja CPU">

[Dokumentacja](PaintMixSaver/README.md) · [Status budowy](https://github.com/codemonkey2137/wygaszacze/actions/workflows/paintmix.yml) — brak SCR w wydaniach.

Pozostałe projekty mają podglądy HTML lub dokumentację, ale w bieżącym drzewie nie ma ich plików GIF.

## Ignis Horologium 0.3

[**Pobierz IgnisHorologium.scr (Windows x64)**](https://github.com/codemonkey2137/wygaszacze/releases/download/ignis-v0.3-673a1142/IgnisHorologium.scr)

Zegar na podartych skrawkach papieru, spalanie termochemiczne i symulacja płynu. Wersja badawcza; kompilacja Windows x64 i HLSL przeszła, uruchomienie na fizycznym Windows nie zostało sprawdzone. Podgląd HTML nie wykonuje plików SCR.

## Chronolej XIX

[Chronolej — płynny czas](Chronolej/README.md). Oryginalny podgląd HTML XIX.3 i wersja tapetowa; natywna wersja Windows XIX.2 pozostaje osobnym plikiem SCR do przesłania. Projekt Android znajduje się w repozytorium [Chronolej](https://github.com/codemonkey2137/Chronolej).

## Galeria przeglądarkowa

[Pobierz ZIP całej kolekcji](https://github.com/codemonkey2137/wygaszacze/archive/refs/heads/main.zip), rozpakuj wszystkie pliki i otwórz `index.html`. Katalog działa offline dzięki `catalog.js`; nie wymaga fetch ani dostępu do GitHub, aby wyświetlić lokalne porty i podglądy. Przy dodawaniu projektów aktualizuj zarówno `catalog.js`, jak i `catalog.json`.

- Na żywo: Ignis, Chronolej, LiquidClock i Łaciaty Zegar.
- Podglądy zapisanych obliczeń CPU: MazeBallSaver, MateriumClock (12 materiałów), Cosmic Lava, Nocturne 1954 i PaintMixSaver.
- MateriaLab: dokumentacja, bez osobnego webowego renderera.

Wybór przez URL: `?saver=ignis`, `?saver=chronolej`, `?saver=liquidclock`, `?saver=materiumclock`, `?saver=cosmiclava`, `?saver=laciatyzegar`, `?saver=mazeballsaver` lub `?saver=materialab`. Parametr `?preview=URL` przyjmuje HTTPS do portu HTML, GIF-a lub rozpoznanego pliku SCR. Nieznane EXE/SCR są odrzucane. Zewnętrzny serwer może blokować iframe. Przeglądarka nie wykonuje binariów Windows.

Jeżeli przeglądarka blokuje lokalne pliki, uruchom w katalogu repozytorium `python -m http.server 8000 --bind 127.0.0.1` i otwórz `http://127.0.0.1:8000/`. Na Androidzie najpierw rozpakuj ZIP w całości; nie otwieraj samego HTML z archiwum.

Repozytorium pozostaje prywatne. Linki do SCR w Releases wymagają uprawnień, publiczna strona GitHub Pages nie została włączona. Wygaszacze są plikami wykonywalnymi; przed uruchomieniem sprawdzaj źródło i sumy kontrolne.

## Ignis — pliki i budowa

- [Dokumentacja i ograniczenia](ignis/README.md), [zmiany 0.3](ignis/CHANGES_03.md), [podgląd HTML](ignis/preview.html).
- C++20/D3D11: `ignis/main.cpp`, `ignis/simulation.hlsl`; referencja CPU: `ignis/reference.py`.
- Na Windows uruchom `ignis/build.cmd` w konsoli x64 Visual Studio 2022. Wynik: `ignis/build/IgnisHorologium.scr`.
- [GitHub Actions – Build Ignis SCR](https://github.com/codemonkey2137/wygaszacze/actions/workflows/ignis-build.yml) kompiluje, zapisuje artefakt `IgnisHorologium-win64` i publikuje wersjonowany asset SCR. Wydanie `ignis-v0.3-310ff8df` zostało potwierdzone w logu CI. [Pierwszy zweryfikowany artefakt Windows x64](https://github.com/codemonkey2137/wygaszacze/actions/runs/50803571448/artifacts/17437654646), [wydania SCR](https://github.com/codemonkey2137/wygaszacze/releases). Brak potwierdzenia działania na fizycznym Windows. Podgląd Canvas 2D jest uproszczonym portem numerycznym, nie nagraniem natywnego SCR.

## Cosmic Lava — materia z drugiej strony

Szklana kolumna, konwekcja wosku, nierecyproczne sprzężenie faz, odd viscosity, ukryte ciała z soczewkowaniem i pamięć kształtu FENE-P.

**Brak gotowego CosmicLava.scr w Releases** · [Kompilacja i status](https://github.com/codemonkey2137/wygaszacze/actions/workflows/cosmic-lava-build.yml) · [Dokumentacja i kod](CosmicLava/README.md)

[Animowany podgląd CPU](#cosmic-lava--kosmiczna-lampa)

GIF jest już dostępny; kompilacja SCR nie dostarczyła assetu w Releases. GIF to 300 obliczonych klatek referencji CPU, nie nagranie Windows. [Pomiary wcześniejszej referencji](CosmicLava/measurements.json). Wersja eksperymentalna; wydajność GPU i czytelność .cc niezweryfikowane.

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

[Animowany podgląd CPU](#nocturne-1954--maszyna-do-pisania)

Podgląd z referencyjnej symulacji CPU, nie nagranie .scr. Pliki GIF i SCR są dostępne. Model przekrojowy, nie fotorealizm 3D.
