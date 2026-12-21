$ErrorActionPreference = 'Stop'
$id = [Security.Principal.WindowsIdentity]::GetCurrent()
$p = [Security.Principal.WindowsPrincipal]::new($id)
if (-not $p.IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)) { throw 'Run in elevated 64-bit PowerShell.' }
if ([Environment]::Is64BitOperatingSystem -and -not [Environment]::Is64BitProcess) { throw 'Use 64-bit PowerShell.' }
$src = Join-Path $PSScriptRoot 'out'
$files = @(Get-ChildItem -LiteralPath $src -Filter '*.scr' -File)
if ($files.Count -ne 13) { throw 'Build all 13 files first.' }
foreach ($f in $files) { Copy-Item -LiteralPath $f.FullName -Destination (Join-Path $env:SystemRoot ('System32\' + $f.Name)) -Force }
Start-Process control.exe -ArgumentList 'desk.cpl,,@screensaver'
