$ErrorActionPreference = 'Stop'
Set-Location (Split-Path -Parent $PSScriptRoot)
cmake -S . -B build -A x64
if ($LASTEXITCODE -ne 0) { throw 'CMake configure failed' }
cmake --build build --config Release
if ($LASTEXITCODE -ne 0) { throw 'Build failed' }
$exe = Join-Path $PWD 'build/Release/PaintMixSaver.exe'
$scr = Join-Path $PWD 'build/Release/PaintMixSaver.scr'
if (!(Test-Path -LiteralPath $scr)) { throw 'Missing SCR' }
$p = Start-Process -FilePath $exe -ArgumentList '/cc' -Wait -PassThru
if ($p.ExitCode -ne 0) { throw "D3D diagnostic failed: $($p.ExitCode)" }
$hash = (Get-FileHash $scr -Algorithm SHA256).Hash.ToLowerInvariant()
[IO.File]::WriteAllText((Join-Path $PWD 'build/Release/SHA256SUMS.txt'), "$hash  PaintMixSaver.scr`n",[Text.Encoding]::ASCII)
