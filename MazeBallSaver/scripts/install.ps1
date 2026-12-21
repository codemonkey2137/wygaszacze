$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$src = Join-Path $root 'out\MazeBallSaver.scr'
if (!(Test-Path $src)) { throw "Brak $src. Najpierw uruchom scripts\build.ps1." }
$admin = ([Security.Principal.WindowsPrincipal][Security.Principal.WindowsIdentity]::GetCurrent()).IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)
if (!$admin) {
  Start-Process powershell.exe -Verb RunAs -Wait -ArgumentList @('-NoProfile','-ExecutionPolicy','Bypass','-File',('"'+$PSCommandPath+'"'))
  exit
}
$dst = Join-Path $env:WINDIR 'System32\MazeBallSaver.scr'
Copy-Item $src $dst -Force
Set-ItemProperty -Path 'HKCU:\Control Panel\Desktop' -Name 'SCRNSAVE.EXE' -Value $dst
Write-Host "Zainstalowano: $dst"
Write-Host 'Konfiguracja: MazeBallSaver.scr /c'
