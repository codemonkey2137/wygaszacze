# PaintMixSaver — Impasto
Autonomiczny wygaszacz Windows: gęsta farba na palecie, mieszana nożem, szpachlą i pędzlem; bez zegara.

## Podgląd
<img src="docs/previews/paint-mixing.gif" width="480" alt="CPU paint mixing">

Podgląd z referencyjnej symulacji CPU, nie nagranie .scr.

## Pobierz
[Artefakty kompilacji Windows](https://github.com/codemonkey2137/wygaszacze/actions/workflows/paintmix.yml).
Po opublikowaniu tagu `paintmix-v1.0.0`: [PaintMixSaver.scr](https://github.com/codemonkey2137/wygaszacze/releases/download/paintmix-v1.0.0/PaintMixSaver.scr) i [SHA256SUMS.txt](https://github.com/codemonkey2137/wygaszacze/releases/download/paintmix-v1.0.0/SHA256SUMS.txt). Linki tagu nie działają przed wydaniem. Używamy tagu projektu zamiast globalnego latest, ponieważ to monorepo.

## Instalacja
Prawy przycisk na pliku .scr → Zainstaluj. Alternatywnie `scripts/install.ps1 -Source C:\ścieżka\PaintMixSaver.scr` w 64-bitowym PowerShell administratora. `scripts/uninstall.ps1` usuwa wyłącznie PaintMixSaver i wyłącza go, jeżeli był wybrany. `/s` pełny ekran, `/c` konfiguracja, `/p HWND` podgląd, `/cc` test D3D11 bez okna. Formy z dwukropkiem są akceptowane. Brak argumentu = `/c`.

## Wymagania
Windows 10/11 x64, D3D11 FL11_0; fallback WARP. Visual Studio 2022 i CMake do budowy. 60 FPS oraz 30 FPS na baterii to cele, nie potwierdzone pomiary. 12/24h i sekundy celowo nie występują, gdyż nie ma zegara.

## Fizyka
Jednostki: szerokość palety = 1, wysokość umowna, sekundy; wartości nie są skalibrowane w Pa. Siatki 256/512/1024, dt=1/120 s. Masy `q_k=h*c_k`; objętość `sum(q)*dx²`.

| Model | Równanie / parametry | Stabilność / zachowanie |
|---|---|---|
| Ciśnienie | p=.22h-.012 Lap_grid(h)+.8 C | dyskretny Laplacian z sąsiadem odbitym; brak kalibracji kapilarnej |
| Reologia | F=-grad p+800 C v_tool; tau=.024 h norm(F); tau_y=min(1.4,.18+.04 age/h); u=.65h (max(tau-tau_y,0)/2.8)^(1/.65) F/norm(F) | dokładny próg, n=.65; model uśredniony, nie pełne rozwiązanie profilu HB. Olej mnoży próg i K przez 1.35 |
| Transport | f_ij=.5 (u_i+u_j) dt/dx; F_k=f_ij q_donor | cztery ściany, każda <=.2; suma odpływów <=.8; dodatniość i masa poza źródłami/odpływami |
| Wiek | transport age*h, następnie +dt*h | wiek rośnie, farba nie paruje |
| Wyciskanie | +dt*10 exp(-1.8 r²), r=odległość/.045, r²<6 | jawne źródło pigmentu; różne stany dopływu i mieszania |
| Narzędzia | ciśnienie wzdłuż krawędzi i 41 wąskich kontaktów; PD a=28(target-x)-8v, jerk<=36, v<=.75 | narzędzia sterują strumieniem, nie kolorem; brak 3D adhezji i nitek |
| Sprzątanie | -q min(.9,dt*22*Cclean) wzdłuż skrobaka co 900s | jawny odpływ; resztki mogą pozostać |
| Kolor | 6 pasm, K=∑cKk, S=1; a=1+K/S,b=sqrt(a²−1), r=1/(a+b), z=exp(-2b*4h), R=r(1−z)/(1−r²z), T=(1−r²)sqrt(z)/(1−r²z); Rsubstr=R+.85 T²/(1−.85R) | syntetyczne widma, przybliżona integracja RGB; nie mieszanie RGB |
| Relief | gradient h, przybliżone samoocienienie, GGX i Fresnel .045; roughness .18–.32 | rowki są zmianą h; brak POM, fizycznej GO, ACES, pełnego area light |

CFL<=.2 na każdej osi; dodatniość wynika z maksymalnie czterech odpływów. To nie jest dowód stabilności pełnej lubrykacji czwartego rzędu. Limit prędkości modyfikuje fizykę. Wybór upwind zamiast BFECC: gwarantuje zachowanie i dodatniość, ale zwiększa dyfuzję numeryczną. Brzegi mają zerowy strumień normalny; brak ścisłego warunku no-slip tangencjalnego. Brak osobnej adhezji, neckingu i transportu 3D na narzędziu. GPU awaryjne wyzerowanie nieskończonej komórki narusza masę; test CPU bez takich zdarzeń. CPU i GPU współdzielą równania; CPU używa float64, renderuje narzędzia 2D i nie symuluje 900-sekundowego cyklu w krótkim GIF.

## Konfiguracja
HKCU\Software\PaintMixSaver: Quality (0–2), Tempo (25–150), Palette (0–2), Material (0–1), Calm (0–1), AutoQuality (0–1). PD wybiera punkty zadane, bez tweenów stanu farby. Jakość zmienia siatkę blokowym uśrednianiem/kopiowaniem zachowując integralną masę. Histereza 2/8 okien 60 klatek. Bez interakcji myszy poza wyjściem. Zmiany jasności globalnej ±5%/300s i przesunięcie do 20 pikseli; brak formalnego testu częstotliwości błysków od refleksów.

## Budowanie
```powershell
cd PaintMixSaver
powershell -NoProfile -ExecutionPolicy Bypass -File scripts/build.ps1
```
Wynik `build/Release/PaintMixSaver.scr`, `SHA256SUMS.txt`. D3D test `/cc` sprawdza skończoność i obecność pigmentów po 240 krokach; nie jest testem interfejsu. CPU: `pip install -r reference/requirements.txt`, `python reference/make_preview.py --n 192 --frames 280`. Wyniki: `docs/previews/measurements.json`. W monorepo workflow aktywny w `.github/workflows/paintmix.yml`; kopia w projekcie. Tag dopiero po weryfikacji:
```sh
git tag paintmix-v1.0.0
git push origin paintmix-v1.0.0
```

## Ostrzeżenia
SCR to niepodpisany program wykonywalny. SmartScreen lub AV mogą ostrzegać. Pobieraj tylko ze znanego repo i porównaj SHA256. Osoby wrażliwe na migotanie mogą włączyć tryb spokojny; bezpieczeństwo wzrokowe nie jest certyfikowane. Nie instaluj niezweryfikowanego pliku.

## Licencja i wkład
MIT, patrz LICENSE. Wkład: testy na Windows, pomiary reologii, poprawa transportu wysokiego rzędu, geometria narzędzi i optyka.
