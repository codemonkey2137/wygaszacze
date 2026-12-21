[CmdletBinding()]
param([string]$Source)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
if (-not $Source) {
    $candidates = @(
        (Join-Path $root 'build\Release\MateriumClock.scr'),
        (Join-Path (Get-Location) 'MateriumClock.scr')
    )
    $Source = $candidates | Where-Object { Test-Path $_ } | Select-Object -First 1
}
if (-not $Source -or -not (Test-Path $Source)) { throw 'Nie znaleziono MateriumClock.scr. Podaj -Source C:\sciezka\MateriumClock.scr.' }
$Source = (Resolve-Path $Source).Path
if ([IO.Path]::GetExtension($Source) -ine '.scr') { throw 'Źródło musi mieć rozszerzenie .scr.' }
$destDir = Join-Path $env:LOCALAPPDATA 'MateriumClock'
New-Item -ItemType Directory -Force -Path $destDir | Out-Null
$dest = Join-Path $destDir 'MateriumClock.scr'
Copy-Item -Force $Source $dest
$desktop = 'HKCU:\Control Panel\Desktop'
Set-ItemProperty -Path $desktop -Name SCRNSAVE.EXE -Value $dest
Set-ItemProperty -Path $desktop -Name ScreenSaveActive -Value '1'
Write-Host "Zainstalowano bez uprawnień administratora: $dest"
Write-Host 'Ustawienia efektu: uruchom MateriumClock.scr /c'
