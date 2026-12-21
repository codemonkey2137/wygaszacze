# MateriaLab — Zegar z materii

12 odrębnych modeli fizycznych we wspólnym natywnym programie Windows C++20. CosmicLava pozostaje osobnym projektem. To prototyp 2D/2.5D, nie fotorealistyczna implementacja pełnych modeli 3D. Render CPU/GDI, nie Direct3D compute. Siatka 192×108, krok 1/120 s; czas symulacji może zwolnić na słabym CPU. Każdy materiał ma osobne zachowanie, nie jest tylko paletą jednego efektu.

## Budowa i użycie

W x64 Native Tools Command Prompt for VS 2022:
```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File build.ps1
```
W out powstają MateriaLab.scr (wybór materiału w /c) oraz 12 plików SCR o nazwach materiałów. Każdy plik jest tą samą binarką z wyborem modelu według nazwy pliku. /s pełny ekran, /p HWND podgląd, /c konfiguracja. Brak argumentu = /c. Monitorów może być wiele (wspólny stan fizyczny). Install.ps1 kopiuje wszystkie 13 plików do System32 z uprawnieniami administratora. Test.exe przyjmuje liczbę kroków oraz opcjonalny katalog istniejący na migawki PPM. Test jest diagnostyką skończoności, zmiany obrazu i dryfu masy w trzech modelach; nie weryfikuje pełnej zgodności z fizyką.

## Modele i ograniczenia
Parametry w jednostkach siatkowych, a nie skalibrowanych SI. Wymuszenia zegara i środowiska dostarczają energii; żaden model nie gwarantuje zachowania pełnej energii.

| Materiał | Implementacja | Braki względem docelowego modelu |
|---|---|---|
| Ferrofluid | Dipole B=(3r(m·r)/r²−m)C/r³, ciśnienie B², zachowawcze równanie amplitudowe o skończonej długości fali | Niepełna magnetohydrodynamika, brak 3D Rosensweiga i pola elektromagnesów z rzeczywistej geometrii |
| Gallium | Cahn–Hilliard, wysoka kara gradientu, mobilność zależna od pola tlenku, energia przy brzegu | Nie ma dokładnego kąta zwilżania ani mechaniki elastycznej skóry tlenkowej |
| Honey | Węzły strugi 3D, grawitacja, ograniczenia długości i zginania, Arrhenius, kontakt z płytą, przerwanie przy rozciągnięciu | Niepełna hydrodynamika zwijania strugi oraz niestabilność Plateau–Rayleigh; model iniekcji i odpływu |
| KineticSand | MLS-MPM/APIC, projekcja odkształcenia logarytmicznego z kohezją i zależnością od ciśnienia, plastyczna zmiana objętości | Przybliżony Drucker–Prager, brak kalibracji Klar i śniegu Stomakhin |
| Jelly | MLS-MPM, ściskalna energia Neo-Hookeana, tłumienie, ograniczenie deformacji | Niepełny Kelvin–Voigt; brak ścisłego kontaktu oddzielnych brył i impulsu od sekundy |
| MoltenGlass | Węzłowa struga, Arrhenius, radiacyjne T^4, zależność podatności od T | Brak 3D dmuchania bąbla i optyki naprężeń polaryzacyjnych |
| SoapFoam | Ciśnienie Laplace'a 1/R, transfer gazu w parach, drenaż i łączenie, granice power diagram, interferencja grubości | Nie ma dokładnego minimalizatora Plateau 3D, ani kąta 109,47° |
| Oobleck | Zmienna frakcja zakleszczenia zależna od ścinania, lepkość WC, wysokościowe równanie drgające | Brak 3D frontu jamowania oraz kolumn płynu rozwiązywanych Navier–Stokes |
| CrustedLava | Dyfuzja ciepła, chłodzenie T^4, udział skorupy i lokalne pękanie po przekroczeniu naprężenia | Nie ma płynu 3D, sztywnej mechaniki fragmentów i kalibrowanej emisji Plancka |
| SnowCrystals | Dyfuzja na sześciosąsiedztwie, przyłączanie pary i topnienie, zasilanie brzegowe | Przybliżony wzrost dendrytyczny, brak pełnego modelu Reitera/Karma–Kobayashi i sprzężenia termicznego |
| ElectricDischarge | Laplace, stochastyczny wzrost DBM ważony E² i potencjałem cyfr, zanik kanału, emisja i poświata | Przybliżony kierunek pola na granicy, brak mikroskopowej jonizacji i zbieżności Laplace'a do zadanego rezyduum |
| Silk | XPBD, sprężyny rozciągania/ścinania/zginania, kotwy, przestrzenna geometria trójkątów i haft UV | Uproszczone wiatry, brak przestrzennej samokolizji i modelu anizotropii jedwabiu |

## Bilans i stabilność
CH: strumień Fij=dt*M*(mu_i−mu_j), przenoszony w obu komórkach z przeciwnym znakiem, ograniczony do 24% dostępnej fazy. Ferrofluid ma człon k(∇²+k0²)², r<0. Test mierzy dryf masy. Gal ma mu=4c(1−c)(1−2c)−1.2∇²c−V. Mobilność na krawędzi jest symetryczna.
MPM: P F^T=G(FF^T−I)+K ln(J) I, transport APIC, ograniczona prędkość 30 komórek/s (CFL=0.125 dla h=2 i dt=1/120). Rzutowanie wartości osobliwych zapobiega nadmiernemu rozciągnięciu; wprowadza niefizyczną dyssypację. Brak pełnego dowodu stabilności naprężeń.
Piana: całkowita ilość gazu w parach zachowana, przy łączeniu gaz trafia do sąsiada. W strudze masa nie jest zamknięta (dopływ i usuwanie starych węzłów).
Kryształy: dyfuzja w parach, zmiana pary i fazy stałej jest przeciwna, zewnętrzne źródło pary na brzegu. Zegar zmienia wyłącznie warunki wymuszające z wyjątkiem haftu (UV) i zarodków.
XPBD: mnożniki liczone w każdym podkroku, zgodność zależna od podatności i dt. Nie jest to dowód zachowania energii.

## Status
Źródła eksperymentalne. Nie deklarujemy czytelności cyfr w 2 s, jakości fotograficznej ani 60 FPS na określonym GPU. Brak wbudowanego GIF; migawki PPM są rezultatem obliczeń testu. Wydanie Windows wymaga przejścia kompilacji i testów oraz testu UI na rzeczywistym Windows.
