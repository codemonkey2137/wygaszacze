# Changelog

## 1.0.2 — 2026-12-21

- `SimCS` jest kompilowany osobno dla 12 materiałów przez `MATERIAL_MODE`, zamiast jako jeden monolityczny shader z 12 gałęziami.
- HLSL jest kompilowany przez `fxc` podczas budowania, a gotowy bytecode jest osadzany w `.scr`; start wygaszacza nie uruchamia już kompilatora shaderów.
- CI sprawdza komplet 15 plików CSO: `InitCS`, 12 × `SimCS`, `VSMain`, `PSMain`.
- Usunięto zależność uruchomieniową od `d3dcompiler` i ostrzeżenia MSVC przy identyfikatorach kontrolek Win32.
- Zweryfikowano pełny build Windows x64: 15/15 prekompilowanych shaderów, Release SCR i SHA256.

## 1.0.1 — 2026-12-21

- Ograniczono koszt kompilacji HLSL przy starcie z poziomu O3 do O1.
- Uproszczono rozwijanie maski 7-segmentowej do masek bitowych.
- Ferrofluid używa jawnego bi-laplasjanu w zredukowanym Cahn–Hilliardzie zamiast wielokrotnego zagnieżdżania maski zegara.
- CI waliduje `InitCS`, `SimCS`, `VSMain` i `PSMain` przez `fxc` z limitem czasu.

## 1.0.0 — 2026-12-21

- Pierwsze wydanie źródłowe MateriumClock.
- 12 modeli materiałów w jednym wygaszaczu D3D11.
- Obsługa `/s`, `/c`, `/p` i ustawień HKCU.
- Cztery rozdzielczości siatki oraz tryb spokojny.
- Referencja CPU NumPy/Pillow generująca rzeczywiste GIF-y i PNG.
- CI Windows: Release x64, stały asset `MateriumClock.scr`, SHA256SUMS i release po tagu `v*`.
