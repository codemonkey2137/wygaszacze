param([switch]$CurrentUser)
$ErrorActionPreference = 'Stop'
$src = Join-Path $PSScriptRoot 'build\IgnisHorologium.scr'
if (!(Test-Path -LiteralPath $src -PathType Leaf)) { throw 'Najpierw uruchom build.cmd w x64 Native Tools Command Prompt.' }
if ($CurrentUser) {
  $dir = Join-Path $env:LOCALAPPDATA 'IgnisHorologium'
  New-Item -Path $dir -ItemType Directory -Force | Out-Null
} else {
  $principal = [Security.Principal.WindowsPrincipal]::new([Security.Principal.WindowsIdentity]::GetCurrent())
  if (!$principal.IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)) { throw 'Instalacja do System32 wymaga uruchomienia PowerShell jako administrator. Alternatywa: -CurrentUser.' }
  $dir = Join-Path $env:WINDIR 'System32'
  if ([Environment]::Is64BitOperatingSystem -and ![Environment]::Is64BitProcess) { $dir = Join-Path $env:WINDIR 'Sysnative' }
}
$dst = Join-Path $dir 'IgnisHorologium.scr'
Copy-Item -LiteralPath $src -Destination $dst -Force
if (!$CurrentUser) { $dst = Join-Path (Join-Path $env:WINDIR 'System32') 'IgnisHorologium.scr' }
$key = 'HKCU:\Control Panel\Desktop'
Set-ItemProperty -LiteralPath $key -Name 'SCRNSAVE.EXE' -Value $dst
Set-ItemProperty -LiteralPath $key -Name 'ScreenSaveActive' -Value '1'
Write-Host "Zainstalowano: $dst"
Write-Host 'Otwórz ustawienia wygaszacza: control desk.cpl,,@screensaver'
