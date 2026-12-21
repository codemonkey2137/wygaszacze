$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
Set-Location $root
New-Item -ItemType Directory -Force out | Out-Null
cmake -S . -B build -A x64
cmake --build build --config Release --parallel
Copy-Item build\Release\LaciatyZegar.exe out\LaciatyZegar.scr -Force
$hash=(Get-FileHash out\LaciatyZegar.scr -Algorithm SHA256).Hash.ToLowerInvariant()
"$hash  LaciatyZegar.scr" | Set-Content -Encoding ascii out\SHA256SUMS.txt
Write-Host "Gotowe: $root\out\LaciatyZegar.scr"
Get-Content out\SHA256SUMS.txt
