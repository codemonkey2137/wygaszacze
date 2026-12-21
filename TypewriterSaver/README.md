# Nocturne 1954 — Maszyna do pisania

Autonomiczny wygaszacz Windows przedstawiający maszynę mechaniczną, która pisze własny tekst bez zegara.

<img src="docs/previews/typewriter.gif" width="480" alt="Referencja CPU">

Podgląd z referencyjnej symulacji CPU, nie nagranie .scr. 60 sekund obliczonego ruchu odtwarzane w 15 sekundach (4×); 300 próbek, GIF może scalić identyczne klatki. Animacja zostanie osadzona po ukończeniu CI.

## Pobierz

- [TypewriterSaver.scr](https://github.com/codemonkey2137/wygaszacze/releases/download/typewriter-v0.1.0/TypewriterSaver.scr)
- [SHA256SUMS.txt](https://github.com/codemonkey2137/wygaszacze/releases/download/typewriter-v0.1.0/SHA256SUMS.txt)
- [Status budowy](https://github.com/codemonkey2137/wygaszacze/actions/workflows/typewriter-build.yml)

Wydanie eksperymentalne. Linki do plików działają po sukcesie CI i wymagają dostępu do prywatnego repozytorium. Używamy stałego tagu projektu zamiast releases/latest, ponieważ kolekcja zawiera inne wygaszacze.

## Instalacja i wymagania

Windows 10/11 x64, D3D11 FL11_0. Prawy klik SCR → Zainstaluj. Można skopiować do System32 jako administrator (scripts/install.ps1). Odinstalowanie: wybierz inny wygaszacz i uruchom scripts/uninstall.ps1. Parametry /s, /c, /p HWND, /s:HWND, /c:HWND; brak argumentu = /c.

## Plan

1. Trzy stopnie swobody: klawisz, dźwignia, typebar.
2. Przechowywanie kąta i prędkości kątowej w tablicach.
3. Bezwładności i sprężyny w SI.
4. Siły momentowe od napędu i sprzężeń.
5. Tłumienie lepkie.
6. Stały krok 1/8000 s, Euler półjawny.
7. Impuls kontaktowy na ograniczniku.
8. Korekta przenikania i kontrola energii impulsu.
9. Zatrzask wychwytu z krokiem 2,54 mm.
10. Powrót karetki napędzany siłą.
11. Zdarzenie dzwonka przed marginesem.
12. Przesunięcie papieru o 4,23 mm na powrocie.
13. Zapis znaku wyłącznie po kontakcie.
14. Deterministyczny generator błędów i nadpisania.
15. Ograniczony bufor znaków na stronie.
16. Render przekrojowy GDI do tekstury RGBA, compute HLSL do obrazu.
17. Win32 /s /c /p, rejestr, pauza, odzyskanie D3D.
18. Referencja Python, GIF, test godzinny C++ w CI, publikacja SCR.

## Fizyka

| Model | Równanie / parametry | Ograniczenia |
|---|---|---|
| Napęd | I q'' = τ - D q' - k q + sprzężenia K(qj-qi); I = 2,5e-5 / 1,8e-5 / 4e-5 kg m²; D=.0018 N m s/rad; k=.11/.09/.13 N m/rad, K=.21/.32; τ=.38 N m do kontaktu lub .095 s | Trzy zastępcze oscylatory, nie pełne przeguby 3D. Typebar 12 g i .10 m odpowiada I≈4e-5 kg m² dla pręta. Pozostałe wartości przyjęte, nie zmierzone. |
| Stabilność | dt=.000125 s, max oszacowane ω=sqrt((.09+2(.21+.32))/1.8e-5)≈253 rad/s, dtω≈.032 <2 | Kryterium liniowej części sprężystej, nie dowód dla całego układu. |
| Kontakt | q=.83 rad, v+=-0.24 v-, E+=.0576 E- | Ogranicznik i impuls analityczny; nie solver warm-start wielu ciał. |
| Karetka | .65 kg; m x''=1.6-2.8 x' N, powrót m x''=-11-5 x'; krok .00254 m | Zatrzask zatrzymuje prędkość, brak zębów 3D i zapadek. |
| Papier / tusz | podawanie .00423 m na powrót, krycie min(1,Eimpact/.025 J) | Sztywna kartka i znaki rastrowe, bez XPBD, dyfuzji kapilarnej i przebicia. |
| Dzwonek | przy kolumnie 25 z 28, drgania tłumione, synteza 790/1327/2033 Hz | Częstotliwości założone, nie zmierzone. |
| Taśma | krok .001 m na pierwsze uderzenie | Licznik przesuwu; brak pola ekstrakcji tuszu i fizycznego przewijania. |

Pomiar referencji lokalnej: 480000 kroków, 72 kontakty, 2 powroty, 2 dzwonki, 1 literówka, 0 odbić wtórnych, E przed=.732743585 J, po=.042206031 J, strata=.690537555 J, max błąd prawa restytucji 1.09e-19 J, max penetracja po projekcji=0 rad, próba .00123445 rad. Nie jest to globalny bilans energii (napęd, zatrzask, tłumienie, reset strony). Wyniki nowego CI w docs/previews/metrics.json.

## Konfiguracja

HKCU\Software\TypewriterSaver: Rate 30–90, Quality 0–2 (480/720/960), Palette 0–1, Sound, Calm, TextFile (UTF-8 do 1 MiB). Tryb spokojny 30 znaków/min. Bez zegara, więc 12/24h i sekundy nie mają zastosowania. Znaki nowej linii i tabulatory są zastępowane spacją. Dźwięk domyślnie wyłączony.

## Budowa

Visual Studio Build Tools z C++, Windows SDK i CMake. W katalogu TypewriterSaver:

    powershell -ExecutionPolicy Bypass -File scripts/build.ps1

Wynik: build/Release/TypewriterSaver.scr oraz SHA256SUMS.txt.

Referencja Linux: pip install Pillow==11.3.0; python reference/make_preview.py --out docs/previews. Font DejaVu Sans Mono Bold z systemu. Test C++ w CI uruchamia model przez godzinę symulowaną, nie godzinę rzeczywistą.

## Przybliżenia i pięć ryzyk

Render jest stylizowanym przekrojem 2D, a nie fotorealistyczną symulacją makro, z proceduralnym ziar­nem i ACES. D3D11 compute odpowiada za prezentację, fizyka na CPU. Nie ma siatki XPBD, pełnego oświetlenia PBR/SSS, DOF, pól tuszu, wymiany papieru w 3D ani fizycznego ruchu kamery. Po zapełnieniu strony stan kartki jest zerowany. Brak Shift i pełnej obsługi akapitów, marginesów oraz pauz na myślenie. Klawisze są schematyczne. Dźwięk syntetyczny, bez sampli. Podwójne uderzenia dopuszczone przez model, ale nie wystąpiły w pomiarze. Brak testu GTX 1650.

1. NaN: kontrola skończoności i powrót do stanu bezpiecznego.
2. Niestabilność: dt i limit 400 podkroków/klatkę.
3. Tunelowanie: korekta do ogranicznika, pomiar overshoot.
4. Brak pamięci: stały bufor znaków i ponowne używanie DIB/tekstur.
5. Utrata D3D: odbudowanie urządzenia, WARP i limit trzech prób.

## Ostrzeżenia

SCR to wykonywalny, niepodpisany program. SmartScreen może ostrzegać. Pobieraj tylko z zaufanego wydania i weryfikuj SHA256. Spokojny tryb ogranicza ruch; bezpieczeństwo wzrokowe nie zostało zmierzone klinicznie.

## Licencja

MIT, zobacz LICENSE. Wkład: testy sprzętowe i udoskonalenia solvera mile widziane.
