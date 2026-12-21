# MateriumClock

Wygaszacz Windows `.scr`, w którym zegar HH:MM:SS powstaje wewnątrz dwunastu numerycznych modeli materii — od ferrofluidu i ciekłego metalu po lawę, kryształy, wyładowania i jedwab.

## Podgląd

<img src="docs/previews/ferrofluid.gif" width="480" alt="MateriumClock — referencyjna symulacja ferrofluidu">

**Podgląd z referencyjnej symulacji CPU, nie nagranie `.scr`.** Wszystkie GIF-y w `docs/previews/` są zapisywane z rzeczywistych klatek obliczonych przez `reference/make_preview.py`; nie są renderami ręcznymi ani podmienionymi filmami.

## Pobierz

- `.scr`: https://github.com/codemonkey2137/wygaszacze/releases/latest/download/MateriumClock.scr
- SHA-256: https://github.com/codemonkey2137/wygaszacze/releases/latest/download/SHA256SUMS.txt
- GIF ferrofluidu (raw): https://raw.githubusercontent.com/codemonkey2137/wygaszacze/main/MateriumClock/docs/previews/ferrofluid.gif
- źródła ZIP: https://github.com/codemonkey2137/wygaszacze/archive/refs/heads/main.zip

`SHA256SUMS.txt` jest generowany w CI i publikowany razem z `.scr`; nie jest ręcznie utrzymywany w drzewie źródeł. MateriumClock jest obecnie publikowany jako katalog kolekcji `codemonkey2137/wygaszacze`, dlatego link ZIP obejmuje całą kolekcję.

## Instalacja

Pobierz `MateriumClock.scr`, porównaj SHA-256, potem kliknij plik prawym przyciskiem i wybierz **Zainstaluj**. Alternatywnie skopiuj go do `C:\Windows\System32` — do tego drugiego sposobu Windows zwykle zażąda uprawnień administratora. Sam wygaszacz do działania nie wymaga podwyższonych uprawnień.

Bez kopiowania do katalogu systemowego można użyć `scripts/install.ps1`; skrypt instaluje plik w profilu użytkownika i ustawia `HKCU\Control Panel\Desktop\SCRNSAVE.EXE`. Odinstalowanie: `powershell -ExecutionPolicy Bypass -File scripts\uninstall.ps1`.

Parametry programu:

| Parametr | Działanie |
|---|---|
| `/s` | pełnoekranowy wygaszacz |
| `/c` lub `/c:HWND` | okno konfiguracji |
| `/p HWND` lub `/p:HWND` | podgląd jako dziecko okna Panelu sterowania |

## Wymagania

- Windows 10 lub Windows 11, x64.
- Direct3D 11, feature level **11_0** lub nowszy.
- Zalecany aktualny sterownik GPU producenta.
- Sprzętowy D3D11 jest używany w pierwszej kolejności; WARP jest awaryjnym fallbackiem i może być wyraźnie wolniejszy.
- Tryb `Ultra` używa siatki 512×512 RGBA16F; dla słabszego GPU zalecany jest 256×256.
- Shadery są prekompilowane podczas budowania i osadzone jako bytecode D3D11; `.scr` nie uruchamia `fxc` ani `D3DCompile` przy starcie.

## Fizyka

Natywny renderer jest stabilnym, interaktywnym modelem **2-D zredukowanym do siatki**. Nie udaje pełnego solvera tam, gdzie go nie ma: przy zjawiskach wymagających geometrii 3-D, kontaktu brył albo pełnego MPM/FEM tabela jawnie podaje zastosowane przybliżenie. Jednostki `gu` oznaczają komórki siatki (grid units); czas solvera jest w sekundach. Krok jest stały: 1/120 s, a w trybie spokojnym 1/90 s; liczba podkroków ma limit, aby nie wpaść w spiralę opóźnienia.

| Materiał | Równanie / schemat użyty w `.scr` | Najważniejsze parametry | Warunek stabilności / ograniczenie | Co zachowuje | Przybliżenie |
|---|---|---|---|---|---|
| Ferrofluid | zredukowany Cahn–Hilliard `∂c/∂t ≈ M[(1-6c+6c²)∇²c - κ∇⁴c] + S_B`; ruch `dv/dt = χ∇|B|² - γv`; trzy wirujące źródła pola + elektromagnesy cyfr | `M=0.52 gu²/s`, `κ=0.72 gu²`, `χ=0.32`, `γ=1.8 s⁻¹`, `S_B≤0.006 s⁻¹` | stały `dt≤1/90 s`, bi-laplasjan z 5-punktowego laplasjanu, clamp pól | separację faz, ograniczoną masę pola i ciągłą odpowiedź magnetyczną | pominięto człon `f″(c)|∇c|²` w `∇²f′(c)`; Rosensweig 3-D jest reprezentowany odpowiedzią pola i shadingiem, nie pełną wolną powierzchnią SPH |
| Gal / ciekły metal | relaksacja kapilarna `∂h/∂t=M_ox(σ∇²h + A(c_clock-h))`; `M_ox=1/(1+10 o)`; skórka `do/dt=k_i|∇h|(1-o)-k_r o` | `σ*=0.42 gu²/s`, `k_i=.13 s⁻¹`, `k_r=.012 s⁻¹` | jawna dyfuzja, `dt≤1/90 s` | krople pozostają zwarte przez silną krzywiznę | model wysokościowy zamiast pełnego Navier–Stokesa i rzeczywistej chemii tlenku galu |
| Miód / smoła | lepkość `η(T)=exp[3.2(1-T)]`; adwekcja w dół, dyfuzja lepkościowa i źródło strugi skanujące kształt cyfr | `g*=.36 gu/s²`, zakres `η*=1…24.5`, chłodzenie `.07 s⁻¹` | Courant ograniczony przez stały krok i małą prędkość adwekcji | dodatniość objętości pola po clampie | liquid-rope coiling i Plateau–Rayleigh są zredukowane do wyboczenia strugi/krzywizny, nie pełnego solvera smukłej strugi |
| Piasek kinetyczny / śnieg | relaksacja tylko gdy `|∇h|>tan φ`; `∂h/∂t∝max(0,|∇h|-tanφ)∇²h`; zagęszczanie pod stemplem | `tanφ=.62` (`φ≈31.8°`), szybkość zsuwu `2.2 s⁻¹` | próg zbocza + stały krok | kąt usypu i trwałe odkształcenie stempla | to stabilny model powierzchniowy Drucker–Prager-like, **nie pełny MPM Klar 2016**; topnienie śniegu jest reprezentowane polem zagęszczenia |
| Żel / galareta | Kelvin–Voigt / małe odkształcenia: `u_tt = k(u_target-u)+c²∇²u-γu_t+I_sec` | `k=24 s⁻²`, `c²=8 gu²/s²`, `γ=5.2 s⁻¹` | tłumiony solver falowy, `dt≤1/90 s` | energia jest ograniczana przez tłumienie | małoodkształceniowy surrogate Neo-Hookeana, bez pełnego FEM/MPM i samokontaktu |
| Topione szkło | `η(T)=exp[5.5(0.72-T)]`; mobilność `1/(1+η)`; `T_t=α∇²T-k(T-T_env)+Q`; pęcherz cyfr przez pole potencjału | `α=.10 gu²/s`, `k=.055 s⁻¹`, `T_env=.28` | mobilność maleje wykładniczo przy chłodzeniu | zastyganie i pamięć kształtu jakościowo | naprężenia są estymowane z gradientu T; polaryzacyjne barwy są optycznym odwzorowaniem tego proxy |
| Piana mydlana | faza `c_t=.50∇²c-.34c(1-c)(1-2c)+p_clock`; grubość filmu: drenaż + dyfuzja | drenaż `.10 gu/s`, dyfuzja filmu `.085 gu²/s` | clamp `c,t∈[0,1]`, stały krok | koarsening jakościowy, drenaż | prawa Plateau są odwzorowane przez relaksację krzywizny 2-D; brak jawnej topologii piany 3-D |
| Oobleck | model Wyart–Cates-like: `J=clamp[(γ̇-0.40)2.8]`, `η=.75+8.25J`; wymuszenie głośnika w polu cyfr | napęd `7 Hz`, `η*=.75…9`, próg `γ̇*=.40 s⁻¹` | tłumienie wykładnicze `exp(-ηdt)` | lokalne usztywnienie po przekroczeniu ścinania | front jammingu jest polem ciągłym, bez ziarnistej mikrostruktury |
| Lawa z skorupą | `M(T)=1/[1+30C(T)]`, `C=clamp[(.55-T)4]`; `T_t=.10∇²T-.045(T-.24)+Q_crack` | `T_env=.24`, próg skorupy `.55`, kontrast mobilności `30×` | mała mobilność skorupy stabilizuje przepływ | trwałą zimną skorupę i gorące szczeliny | pękanie to pole termiczne/krzywizna, nie osobne bryły sztywne |
| Kryształy | phase-field: `φ_t=.72 a(θ)²∇²φ+2.8φ(1-φ)(φ-.46+.70u)+S`; `a(θ)=1+.28cos(6θ)` | anizotropia `.28`, supersaturacja `u₀=.82` | `dt≤1/90 s`, clamp `φ,u∈[0,1]` | sześciokrotną anizotropię i zużycie supersaturacji | zredukowany model dendrytyczny Karmy/Kobayashi; bez transportu pary 3-D |
| Wyładowania | trzy iteracje Jacobiego dla `∇²V=0`; wzrost kanału gdy `|∇V|>E_c`, waga DBM + deterministyczne zaburzenie siatki | `E_c=.52*`, wzrost `3.2 s⁻¹`, zanik `.08 s⁻¹` | potencjał relaksowany iteracyjnie, kanał `∈[0,1]` | kanały rosną wzdłuż pola i elektrody cyfr | DBM 2-D; deterministyczny hash zastępuje losowanie, bloom jest wyłącznie etapem renderingu |
| Tkanina / jedwab | tłumione równanie wysokościowe `h_tt=k(c_clock)∇²h-2.7h_t+f_w`; wiatr z dywergencjo-wolnej funkcji strumienia | `k=8.5…21 gu²/s²`, `γ=2.7 s⁻¹` | ograniczona amplituda i stały krok | ciągłość powierzchni, haft ma większą sztywność | **nie pełny XPBD**: brak jawnych więzów rozciągania/ścinania i self-collision; to model height-field do stabilnego SCR |

Referencja CPU używa tych samych idei równań, ale niższej siatki 160×90 i niezależnej implementacji NumPy. Ma służyć do regresji jakościowej i generowania podglądów, nie do bitowej walidacji GPU.

## Konfiguracja

`MateriumClock.scr /c` otwiera okno z trzema ustawieniami:

- **Materiał** — 12 trybów lub Auto; Auto zmienia model co 30 sekund.
- **Jakość** — 192², 256², 384² lub 512².
- **Tryb spokojny** — ogranicza amplitudę impulsów ferrofluidu, ooblecku, lawy i wyładowań oraz pracuje krokiem 1/90 s.

Klucze rejestru użytkownika:

| Klucz | Typ | Zakres |
|---|---|---|
| `HKCU\Software\MateriumClock\Material` | DWORD | `0..11`, `12=Auto` |
| `HKCU\Software\MateriumClock\Quality` | DWORD | `0..3` |
| `HKCU\Software\MateriumClock\Calm` | DWORD | `0/1` |

## Budowanie ze źródeł

Wymagane: Visual Studio 2022 z **Desktop development with C++**, Windows 10/11 SDK zawierający `fxc.exe`, CMake 3.24+ i Python 3.

```powershell
git clone https://github.com/codemonkey2137/wygaszacze.git
cd wygaszacze\MateriumClock
powershell -ExecutionPolicy Bypass -File scripts\build.ps1
```

Równoważnie ręcznie:

```powershell
cmake -S . -B build -A x64
cmake --build build --config Release --parallel
Copy-Item build\Release\MateriumClock.exe build\Release\MateriumClock.scr
Get-FileHash build\Release\MateriumClock.scr -Algorithm SHA256
```

Generacja wszystkich podglądów CPU:

```powershell
py -m pip install -r reference\requirements.txt
py reference\make_preview.py
```

CMake kompiluje `InitCS`, **12 osobnych wariantów `SimCS`** (`MATERIAL_MODE=0..11`), `VSMain` i `PSMain` przez `fxc /O1`. `scripts/embed_shaders.py` osadza gotowy bytecode CSO w `.exe/.scr`, więc wydany `MateriumClock.scr` nie potrzebuje osobnych plików shaderów ani kompilatora HLSL przy uruchomieniu.

## Ostrzeżenia

`.scr` jest wykonywalnym programem Windows. Niepodpisany plik może wywołać SmartScreen albo alarm heurystyczny antywirusa; instaluj wyłącznie asset z **Releases tego repozytorium** i porównaj jego SHA-256 z `SHA256SUMS.txt`. Nie wyłączaj ochrony systemu „bo antywirus marudzi” — to porada godna karczemnego medyka po trzecim wiadrze gorzałki.

Tryb wyładowań oraz gwałtowne zmiany sekund mogą być nieprzyjemne dla osób wrażliwych na migotanie. Włącz **Tryb spokojny**; redukuje amplitudę i jasność impulsów.

## Wszystkie tryby

| Tryb | Miniatura CPU | Plik GIF |
|---|---|---|
| Ferrofluid | <img src="docs/previews/ferrofluid.gif" width="160" alt="Ferrofluid"> | `docs/previews/ferrofluid.gif` |
| Gal / ciekły metal | <img src="docs/previews/gallium.gif" width="160" alt="Gallium"> | `docs/previews/gallium.gif` |
| Miód / smoła | <img src="docs/previews/honey.gif" width="160" alt="Honey"> | `docs/previews/honey.gif` |
| Piasek / śnieg | <img src="docs/previews/sand-snow.gif" width="160" alt="Sand and snow"> | `docs/previews/sand-snow.gif` |
| Żel | <img src="docs/previews/gel.gif" width="160" alt="Gel"> | `docs/previews/gel.gif` |
| Topione szkło | <img src="docs/previews/molten-glass.gif" width="160" alt="Molten glass"> | `docs/previews/molten-glass.gif` |
| Piana mydlana | <img src="docs/previews/soap-foam.gif" width="160" alt="Soap foam"> | `docs/previews/soap-foam.gif` |
| Oobleck | <img src="docs/previews/oobleck.gif" width="160" alt="Oobleck"> | `docs/previews/oobleck.gif` |
| Lawa | <img src="docs/previews/lava.gif" width="160" alt="Lava"> | `docs/previews/lava.gif` |
| Kryształy | <img src="docs/previews/crystals.gif" width="160" alt="Crystals"> | `docs/previews/crystals.gif` |
| Wyładowania | <img src="docs/previews/electric.gif" width="160" alt="Electric discharge"> | `docs/previews/electric.gif` |
| Tkanina / jedwab | <img src="docs/previews/silk.gif" width="160" alt="Silk"> | `docs/previews/silk.gif` |

## Licencja, autor, wkład

Kod: MIT — patrz `LICENSE`. Autor repozytorium: **codemonkey2137**. Zgłoszenia błędów i pull requesty są mile widziane; zasady, testy i wymóg niewklejania fałszywych podglądów opisuje `CONTRIBUTING.md`.
