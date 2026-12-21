$ErrorActionPreference = 'Stop'
Set-Location (Split-Path -Parent $PSScriptRoot)
cmake -S . -B build -A x64
if ($LASTEXITCODE -ne 0) { throw 'CMake configure failed' }
cmake --build build --config Release
if ($LASTEXITCODE -ne 0) { throw 'Build failed' }
$exe = Join-Path $PWD 'build/Release/PaintMixSaver.exe'
$scr = Join-Path $PWD 'build/Release/PaintMixSaver.scr'
if (!(Test-Path -LiteralPath $scr)) { throw 'Missing SCR' }
Remove-Item paint-selftest.txt,paint-shader-error.txt -ErrorAction SilentlyContinue
$p = Start-Process -FilePath $exe -ArgumentList '/cc' -WorkingDirectory $PWD.Path -Wait -PassThru
if (Test-Path paint-selftest.txt) { Get-Content paint-selftest.txt }
if (Test-Path paint-shader-error.txt) { Get-Content paint-shader-error.txt }
if (!(Test-Path paint-selftest.txt)) { throw 'D3D diagnostic did not produce its report' }
if ($p.ExitCode -ne 0) { throw "D3D diagnostic failed: $($p.ExitCode)" }
$hash = (Get-FileHash $scr -Algorithm SHA256).Hash.ToLowerInvariant()
[IO.File]::WriteAllText((Join-Path $PWD 'build/Release/SHA256SUMS.txt'), "$hash  PaintMixSaver.scr`n",[Text.Encoding]::ASCII)
