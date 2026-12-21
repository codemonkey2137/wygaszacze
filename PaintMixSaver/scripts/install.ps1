param([string]$Source = (Join-Path (Split-Path -Parent $PSScriptRoot) 'build/Release/PaintMixSaver.scr'))
$ErrorActionPreference = 'Stop'
if (-not ([Security.Principal.WindowsPrincipal]::new([Security.Principal.WindowsIdentity]::GetCurrent())).IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)) { throw 'Run 64-bit PowerShell as administrator.' }
if ([Environment]::Is64BitOperatingSystem -and -not [Environment]::Is64BitProcess) { throw 'Use 64-bit PowerShell.' }
if (!(Test-Path -LiteralPath $Source -PathType Leaf)) { throw 'SCR file not found' }
Copy-Item -LiteralPath $Source -Destination (Join-Path $env:SystemRoot 'System32/PaintMixSaver.scr') -Force
Start-Process control.exe -ArgumentList 'desk.cpl,,@screensaver'
