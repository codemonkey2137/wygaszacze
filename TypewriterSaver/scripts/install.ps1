#Requires -RunAsAdministrator
$ErrorActionPreference = 'Stop'
$p = Join-Path (Split-Path $PSScriptRoot -Parent) 'build\Release\TypewriterSaver.scr'
if (!(Test-Path $p)) { $p = Join-Path $PSScriptRoot 'TypewriterSaver.scr' }
if (!(Test-Path $p)) { throw 'Brak pliku SCR. Najpierw skompiluj lub pobierz wydanie.' }
Copy-Item $p (Join-Path $env:SystemRoot 'System32\TypewriterSaver.scr') -Force
Start-Process control.exe -ArgumentList 'desk.cpl,,@screensaver'
