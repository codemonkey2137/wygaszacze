# Ignis Horologium 0.2 – postrzępione cyfry

Każdy znak ma osobny, nieregularnie oderwany skrawek papieru, ze stałą maską materiału; szczeliny nie zawierają paliwa i nie przewodzą ciepła. Zapłon kolejnych skrawków jest wymuszany lokalnym źródłem ciepła co 2.8 s czasu modelu. Jest to założenie, nie samorzutne przenoszenie ognia. Zmiana cyfr nie zmienia masek materiału. Mechanika wysokości nie została jeszcze rozdzielona na niezależne ciała.

Nowy zmierzony podgląd: `python reference.py --out torn_final.gif --pre .5 --duration 2`. 40 klatek, 20 FPS, 480². Pełny 15-sekundowy przebieg nie został ukończony. Dane dla tej wersji w `torn_final.json` i `torn_tests.json`. Poniższe wyniki ilościowe odnoszą się do poprzedniego wariantu 0.1, nie do nowych skrawków. Nadal nie skompilowano na Windows.

Natywny kod Win32/D3D11 (C++20 + HLSL SM5), zegar z termochemicznym arkuszem i płynem 2D. Nie jest to ukończony fotorealistyczny produkt ani certyfikowany model pożaru. W tym środowisku nie zbudowano ani nie uruchomiono pliku SCR: brak Windows SDK/MSVC/Direct3D. Próbę pozyskania cross-kompilatora przerwał brak dostępu sieciowego. Kod nie został zweryfikowany przez kompilator MSVC lub FXC. Workflow CI jest dołączony, ale nie został uruchomiony.

## Budowa na Windows 10/11 x64

1. Zainstaluj Visual Studio 2022 Build Tools z komponentem „Desktop development with C++” i Windows 10/11 SDK.
2. Otwórz `x64 Native Tools Command Prompt for VS 2022` i przejdź do katalogu projektu.
3. Wykonaj `build.cmd`. Skrypt opcjonalnie kompiluje wszystkie shadery FXC, następnie RC i CL. Osadza HLSL w zasobach PE; przy starcie kompiluje go D3DCompile.
4. Oczekiwane pliki: `build\IgnisHorologium.exe` i `build\IgnisHorologium.scr`.
5. Uruchom `build\IgnisHorologium.scr /c` i `build\IgnisHorologium.scr /s`. Podgląd `/p HWND` jest przeznaczony dla panelu sterowania.
6. Instalacja bez administratora: `powershell -NoProfile -ExecutionPolicy Bypass -File .\install.ps1 -CurrentUser`. System32: polecenie bez `-CurrentUser` z podwyższonymi uprawnieniami. Zmienia bieżącą konfigurację wygaszacza w HKCU. Do samego działania nie potrzeba administratora.

Opcja `/s:HWND` uruchamia pełny ekran, a `/p:HWND` lub `/p HWND` uruchamia dziecko okna. `HKCU\Software\BurningPaperSaver` zawiera ustawienia. W razie błędu D3D wyświetlany jest komunikat i podejmowana próba ponownego utworzenia urządzenia, z niższym profilem po błędach. WARP to awaryjna implementacja D3D11, nie gwarantuje płynności.

## Referencja CPU

`python -m pip install -r requirements.txt`

`python reference.py --out reference_v2.gif --pre 10 --duration 15`

`python check_reference.py`

Python/NumPy/Numba/SciPy/Pillow. Pole papieru 256², gaz 64×96, wysokość 64². dt=0.0105 s czasu modelu, 2 podkroki na klatkę 20 FPS, mnożnik czasu modelu 0.42. Zegar demonstracyjny 21:37:00–14. Seed 1284. GIF to wynik obliczeń CPU, nie nagranie Windows. Przy 100% tempa Windows wykorzystuje ten sam mnożnik, ale dt=0.025 i inne rozmiary pól. Wygenerowany GIF ma 300 klatek 480², 15 s, 5 240 161 B. Osobne testy materiału i maski: `tests.json`. `reference_v2.json` zawiera wszystkie pomiary i przebieg.

## Granice modelu i niezrealizowane wymagania

- 2D z optyczną aproksymacją grubości dymu, a nie solver 3D 96×128×96. Raymarching 32–64 kroków i HG nie są zaimplementowane; render wykorzystuje Beer-Lamberta i przybliżony cień od sadzy. Brak podsiatkowej turbulencji i rzeczywistej kolizji z arkuszem.
- Projekcja GPU Jacobi 16–48 iteracji, CPU RBGS 32. MacCormack z limiterem działa w referencji. Zmienna gęstość dymu jest modelowana w jednostkach umownych. Rezyduum CPU 0.657043457, znacznie powyżej 1e-4. Nie ma V-cycle ani gwarancji rozbieżności bliskiej zeru.
- Model papieru jest fenomenologiczny, współczynniki w jednostkach równoważnych kelwinów na komórkę. Nie ma kalibracji termochemicznej w J/kg, niezależnej od siatki. Kierunkowa dyfuzja jest diagonalnym tensorem bez członu mieszanego. Temperatura jest ograniczana do 1600 K, a odcięta energia raportowana osobno (41.22 mln K-komórek, ok. 51.6% energii reakcji). To błąd wiarygodności energetycznej modelu, choć algebraiczny bilans po uwzględnieniu klamry jest zamknięty. Gazowy bilans masy po adwekcji nie jest zachowawczy. Bilans podany w JSON dotyczy suchego paliwa + char + popiół + skumulowanej masy produktów wytworzonych przez papier, nie masy w bieżącym polu gazu ani bilansu tlenu/wody.
- Wilgotny pas hamował spalanie, ale nie ugasił go w teście. Przewaga propagacji w górę potwierdzona w teście termicznym bez przepływu. Brak weryfikacji frontu w mm/s.
- Wysokość brzegu wynika z całkowania sprężysto-tłumionej dyskretnej powierzchni z wymuszeniem od char, nie XPBD z pełnymi 3D więzami. Brak sztywnych kawałków popiołu, obrotu i kolizji fragmentów z podłożem. Popiół jest polem optycznym; iskry korzystają z lokalnego pola prędkości, lecz bez pełnej bezwładności.
- Przybliżone widmo Plancka w trzech długościach fali i tonemapping. Bloom wieloskalowy CPU / wielopromieniowy GPU, nie 5-poziomowa piramida GPU. Brak prawdziwego SSS, motion blur i DoF. Tryb spokojny ogranicza emisję, ale brak fotometrycznego pomiaru częstotliwości błysków; nie używać przy nadwrażliwości na migotanie.
- Zmiana tekstury zegara nie resetuje stanu; 15 masek różni się w teście. Nie mierzono czasu wyświetlenia na GPU. Cyfry znikają w spalonym obszarze, nie ma gwarancji czytelności przez większość każdego cyklu. Cykl Windows po około 86–94 s czasu ściennego przy 100% tempa przesuwa pozostały arkusz poza kadr i inicjuje nowy; nie jest to swobodna dynamika całego arkusza, a resztkowy dym jest zerowany przy inicjalizacji.
- Dźwięk jest opcjonalną syntetyczną pętlą trzasków, nie dźwiękiem wyprowadzanym z bieżących zdarzeń fizycznych.
- Autoskalowanie GPU zmienia profil na granicy cyklu, nie podczas niego. Nie mierzono 60 FPS, zużycia GPU, stabilności na GTX 1650 ani wielomonitorowego uruchomienia. Nie ma dowodu wykonania pliku .scr.
