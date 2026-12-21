# MazeBallSaver — labirynt 2D → 3D z toczącą się kulką

Natywny wygaszacz Windows: proceduralny plan labiryntu wyrasta bez cięcia w scenę 3D, po której autonomicznie toczy się fizyczna kula.

<img src="docs/previews/maze-ball.gif" width="480" alt="MazeBallSaver — referencyjna symulacja CPU 2D do 3D">

**Podgląd z referencyjnej symulacji CPU, nie nagranie .scr.** GIF ma 50 fps i jest generowany przez `reference/make_preview.py` z realnego przebiegu modelu.

## Pobierz

- [MazeBallSaver.scr — najnowsze wydanie](https://github.com/codemonkey2137/wygaszacze/releases/latest/download/MazeBallSaver.scr)
- [SHA256SUMS.txt](https://github.com/codemonkey2137/wygaszacze/releases/latest/download/SHA256SUMS.txt)
- [Release 1.0.0](https://github.com/codemonkey2137/wygaszacze/releases/tag/maze-ball-v1.0.0)

## Instalacja i parametry

Prawy klik na `MazeBallSaver.scr` → **Zainstaluj**, albo uruchom `scripts\install.ps1`; skrypt po potwierdzeniu UAC kopiuje plik do `C:\Windows\System32\MazeBallSaver.scr`. Sam wygaszacz i zapis konfiguracji nie wymagają praw administratora. Odinstalowanie: `scripts\uninstall.ps1`.

`/s` — pełny ekran, osobne okno na każdy monitor. `/c` i `/c:HWND` — konfiguracja. `/p HWND` i `/p:HWND` — podgląd jako `WS_CHILD` z `SetParent` przez utworzenie okna potomnego. `/s:HWND` jest akceptowane jako pełny ekran. Brak argumentu = `/c`. Ukryty `/test` uruchamia test fizyki bez renderera dla CI.

## Wymagania

Windows 10/11 x64, GPU z Direct3D 11 feature level **11_0**. Kod używa C++20 + Direct3D 11, bo ta para daje bezpośrednią kontrolę nad pętlą stałego kroku, zasobami GPU i zachowaniem klasycznego `.scr` bez środowiska uruchomieniowego .NET. Compute shader prowadzi pole świetlnego śladu w dwóch teksturach FP16 UAV ping-pong, a kolizje pozostają na CPU, gdzie deterministyczne CCD jest łatwiejsze do kontrolowania i testowania.

## Plan numeryczny i kolejność passów

1. Seed bazowy z HKCU + indeks cyklu tworzy deterministyczny seed 64-bitowy.
2. Rekurencyjny backtracker buduje spójne drzewo korytarzy; potem usuwane jest 13% kandydackich ścian, aby dodać pętle.
3. A* sprawdza trasę start→cel; wynik jest jednocześnie ścieżką referencyjną autopilota.
4. Trasa A* dostaje ciągły profil wysokości 0→0.8→0 m; wysokość bazowa jest biliniowo interpolowana z współdzielonych wysokości wierzchołków kafli, więc zakręty i rampy nie tworzą niewidzialnych pionowych uskoków.
5. Teren jest polem wysokości 2.5D; ściany są stabilnymi AABB z identyfikatorami kontaktów.
6. Fizyka używa akumulatora i stałego `dt = 1/480 s`; render nie zmienia kroku fizyki.
7. Maksymalnie 24 podkroki na klatkę; po przekroczeniu budżetu nadmiar akumulatora jest odrzucany zamiast wywołać spiralę śmierci.
8. Kontroler PD planszy wyznacza docelowe pitch/roll z wektora A*; alternatywnie autopilot ogranicza zmianę prędkości impulsami.
9. Siły zewnętrzne: grawitacja w układzie przechylonej planszy, liniowy i kwadratowy opór oraz lokalne pole magnesu.
10. Swept sphere przeciw rozszerzonym AABB szuka najwcześniejszego czasu zderzenia; do sześciu trafień może zostać rozwiązanych w jednym podkroku.
11. Impuls normalny używa restytucji; impuls styczny jest ograniczany stożkiem Coulomba.
12. Utrzymujące się kontakty ścian używają słabego warm startu z poprzedniego impulsu, tylko w 4 mm powłoce kontaktowej.
13. Kontakt z wysokością terenu liczy normalną różnicami centralnymi po ciągłym heightfieldzie; ostre stopnie mają osobne pionowe AABB, a próbki przez dziurę/klif nie są błędnie traktowane jako nachylenie. Baumgarte 0.18 i slop 2.5 mm stabilizują penetrację.
14. Kątowa dynamika kuli używa `I=2/5 m r²`; orientacja jest całkowana kwaternionem z prędkości kątowej.
15. Zapadnia ma całkowane równanie zawiasu; wahadło rozwiązuje `θ¨=-(g/L)sinθ-cθ˙`; platforma używa rozwiązania oscylatora harmonicznego.
16. Faza planu odsłania ściany ze stałą prędkością „pióra”; nie jest to interpolacja stanu fizycznego.
17. Wzrost ścian, miks projekcji i tryb blueprint są stanami drugiego rzędu krytycznie tłumionymi, nie tweenami o z góry narzuconej krzywej czasu.
18. Kamera śledząca jedzie po pętli Catmull–Rom, lecz rzeczywista pozycja kamery dochodzi do szyny przez ograniczone przyspieszenie i jerk.
19. Render: 2 kaskady cieni → HDR FP16 + normal/depth auxiliary → compute śladu FP16 ping-pong → postprocess SSAO-lite/bloom/DOF-lite/motion streak → backbuffer.
20. Autoskalowanie jakości bierze średnią z 60 klatek i zmienia skalę HDR, rozdzielczość cieni oraz pola śladu dopiero po histerezie 3 s.
21. Na baterii prezentacja jest ograniczona do 30 fps; na zasilaniu docelowo 60 fps.
22. Utrata fokusu lub `WTS_SESSION_LOCK` zeruje akumulator i pauzuje symulację; `DXGI_ERROR_DEVICE_REMOVED/RESET` odbudowuje renderer bez resetu labiryntu.

## Fizyka

| Element | Równanie / schemat | Parametry i zakres | Stabilność / zachowanie | Przybliżenie |
|---|---|---|---|---|
| Kula | `m v˙ = ΣF`, `I ω˙ = Στ`, `I=2/5mr²` | `m=0.40 kg`, `r=0.22 m`, `I=0.007744 kg·m²` | `dt=1/480 s`, `|v|≤10 m/s`, `|ω|≤75 rad/s`; pęd zmieniają wyłącznie jawne impulsy/siły | kula idealnie sztywna; „ściśnięcie” jest wyłącznie deformacją renderową od mierzonego impulsu |
| Grawitacja i plansza | `g_b = R(roll,pitch)^T (0,0,-g)` | `g=9.81 m/s²`, tilt `≤0.22 rad` | PD `Kp=18 s⁻²`, `Kd=7.5 s⁻¹`; ograniczenie kąta | pominięte siły Coriolisa/Eulera od wolnego obrotu planszy |
| Kontakt podłoża | normalna z gradientu ciągłego heightfieldu + impuls normalny | slop `2.5 mm`, Baumgarte `0.18` | wspólne wysokości wierzchołków dają C0 ciągłość; próbki przez klif/dziurę są odrzucane; guard NaN/Inf | teren jest 2.5D; ostre stopnie są dodatkowym AABB, nie częścią gradientu |
| Tarcie | `|J_t|≤μJ_n`, statyczne/kinetyczne + `τ_r≈μ_rNr` | `μ_s=.52`, `μ_k=.36`, `μ_r=.012` | przy małym slipie przechodzi w toczenie czyste | pojedynczy efektywny kontakt pod kulą zamiast pełnej łatki Hertza |
| Opór | `F_d=-c₁v-c₂|v|v` | `c₁=.045 kg/s`, `c₂=.018 kg/m` | zawsze odbiera energię | bez turbulencji i liczby Reynoldsa |
| Ściany | swept sphere vs expanded AABB + sequential impulses | restytucja `.24`, max 6 CCD iteracji/podkrok | najwcześniejszy TOI blokuje tunelowanie; warm start 22% cache | ściana nie jest rozbijana na ~10k trójkątów; AABB daje dokładniejszy i tańszy test dla osiowych ścian labiryntu |
| Nierówności | `z=h(x,y,t)`; bilinear shared-vertex base + lokalne cechy | bump `+12 cm`, dip `-9 cm`, stopień `10 cm`, szyny `5.5 cm`, poziom trasy `0.8 m` | rampy są ciągłe w przestrzeni; pionowa krawędź stopnia trafia do swept-AABB CCD | brak deformacji materiału podłoża |
| Ruchoma platforma | `x¨+ω²x=0`, rozwiązanie analityczne | `A=8.5 cm`, `ω=2.2 rad/s` | energia oscylatora nie dryfuje numerycznie | platforma ma tylko ruch pionowy |
| Wahadło | `θ¨=-(g/L)sinθ-cθ˙` | `L=1.05 m`, `c=.16 s⁻¹` | całkowane tym samym `dt`; guard finite | bob jest kulą, pręt bezmasowy |
| Zapadnia | `θ¨=Kp(θ_target-θ)-Kdθ˙` | `Kp=24 s⁻²`, `Kd=8.5 s⁻¹`, max `1.42 rad` | otwiera się przed wjazdem kulki; po teleportacji zamyka | brak pełnej dynamiki bryły drzwiowej i reakcji zwrotnej na zawias |
| Kamera / ściany | `x¨=ω²(x_t-x)-2ωx˙` | `ω≈1.05–2.4 s⁻¹`, jerk kamery limit `38–90 m/s³` | brak skoku 2D→3D; jedna scena i jedna trajektoria | morfing clip-space między macierzą ortho i perspective nie jest fizycznym modelem soczewki |
| Ślad świetlny | semi-Lagrangian backtrace w FP16 UAV ping-pong + wykładniczy zanik | 160×90…480×270 wg jakości | bez alokacji, pole ograniczone do `[0,4]` | efekt wizualny, nie wpływa na fizykę kuli |

Przy `v_max=10 m/s` kula przemieszcza się najwyżej **20.8 mm** na podkrok; typowa ściana ma około **85 mm** grubości, a mimo to kontakt używa CCD, więc warunek nie opiera się wyłącznie na małym `dt`.

## Konfiguracja

`/c` zapisuje wyłącznie `HKCU\Software\MazeBallSaver`:

- `Palette` — 0..3,
- `Tempo` — 60..160%,
- `Quality` — 0 Auto, 1 Low, 2 Medium, 3 High, 4 Ultra,
- `ControlMode` — 0 przechylana plansza PD, 1 impulsy autopilota,
- `BallMaterial` — 0 metal, 1 szkło,
- `Sound` — syntezowane PCM uderzeń,
- `Calm` — mniej ruchu kamery, słabszy ślad i postprocess,
- `Seed` — deterministyczny seed bazowy,
- `Clock24` i `Seconds` są widoczne jako **nieaktywne** pola zgodności UI; wygaszacz celowo nie pokazuje zegara.

Antywypalanie: środek kamery dostaje Lissajous ±20 px o okresach 97/131 s, a luminancja ±5% ma okres 300 s. Nie ma celowego migotania; żadna globalna modulacja jasności nie zachodzi częściej niż 1 Hz.

## Budowanie ze źródeł

```powershell
powershell -ExecutionPolicy Bypass -File scripts\build.ps1
```

Równoważnie:

```powershell
cmake -S . -B build -A x64
cmake --build build --config Release --parallel
copy build\Release\MazeBallSaver.exe MazeBallSaver.scr
```

CMake osadza tekst HLSL do binarki, więc wydany `.scr` nie potrzebuje osobnego katalogu `shaders`. Runtime kompiluje profile Shader Model 5.0 przez systemowy `d3dcompiler_47`; CI dodatkowo kompiluje wszystkie entry pointy `fxc`, aby błędny HLSL nie trafił do wydania.

## Referencja CPU / GIF 50 fps

```powershell
python -m pip install -r reference\requirements.txt
python reference\make_preview.py
```

Ostatni zweryfikowany przebieg referencji: **11×7 pól**, `dt=1/480 s`, **725 klatek / 14.5 s / 50 fps**, **12** rzeczywistych zderzeń ze ścianami i **1** wpadnięcie przez zapadnię z teleportacją. GIF ma **9,075,949 B**. Maksymalna zmierzona penetracja kontaktu podłoża wyniosła **2.092 mm** (poniżej slopu 2.5 mm); CCD ścian używa dodatkowej separacji 0.8 mm.

Bilans energii jest liczony od nowa po teleportacji, bo teleport jawnie nie zachowuje energii. Dla ostatniego ciągłego segmentu użyto `ΔE - W_przechyłu + E_strat`, gdzie `E_strat` obejmuje Coulomba, restytucję, rolling resistance i opór powietrza: residual **0.02305 J = 1.02%** skali segmentu. Referencja CPU policzyła się w około **16.1 s** na ostatnim lokalnym przebiegu; ten czas nie jest benchmarkiem `.scr`.

## Przybliżenia — jawnie

- Labirynt jest 2.5D z poziomami wysokości i mostkami, ale nie ma dwóch niezależnych korytarzy przecinających się w dokładnie tym samym `(x,y)` na różnych piętrach.
- Kolizje ścian używają swept sphere vs AABB zamiast sphere-vs-triangle; dla osiowych ścian daje to dokładny TOI, lecz nie obejmuje ukośnej geometrii trójkątowej. Ukośność trasy wynika z pola wysokości i prowadzenia kamery, nie z obróconych ścian.
- Solver jest PGS/sequential-impulse z warm startem kontaktów ścian, ale nie buduje dużego globalnego manifołdu wszystkich trójkątów; typowo rozwiązuje podłoże + do 6 kolejnych kontaktów ścian w podkroku.
- PBR ma GGX, dwa kaskadowe shadow mapy, analityczne odbicie nieba, SSAO-lite, bloom, DOF-lite i velocity streak. Nie jest to pełne GTAO, ray tracing ani fizyczna refrakcja szkła.
- Fajerwerki i ślad są polem GPU, nie cząstkami bryłowymi; nie oddziałują zwrotnie z kulą.
- Platforma jest kinematycznym oscylatorem pionowym; reakcja kuli nie zmienia amplitudy platformy.
- Referencja Python odwzorowuje ten sam generator, ciągły profil wysokości, kontroler, swept-AABB CCD, tarcie, stan spadania i cykl kamery, lecz raster jest prosty i nie odwzorowuje shaderów PBR `.scr` piksel w piksel. Dla pokazania obowiązkowego wpadnięcia w 14.5 s referencja umieszcza zapadnię wcześniej na tej samej trasie niż runtime.

## Pięć miejsc ryzyka i zabezpieczenia

1. **NaN/Inf lub kontakt „od spodu” po wpadnięciu** — wszystkie stany kuli i planszy mają `finite()` guard; po wejściu w dziurę stan `falling` wyłącza kontakt z sąsiednim heightfieldem aż do teleportacji, więc kula nie jest wyrzucana przez spód podłogi.
2. **Tunelowanie przez ścianę** — swept sphere wyznacza TOI w rozszerzonym AABB; `v≤10 m/s`, `dt=1/480 s`, do 6 kolejnych zdarzeń i separacja 0.8 mm.
3. **Spirala akumulatora po przycięciu GPU** — klatka czasu jest clampowana do 100 ms, cap wynosi 24 podkroki, a nadmiar po capie jest odrzucany.
4. **Jitter/eksplozja na rampie, zakręcie i styku podłoga–ściana** — baza wysokości jest C0-ciągła przez wspólne wierzchołki i bilinear; ostre stopnie są osobnym AABB; slop 2.5 mm, Baumgarte 0.18 i warm start działa tylko wewnątrz 4 mm powłoki.
5. **Utrata urządzenia / blokada sesji** — `DXGI_ERROR_DEVICE_REMOVED/RESET` przebudowuje zasoby renderera; `WTS_SESSION_LOCK` oraz utrata aktywności pauzują akumulator, więc po wznowieniu nie ma wielkiego skoku czasu.

## Ostrzeżenia

`.scr` jest normalnym programem wykonywalnym Windows. Niepodpisany plik może zostać zatrzymany przez SmartScreen lub antywirusa; instaluj tylko asset z wydań tego repozytorium i porównuj SHA-256. Osoby wrażliwe na intensywny ruch powinny włączyć **Tryb spokojny**.

## Kryteria odbioru

- [x] Brak NaN/Inf w referencji; native ma guardy i `/test` CI. `dt=1/480 s`, limity prędkości i penetracji są jawne.
- [x] Bilans referencji: residual ostatniego ciągłego segmentu 1.02%; teleport jest jawnie wyłączony z bilansu jako zdarzenie niekonserwatywne.
- [~] Zachowanie autonomiczne ma watchdog, regenerację i brak alokacji w pętli; CI wykonuje wieloseedowy test fizyki, ale wielogodzinny test renderera na prawdziwym pulpicie Windows nie jest uczciwie deklarowany jako wykonany.
- [x] Przejście 2D→3D używa tej samej sceny, jednej kuli i ciągłej kamery; zmieniają się stany sprężyn projekcji/ścian, bez cięcia.
- [x] Ściany używają CCD; `/test` sprawdza powłokę kontaktową, lokalny wieloseedowy test 8×60 s ma zero nakładania >8 mm i maksymalną penetrację podłoża 8.73 mm, a referencja wykonała 12 odbić bez przejścia przez ścianę.
- [x] Każdy labirynt powstaje ze spójnego drzewa, dostaje pętle, a A* musi znaleźć trasę przed uruchomieniem cyklu.
- [x] Toczenie wynika z `v`, `ω`, Coulomba i kwaternionu; wzór na kuli jedynie wizualizuje jej obrót.
- [x] Bump/dip/step/rail/ramp/platform zmieniają `h(x,y,t)` i normalną kontaktu, więc zmieniają tor.
- [x] Budowa `.scr`, instalacja oraz `/s /c /p` są zaimplementowane; Windows CI kompiluje Release.
- [x] Repo zawiera źródła, README, workflow, referencję, screenshot i GIF 50 fps.
- [x] GIF pochodzi z wykonanego przebiegu CPU; skrypt przerwie się błędem, jeśli nie naliczy co najmniej 3 odbić i 1 teleportacji przez dziurę.

## Licencja i wkład

MIT. Poprawki najlepiej składać jako małe PR-y z opisem wpływu na stabilność `dt`, CCD albo budżet GPU; zmiana fizyki powinna aktualizować referencję i jej metryki.

## Linki

- GIF raw: https://raw.githubusercontent.com/codemonkey2137/wygaszacze/main/MazeBallSaver/docs/previews/maze-ball.gif
- źródła całej kolekcji ZIP: https://github.com/codemonkey2137/wygaszacze/archive/refs/heads/main.zip
- projekt w kolekcji: https://github.com/codemonkey2137/wygaszacze/tree/main/MazeBallSaver
