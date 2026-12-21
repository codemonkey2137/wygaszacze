$ErrorActionPreference = 'Stop'
$dst = Join-Path $env:WINDIR 'System32\MazeBallSaver.scr'
$admin = ([Security.Principal.WindowsPrincipal][Security.Principal.WindowsIdentity]::GetCurrent()).IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)
if ((Test-Path $dst) -and !$admin) {
  Start-Process powershell.exe -Verb RunAs -Wait -ArgumentList @('-NoProfile','-ExecutionPolicy','Bypass','-File',('"'+$PSCommandPath+'"'))
  exit
}
if (Test-Path $dst) { Remove-Item $dst -Force }
try {
  $current = (Get-ItemProperty -Path 'HKCU:\Control Panel\Desktop' -Name 'SCRNSAVE.EXE' -ErrorAction Stop).'SCRNSAVE.EXE'
  if ($current -and ([IO.Path]::GetFileName($current) -ieq 'MazeBallSaver.scr')) { Remove-ItemProperty -Path 'HKCU:\Control Panel\Desktop' -Name 'SCRNSAVE.EXE' -ErrorAction SilentlyContinue }
} catch {}
Remove-Item 'HKCU:\Software\MazeBallSaver' -Recurse -Force -ErrorAction SilentlyContinue
Write-Host 'MazeBallSaver usunięty.'
