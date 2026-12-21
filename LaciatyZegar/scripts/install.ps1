$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
$src=Join-Path $root 'out\LaciatyZegar.scr'
if(!(Test-Path $src)){ & (Join-Path $PSScriptRoot 'build.ps1') }
$destDir=Join-Path $env:LOCALAPPDATA 'LaciatyZegar'
New-Item -ItemType Directory -Force $destDir | Out-Null
$dest=Join-Path $destDir 'LaciatyZegar.scr'
Copy-Item $src $dest -Force
Start-Process rundll32.exe -ArgumentList "desk.cpl,InstallScreenSaver `"$dest`""
Write-Host "Zainstalowano z: $dest"
