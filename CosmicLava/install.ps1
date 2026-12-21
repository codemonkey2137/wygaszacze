# Run from elevated 64-bit PowerShell. No elevation bypass.
$ErrorActionPreference = 'Stop'
$source = Join-Path $PSScriptRoot 'CosmicLava.scr'
if (-not (Test-Path -LiteralPath $source)) { throw 'Najpierw uruchom build.ps1.' }
$id = [Security.Principal.WindowsIdentity]::GetCurrent()
$principal = [Security.Principal.WindowsPrincipal]::new($id)
if (-not $principal.IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)) { throw 'Uruchom PowerShell jako administrator.' }
if ([Environment]::Is64BitOperatingSystem -and -not [Environment]::Is64BitProcess) { throw 'Użyj 64-bitowego PowerShell.' }
$target = Join-Path $env:SystemRoot 'System32\CosmicLava.scr'
Copy-Item -LiteralPath $source -Destination $target -Force
Write-Host "Zainstalowano $target. Wybierz CosmicLava w ustawieniach wygaszacza."
Start-Process control.exe -ArgumentList 'desk.cpl,,@screensaver'
