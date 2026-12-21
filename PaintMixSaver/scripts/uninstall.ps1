$ErrorActionPreference = 'Stop'
if (-not ([Security.Principal.WindowsPrincipal]::new([Security.Principal.WindowsIdentity]::GetCurrent())).IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)) { throw 'Run as administrator.' }
if ([Environment]::Is64BitOperatingSystem -and -not [Environment]::Is64BitProcess) { throw 'Use 64-bit PowerShell.' }
$f = Join-Path $env:SystemRoot 'System32/PaintMixSaver.scr'
$desktop = 'HKCU:\Control Panel\Desktop'
$selected = (Get-ItemProperty -Path $desktop -Name 'SCRNSAVE.EXE' -ErrorAction SilentlyContinue).'SCRNSAVE.EXE'
if ($selected -and [IO.Path]::GetFileName($selected) -ieq 'PaintMixSaver.scr') { Remove-ItemProperty -Path $desktop -Name 'SCRNSAVE.EXE' -ErrorAction SilentlyContinue; Set-ItemProperty -Path $desktop -Name ScreenSaveActive -Value '0' }
if (Test-Path -LiteralPath $f) { Remove-Item -LiteralPath $f -Force }
