$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$build = Join-Path $root 'build'
$out = Join-Path $root 'out'
cmake -S $root -B $build -A x64
cmake --build $build --config Release --parallel
New-Item -ItemType Directory -Force $out | Out-Null
Copy-Item (Join-Path $build 'Release\MazeBallSaver.exe') (Join-Path $out 'MazeBallSaver.scr') -Force
$hash = (Get-FileHash (Join-Path $out 'MazeBallSaver.scr') -Algorithm SHA256).Hash.ToLowerInvariant()
"$hash  MazeBallSaver.scr" | Set-Content -Encoding ascii (Join-Path $out 'SHA256SUMS.txt')
Write-Host "Gotowe: $out\MazeBallSaver.scr"
Get-Content (Join-Path $out 'SHA256SUMS.txt')
