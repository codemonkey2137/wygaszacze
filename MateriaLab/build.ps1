$ErrorActionPreference = 'Stop'
Set-Location $PSScriptRoot
if (-not (Get-Command cl.exe -ErrorAction SilentlyContinue)) { throw 'Use x64 Native Tools Command Prompt for VS 2022.' }
New-Item -ItemType Directory -Force out | Out-Null
& cl.exe /nologo /std:c++20 /O2 /EHsc /utf-8 /DUNICODE /D_UNICODE main.cpp /Fe:out/MateriaLab.exe /link /SUBSYSTEM:WINDOWS user32.lib gdi32.lib advapi32.lib shell32.lib wtsapi32.lib
if ($LASTEXITCODE -ne 0) { throw 'Windows build failed.' }
$names = @('MateriaLab','Ferrofluid','Gallium','Honey','KineticSand','Jelly','MoltenGlass','SoapFoam','Oobleck','CrustedLava','SnowCrystals','ElectricDischarge','Silk')
foreach ($n in $names) { Copy-Item out/MateriaLab.exe "out/$n.scr" -Force }
& cl.exe /nologo /std:c++20 /O2 /EHsc /utf-8 test.cpp /Fe:out/test.exe
if ($LASTEXITCODE -ne 0) { throw 'Diagnostic build failed.' }
& .\out\test.exe 360 out
if ($LASTEXITCODE -ne 0) { throw 'Numerical diagnostics failed.' }
Write-Host '13 SCR files in out.'
