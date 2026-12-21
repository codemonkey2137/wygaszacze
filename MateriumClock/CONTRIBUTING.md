# Contributing

1. Zmiany solvera muszą zachować stały krok i nie mogą wprowadzać NaN/Inf.
2. Nie nazywaj aproksymacji MPM/FEM/XPBD, jeśli kod faktycznie jej nie implementuje.
3. Po zmianie fizyki uruchom `python reference/make_preview.py` i sprawdź, czy wszystkie GIF-y są <10 MB.
4. Podglądy w `docs/previews` muszą pochodzić wyłącznie z `reference/make_preview.py`.
5. Na Windows zbuduj Release przez `scripts/build.ps1` i uruchom kolejno `MateriumClock.scr /c`, `/s` oraz `/p HWND` w panelu wygaszacza.
6. Nie commituj `.scr`, `.exe`, PDB ani `SHA256SUMS.txt`; binaria i sumy należą do Releases.
7. Pull request powinien opisać równanie, parametry, warunek stabilności i wpływ na wydajność.
