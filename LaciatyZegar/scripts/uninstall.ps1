$ErrorActionPreference='Stop'
$destDir=Join-Path $env:LOCALAPPDATA 'LaciatyZegar'
$dest=Join-Path $destDir 'LaciatyZegar.scr'
if(Test-Path $dest){ Remove-Item $dest -Force }
if(Test-Path $destDir){ Remove-Item $destDir -Force -ErrorAction SilentlyContinue }
Remove-Item 'HKCU:\Software\LaciatyZegar' -Recurse -Force -ErrorAction SilentlyContinue
Write-Host 'Usunięto Łaciaty Zegar i jego ustawienia.'
