# LiquidClock — Chromatic Emulsion 1.5

Natywny projekt wygaszacza Windows x64, C++20 / Direct3D 11 / HLSL SM 5.0. Kod jest pełny, ale **nie został skompilowany ani uruchomiony na Windows w środowisku autora**. Nie ma gotowego pliku SCR w archiwum. Wykonano referencję CPU i statyczne sprawdzenie połączeń źródeł. Test kompilacji HLSL uruchamia się po zbudowaniu lokalnym (`/v`).

## Budowanie

Wymagania: Windows 10/11 x64, Visual Studio 2022 lub Build Tools z komponentem Desktop development with C++, Windows 10/11 SDK, CMake 3.20+. Otwórz PowerShell w katalogu projektu:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\build.ps1
```

Równoważne polecenia:

```powershell
cmake -S . -B build -A x64
cmake --build build --config Release
```

CMake tworzy plik PE `build\Release\LiquidClock.scr` (taki sam rodzaj pliku jak EXE, z innym rozszerzeniem). `build.ps1` sprawdza sygnaturę MZ, kompiluje wszystkie 32 punktów wejścia shaderów przez `/v`, pokazuje log i SHA-256. Jeśli `/v` zgłosi błąd, nie instaluj pliku przed poprawką. Do uruchomienia wygaszacza nie potrzeba Pythona ani CMake.

Test w oknie (Escape kończy, kursor miesza ciecz):

```powershell
$exe = (Resolve-Path .\build\Release\LiquidClock.scr).Path
$p = New-Object System.Diagnostics.ProcessStartInfo
$p.FileName = $exe
$p.Arguments = '/t'
$p.UseShellExecute = $false
[System.Diagnostics.Process]::Start($p)
```

Instalacja: uruchom PowerShell jako administrator. Skrypt nie podmienia innych wygaszaczy i nie modyfikuje aktywnego wygaszacza automatycznie.

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\install.ps1
control.exe desk.cpl,,@screensaver
```

Wybierz LiquidClock w oknie ustawień Windows. Odinstalowanie: `powershell -NoProfile -ExecutionPolicy Bypass -File .\install.ps1 -Uninstall`.

## Przełączniki

- `/s`, `/s:HWND`: pełny ekran, każde aktywne wyświetlanie ma własne okno.
- `/c`, `/c:HWND`, brak argumentu: konfiguracja w HKCU\Software\LiquidClockSaver.
- `/p HWND`, `/p:HWND`: osadzony podgląd w oknie rodzica.
- `/t`: samodzielny test w oknie z interakcją kursora.
- `/v`: kompilacja wszystkich shaderów bez tworzenia urządzenia D3D. Log: `%TEMP%\LiquidClock-shaders.txt`.

Ustawienia: trzy palety, tempo 0.5x/1x/2x, zapis 24h, 12h albo niestandardowy cykl 14h (godzina modulo 14, zero jako 14), sekundy, LED, automatyczna lub ręczna jakość 256/512/1024, szybki test HH:MM:SS.cc. 14h nie jest standardowym zapisem czasu. Kursor nie miesza w normalnym trybie pełnoekranowym, bo ruch myszy służy wyjściu. Przy inicjalizacji ignorowany jest ruch przez 1,5 s; klawisz i kliknięcie kończą od razu. Na baterii aplikacja planuje najwyżej około 30 prezentacji/s, na zasilaczu 60/s. Realny FPS zależy od GPU i liczby ekranów. Automatyka jakości używa znaczników czasu GPU i histerezy; zmiana jakości przelicza stężenia bez resetu (średnia blokowa lub powielenie), lecz zeruje prędkość i ciśnienie. W razie utraty D3D tworzone jest nowe urządzenie i nowy stan; WARP jest awaryjną ścieżką, nie gwarancją wydajności.

## Model

Wszystkie liczby fizyczne są bezwymiarowe w jednostkach siatki (h=1); nie są kalibracją oleju konkretnego projektora w SI. A/C są niezależne, B = 1-A-C. Energia:

`f = sum_i W_i c_i^2(1-c_i)^2 + 1.30 c_A^2 c_C^2`

`F_grad = 1/2 sum_i K_i |grad c_i|^2 - .725 grad c_A · grad c_C`

K=(1.25, .50, 1.00), W=(1.125,.4875,.9), M=.30, rho=.90. Macierz gradientowa jest dodatnio określona: wartości własne około .3893, .5 i 1.8607. Dodatkowy człon A-C podnosi napięcie ich styku, co sprzyja rozpływaniu oleju B pomiędzy nimi. Szacowane z binarnych profili szerokości 10–90%: 3.24, 3.28 i 3.23 komórki. Szacowane napięcia AB/AC/BC: .39594/.82672/.34004; S_B=+.09074. Są to wartości binarnych profili ograniczonych do danej pary; dla swobodnego ternarnego styku film olejowy zmienia efektywne napięcie A-C. Nie jest to dowód obserwacji pełnego zagnieżdżenia kropli.

- Potencjał chemiczny to pochodna energii, z oddzielnie całkowanym zewnętrznym polem C. SDF przez jump flooding na GPU, dokładne EDT na CPU. Potencjał .10*max(SDF,0)+.35*tanh(SDF/1.5), regulator PI. Pole zewnętrzne jest całkowane oddzielnie: sześć podkroków po cztery rozłączne parowania sąsiednich komórek, z kierunkową wymianą C za A/B i członem entropowym. Zachowuje każdą fazę; pole nie jest włączane do siły kapilarnej. To świadome przybliżenie fizyczne (selektywna siła na składnik, rozdzielenie operatorów). Tekst nie jest wyświetlany przez shader renderujący; do renderera przekazywane są wyłącznie fazy i wyliczona grubość optyczna.
- Równanie prędkości relaksowane ze składową kapilarną -sum c_i grad mu_i, oporem lepkościowym, tłumieniem tau=4, analitycznym polem ciepła/Marangoniego, przechyłem i wyporem. Marangoni jest przybliżonym członem wymuszającym, a nie pełnym tensorem naprężeń stycznych. Człon wirujący oznacza zewnętrzne mieszanie. Współczynnik mobilności Darcy'ego 1/(1+9*c_B).
- Prędkości MAC na ścianach komórek, warunek braku strumienia przez ściany. Projekcja zmiennowspółczynnikowa z multigrid: 5 poziomów, RBGS (3 przed i po, 24 na najniższym), najwyżej 8 cykli. GPU sprawdza rezyduum po każdych dwóch cyklach, CPU po każdym. Korekta cechowania ciśnienia na GPU.
- Transport: donor-cell + ograniczony strumień MUSCL/FCT, nie BFECC ani MacCormack. Korekta dyfuzji ma sumę strumieni faz równą zero na każdej ścianie. Wspólny limiter ściany ogranicza odpływ do dostępnej masy. Wymuszony CFL <= .70 na podstawie maksimum sumy modułów składowych i odpływu z komórki. Korekta B do jedności i obcięcie wyłącznie nieujemnych stężeń. Awaryjna redystrybucja masy w GPU tylko przy dryfie >0.1% względem stanu początkowego. W testach CPU nie zastosowano globalnej korekty.
- dt=.05; granica CH=.0559826 (maksymalna wartość własna macierzy K); granica Brackbilla=.416247. To kryteria oszacowane dla jednostek siatki, nie dowód stabilności nieliniowej dla dowolnych danych. Zmiana rozdzielczości zachowuje h=1 w jednostkach siatki, nie tę samą skalę fizyczną.
- Render: gęstości optyczne z faz, grubość wygładzona lokalnie, Sobel, refrakcja przez tło, Schlick, przybliżona ogniskowa/kaustyka krzywizny, absorpcja Beer-Lamberta, refleks lampy, cienkowarstwowy człon interferencyjny, LED, bloom pięciu poziomów, aberracja na brzegu, ACES, ziarno, dryf Lissajous i jasności. Jest to model optyczny screen-space, nie ray tracing ani rozwiązanie 3D kształtu menisku.

## Diagnostyka

W czasie działania Windows każda instancja zapisuje ostatni pomiar w `%LOCALAPPDATA%\LiquidClockSaver\metrics-<HWND>.json` oraz komunikaty diagnostyczne w OutputDebugString. Dane są bezwymiarowe. Statyczny test: `python verify_source.py`. Raport `source-check.json` sprawdza 27 wpisów compute, trzy pixel i jeden vertex, składnię Pythona oraz delimitery. Nie sprawdza zgodności składni HLSL ani typów API C++.

Referencja CPU (Python 3, zainstaluj zależności w oddzielnym środowisku):

```powershell
python -m pip install -r requirements.txt
python reference.py --grid 192 --frames 240 --out preview.gif
python test_physics.py --out physics-test.json
```

CPU wykorzystuje ten sam model faz, parametry energii, transport, wymianę pola zegara i projekcję; domyślna emulsja używa zgodnego hasha i trzech poziomów przygotowanych kropli w obu implementacjach. Inkluzje są stanem początkowym, nie spontanicznym efektem. Tryb klasyczny (spinodalny) zachowuje wcześniejszy sposób startu; wybór w konfiguracji lub --spinodal w Pythonie. CPU używa EDT zamiast JFA i przybliżonej piramidy bloom. Nie jest to bitowo identyczny port GPU. GIF to 240 rzeczywistych kolejnych stanów CPU po 120 krokach preroll; powtarzanie od początku przez odtwarzacz GIF nie jest ciągłym stanem fizycznym. Czasy w demonstracji są celowo przyspieszane: 09:58, 09:59, 10:00, następnie HH:MM:SS.cc co .05 s. Ustawienie czasu w wygaszaczu korzysta z zegara Windows, a tryb szybki z czasu symulacji.

## Wyniki CPU — wersja 1.5

Pełne dane: preview-metrics.json, physics-test.json, morphology-test.json (zachowany test wypierania 1.4) oraz emulsion-test.json. 192×192, 240 klatek 480×480, 20 FPS, 12 s. 360 kroków z rozruchem. Maksimum korelacji zwykłych cyfr 0.81057, szybka .cc 0.56932 (regresja względem 1.4, nie osiąga 0.7). Próg zwykłych cyfr osiągnięty po zmianie 09:59→10:00 po 0.25 s. Test 60 s: dryf 0.00008470%, maksymalne rezyduum 9.995e-5, brak NaN/Inf. Test koalescencji: dwie składowe A przechodzą w jedną do 10 s; w teście zwilżania średnie stężenie B przy kontakcie wzrasta z 0.07738 do 0.10397 przez 40 s. Nie dowodzi to spontanicznego powstania zamkniętej błony lub zagnieżdżenia. Model 2D nie rozwiązuje Plateau–Rayleigha 3D. Fotorealizm niepotwierdzony.

Optyka 1.5: zagłębienie menisku z lokalnego zmieszania faz, przybliżenie kaustyki z wyznacznika Jacobiego mapowania promieni, silniejsze obrysy. GPU: CoarseSolve wykonuje 24 iteracje RBGS w jednej grupie i pamięci współdzielonej zamiast 48 osobnych dispatchów. Wymaga kompilacji i testu D3D11; nie zmierzono przyspieszenia ani 60 FPS. Testy: `python verify_source.py`, `python emulsion_tests.py`.

## Budowa na GitHub Actions

Opcjonalny plik `.github/workflows/windows-build.yml` uruchamia build.ps1 na Windows 2022 i pakuje SCR oraz raport kompilacji shaderów jako artifact. Rozpakuj zawartość katalogu LiquidClock do głównego katalogu swojego repozytorium i uruchom workflow w zakładce Actions. W tym środowisku workflow nie był uruchomiony; nie ma gotowego SCR. Bezpośrednio na Windows: `powershell -NoProfile -ExecutionPolicy Bypass -File .\build.ps1`.
