#Requires -RunAsAdministrator
$ErrorActionPreference = 'Stop'
$p = Join-Path $env:SystemRoot 'System32\TypewriterSaver.scr'
if (Test-Path $p) { Remove-Item -LiteralPath $p }
