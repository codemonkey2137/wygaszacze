$ErrorActionPreference = 'Stop'
Push-Location (Split-Path $PSScriptRoot -Parent)
try {
cmake -S . -B build -A x64
if ($LASTEXITCODE) { throw 'CMake configure failed' }
cmake --build build --config Release
if ($LASTEXITCODE) { throw 'C++ build failed' }
ctest --test-dir build -C Release --verbose --output-on-failure
if ($LASTEXITCODE) { throw 'Mechanics test failed' }
$p = Join-Path $PWD 'build\Release\TypewriterSaver.scr'
$hash = (Get-FileHash $p -Algorithm SHA256).Hash.ToLowerInvariant()
"$hash  TypewriterSaver.scr" | Set-Content (Join-Path $PWD 'build\Release\SHA256SUMS.txt') -Encoding ascii
Get-Item $p

} finally { Pop-Location }
