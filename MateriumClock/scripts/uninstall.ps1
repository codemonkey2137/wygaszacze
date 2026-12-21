[CmdletBinding()]
param()
$ErrorActionPreference = 'Stop'
$destDir = Join-Path $env:LOCALAPPDATA 'MateriumClock'
$dest = Join-Path $destDir 'MateriumClock.scr'
$desktop = 'HKCU:\Control Panel\Desktop'
$current = (Get-ItemProperty -Path $desktop -Name SCRNSAVE.EXE -ErrorAction SilentlyContinue).SCRNSAVE.EXE
if ($current -and ([string]::Equals($current,$dest,[StringComparison]::OrdinalIgnoreCase))) {
    Remove-ItemProperty -Path $desktop -Name SCRNSAVE.EXE -ErrorAction SilentlyContinue
}
if (Test-Path $destDir) { Remove-Item -Recurse -Force $destDir }
Remove-Item 'HKCU:\Software\MateriumClock' -Recurse -Force -ErrorAction SilentlyContinue
Write-Host 'MateriumClock usunięty z profilu użytkownika.'
