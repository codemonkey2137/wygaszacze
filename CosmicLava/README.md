# COSMIC LAVA — Materia z drugiej strony

[**Pobierz CosmicLava.scr**](https://github.com/codemonkey2137/wygaszacze/releases/download/cosmic-lava-v0.1/CosmicLava.scr) · [Status budowy](https://github.com/codemonkey2137/wygaszacze/actions/workflows/cosmic-lava-build.yml)

![Animacja rzeczywistej referencji CPU](preview/cosmic_lava.gif)

Pliki zostaną wygenerowane po udanej kompilacji i symulacji. Poniższe wyniki dotyczą wcześniejszego przebiegu CPU; nowe wyniki są publikowane w preview/measurements.json.

## Plan (18 kroków)

1. C++20 i D3D11: natywny host Win32 bez środowiska .NET.
2. Obsługa /s, /c, /p i monitorów.
3. Rejestr HKCU, DPI, zasilanie i sesja.
4. Siatka faz X, Y, E oraz entalpia H.
5. SDF kolumny i warunki brzegowe.
6. Cahn–Hilliard i strumienie zachowawcze.
7. Konwekcja Boussinesqa i topnienie.
8. Lepkość temperaturowa i prędkość MAC.
9. Projekcja ciśnienia i diagnostyka.
10. A: nierecyproczne potencjały, widmo.
11. B: nieparzysta lepkość, test pracy.
12. C: leapfrog, Poisson, soczewkowanie.
13. D: tensor FENE-P i ogranicznik śladu.
14. Potencjał SDF cyfr, regulator PI.
15. Optyka transmisyjna, emisja, szkło, bloom.
16. Sterowanie jakością i odtwarzanie urządzenia.
17. Referencja CPU, pomiary, GIF.
18. Kompilacja C++ i wszystkich wejść HLSL, publikacja SCR.

## Stan wydania
Źródła eksperymentalnego wygaszacza Windows i referencja CPU. Kompilacja CI i publikacja są skonfigurowane; aktualny status należy sprawdzić w odnośniku powyżej. Uruchomienie na fizycznym Windows nie zostało potwierdzone. W kontenerze nie ma Windows SDK, MSVC, FXC, sterownika D3D11 ani GTX 1650. Pliki źródłowe są kompletne w sensie dostarczonych funkcji, ale nie mają potwierdzenia kompilacji ani wydajności GPU. Nie należy traktować tego wydania jako spełnienia całej specyfikacji.

## Budowa na Windows 10/11
1. Zainstaluj Visual Studio 2022 Build Tools z pakietem Desktop development with C++ oraz Windows SDK. Otwórz `x64 Native Tools Command Prompt for VS 2022`.
2. W katalogu rozpakowanych źródeł wykonaj:
   `powershell -NoProfile -ExecutionPolicy Bypass -File build.ps1`
3. Skrypt tworzy shader_source.h z dostarczonego HLSL, następnie CosmicLava.exe i jego kopię CosmicLava.scr. HLSL kompiluje się przez D3DCompile przy uruchomieniu programu. W razie błędu kompilacji zapisuje `cosmic-shader-error.txt` w katalogu roboczym, o ile jest zapisywalny.
4. Testuj bez instalacji: `CosmicLava.scr /cc` (lub `.cc`), `CosmicLava.scr /c`, `CosmicLava.scr /s`. Tryb testowy zapisuje `cosmic-diagnostics.csv` w katalogu roboczym. `/p HWND` osadza w istniejącym oknie. `/s:HWND` rozpoznaje składnię, ale tryb pełnoekranowy nadal tworzy własne okna monitorów.
5. Instalacja: uruchom 64-bit PowerShell jako administrator; przejdź do katalogu i wykonaj `powershell -NoProfile -ExecutionPolicy Bypass -File install.ps1`. Skrypt kopiuje do System32 i otwiera okno ustawień wygaszacza. Wybierz CosmicLava. Możesz również użyć menu kontekstowego pliku SCR. Nie uruchamiaj niezaufanych plików SCR; są to pliki wykonywalne.
6. Odinstalowanie: wybierz inny wygaszacz i usuń `%SystemRoot%\System32\CosmicLava.scr` jako administrator. Konfiguracja pozostaje w `HKCU\Software\CosmicLavaSaver`.

## Model i jednostki
Jednostki znormalizowane: długość h=1 komórka, czas w sekundach, gęstość bazowa 1 jednostka masy/komórkę². T jest temperaturą znormalizowaną, entalpia jest na jednostkę powierzchni. Potencjał chemiczny w umownych jednostkach energii na masę. To nie są skalibrowane parametry rzeczywistej substancji.

- X,Y,E=1-X-Y. Energia swobodna F=Σ B c²(1-c)² + K/2 Σ|∇c|², B=.30, K=.32 (energia·komórka²/masę). Zredukowane potencjały μX=f'(X)-f'(E)-K(2ΔX+ΔY)+aY+Vc, μY=f'(Y)-f'(E)-K(2ΔY+ΔX)-aX+Vc. M=1.1 w jednostkach komórka²/(potencjał·s). Strumień skierowany X: dt[u(X_upwind−1/3)−M ΔμX]; analogicznie Y; E=−X−Y dla strumieni. Limiter skaluje wspólnie strumień do najwyżej .249 zasobu fazy na każdej z czterech ścian. Suma mas jest zachowana przez przeciwne znaki na sąsiadach; brak sztucznego renormalizowania po każdym kroku. Drobne wartości ujemne rzędu 4e−7 wynikają z FP32.
- dt=.025 s. Skalarne ograniczenie CH h⁴/(32 M K)=.088778 s; w zredukowanym układzie o maksymalnej wartości własnej 3 ostrzejsza granica .029593 s. To ograniczenie części biharmonicznej, nie dowód stabilności wszystkich sprzężeń. Brackbill dla przyjętego σ=.18, ρ=1: .940316 s. σ jest niezależnym parametrem diagnostycznym, nie zmierzonym napięciem z profilu interfejsu. CFL=dt max(|u|+|v|)/h, zaobserwowany .108631; próg .8. GPU ma próg diagnostyczny, bez potwierdzonego pomiaru.
- H=T+L(X+Y) clamp((T−.35)/.30,0,1), L=.38 (entalpia na jednostkę fazy), Tm=.50, zakres topnienia .35–.65. Przewodzenie .35 komórka²/s, ciepło z grzałki i chłodnicy wprost w bilansie; transport entalpii konserwatywnym strumieniem. Boussinesq w osi y skierowanej w dół: −3.2(X+Y)(T−Tm), przyspieszenie w komórkach/s². Lepkość ν=.24[1+2w exp(clamp(3(Tm−T),−2,2))] komórka²/s. Przy maksymalnym zimnie jawna granica dyfuzji może być przekroczona; praktyczny ogranicznik prędkości i diagnostyka nie zastępują dowodu stabilności. Prędkość na wschodniej i południowej ścianie (MAC w teksturze RG); adwekcja biliniowa pół-Lagrange'a, nie BFECC. Projekcja: Δp=div u*, u=u*−∇p. Nieprzenikalność normalna, brak pełnego warunku no-slip dla stycznej. CPU: dokładny rozkład LU rzadkiego operatora z ustaloną stałą ciśnienia; GPU: przybliżony V-cycle Jacobi, niezweryfikowany.
- A: a=.11 (potencjał chemiczny na jednostkę stężenia), zakres GPU 0–.2. Sprzężenie antysymetryczne nie wynika z jednej energii swobodnej; łamie wzajemność gradientowego prawa konstytutywnego, nie jest dosłownym dowodem złamania zasady Newtona dla punktowych sił mechanicznych. Zachowuje osobne masy. Wymaga interpretacji aktywnego zasilania; brak jawnego zbiornika paliwa. `linear_stability.py` liczy liniowe widmo wokół średniej. Dla tej średniej ślad nie zeruje się dla q>=0, więc brak progu Hopfa w tym przybliżeniu. Minimalny próg pojawienia się pary zespolonej wynosi ok. .074855; nie jest to próg Hopfa. Nie potwierdzono polowania w nieliniowym eksperymencie porównawczym.
- B: w 2D nieściśliwym D_ij=(∂i uj+∂j ui)/2, J=[[0,1],[-1,0]], σ^o=ηo(JD−DJ). σ^o:D=0 przez cykliczność śladu. Dla stałego ηo siła jest równoważna ηo J Δu z dokładnością do gradientu w ciśnieniu, a w 2D jednorodnym może zostać wchłonięta w ciśnienie. W kodzie dyskretny odpowiednik na wspólnym grafie DOF F_o=ηo J L u, ηo=.20 komórka²/s. L=Lᵀ, Jᵀ=−J, więc uᵀJL u=0. Pomiar chwilowej pracy: 4.70e−8. Jawny Euler może jednak dodać energię rzędu dt²||F_o||², zatem nie jest to bezwarunkowo energetycznie neutralny integrator. Nie wprowadzono przestrzennie zmiennego pełnego tensora ani bezstratnego integratora Cayleya.
- C: leapfrog, a_i=2200 Σ m_j (r_j−r_i)/(||r_j−r_i||²+9²)^(3/2), współczynnik w jednostkach komórka³/(masa·s²). Gaussowska gęstość ukrytych ciał, ΔΦ=55(ρd−średnia) na CPU (periodyczny FFT), GPU ΔΦ=55ρd z zerową wartością poza siatką (multigrid). Siła −w∇Φ, odchylenie optyczne proporcjonalne do ∇Φ, pływy wynikają z gradientu siły. Masa ciał stała, brak wzajemnego sprzężenia płyn–ciała i pełnego bilansu energii grawitacyjnej. Odbicie na granicy ogranicza ruch.
- D: przybliżony FENE-P, λ=4 s, L²=12, f=(L²−2)/(L²−tr C), C'=(I+dt∇u)C(I+dt∇u)ᵀ, Cnew=(C'+kI)/(1+kf), k=dt(1/λ+2E). Dodatni tensor zachowywany przez kongruencję i relaksację (poza błędami zaokrągleń), ślad ≤11.5. Sprężysta siła przybliżona przez .055w div C; brak dokładnej konserwatywnej wymiany energii sprężystej i kinetycznej. Nie użyto log-conformation.
- E: metryki zakrzywionej przestrzeni nie zaimplementowano.
- Zegar: SDF cyfr, Vc=G tanh(SDF/4), G∈[1,6], regulator PI G=clamp(2.8+3(0.7−r)+.6I,1,6), I∈[−2,2]. Co sekundę zmienia się wyłącznie maska; stan faz pozostaje. Cyfry w trzech wierszach zamiast dwukropków. Wysoka korelacja globalna nie dowodzi rozpoznania zmieniającej się cyfry sekund. CPU mierzy korelację całej maski; GPU odczytuje stan co 10 podkroków. Początkowa maska jest zasiana w polu jako warunek początkowy.
- Optyka: Beer–Lambert, emisja zależna od T, normalne z modelowanej grubości √(X+Y), odbicie brzegowe, przybliżona irydescencja, refrakcja i pięć poziomów bloom, ACES, statyczne ziarno. CPU używa deterministycznego szumu tła 2D, GPU fBm 3D. Szum nie steruje fizyką. Brak ray tracingu, dokładnej geometrii 3D, pełnego Fresnela dielektrycznego i paralaksy myszy. GPU redukuje tempo przy wyłączonych animacjach systemowych; skokowa zmiana przesunięcia/jasności co 5 minut, nie płynna.

## Referencja i powtarzalność
`python -m pip install -r requirements.txt` następnie `python reference.py --out ./run`.
Skrypt używa fontu DejaVu Sans Mono Bold z Linuksa; na innym systemie zmień ścieżkę w funkcji clockmask. `python linear_stability.py` odczytuje dostarczony measurements.json. GIF: 300 rzeczywiście obliczonych klatek, 20 fps, 15 s, 480×640, 3 427 735 bajtów. Włączone A–D. Pomiary w measurements.json; czas obejmuje JIT. Render nie jest identyczny z GPU. Ciśnienie CPU zostało zmienione na LU po niestabilności pierwszej próby multigrid; zachowane funkcje multigrid służą wyłącznie do dalszych eksperymentów i nie są wywoływane w pomiarze.

## Ograniczenia natywne
Brak potwierdzenia kompilacji, 60 FPS, działania System32, podglądu HWND oraz GPU. Automatyczna redukcja jakości w dół restartuje stan (i nie skaluje w górę); brak zachowującego masę resamplingu. Jednostki zależą od rozdzielczości, więc zachowanie nie jest identyczne pomiędzy profilami. Diagnostyka GPU nie liczy pełnego bilansu energii, nie gwarantuje rezyduum 1e-4. WARP może działać bardzo wolno. Nie ma gwarancji fotorealizmu ani stabilności długookresowej. Wyniki CPU nie są wynikami Windows.
