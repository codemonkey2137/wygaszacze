[CmdletBinding()]
param(
    [ValidateSet('Debug','Release')][string]$Configuration = 'Release',
    [switch]$Clean
)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$build = Join-Path $root 'build'
if ($Clean -and (Test-Path $build)) { Remove-Item -Recurse -Force $build }

if (-not (Get-Command cmake -ErrorAction SilentlyContinue)) { throw 'Brak cmake w PATH.' }
if (-not (Get-Command python -ErrorAction SilentlyContinue) -and -not (Get-Command py -ErrorAction SilentlyContinue)) { throw 'Brak Pythona 3 w PATH.' }

cmake -S $root -B $build -A x64
if ($LASTEXITCODE -ne 0) { throw 'Konfiguracja CMake nie powiodła się.' }
cmake --build $build --config $Configuration --parallel
if ($LASTEXITCODE -ne 0) { throw 'Kompilacja nie powiodła się.' }

$exe = Join-Path $build "$Configuration\MateriumClock.exe"
$scr = Join-Path $build "$Configuration\MateriumClock.scr"
if (-not (Test-Path $exe)) { throw "Brak wyniku: $exe" }
Copy-Item -Force $exe $scr
$hash = (Get-FileHash $scr -Algorithm SHA256).Hash.ToLowerInvariant()
$sum = Join-Path $build "$Configuration\SHA256SUMS.txt"
"$hash  MateriumClock.scr" | Set-Content -Encoding ascii $sum
Write-Host "OK: $scr"
Write-Host "SHA256: $hash"
