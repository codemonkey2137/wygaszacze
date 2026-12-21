[CmdletBinding()]
param([switch]$SkipShaderValidation)
$ErrorActionPreference = 'Stop'
Set-Location -LiteralPath $PSScriptRoot
if (-not (Get-Command cmake.exe -ErrorAction SilentlyContinue)) {
    throw 'Install CMake and Visual Studio 2022 Build Tools with Desktop development with C++ and Windows SDK.'
}
& cmake.exe -S . -B build -A x64
if ($LASTEXITCODE -ne 0) { throw 'CMake configure failed.' }
& cmake.exe --build build --config Release
if ($LASTEXITCODE -ne 0) { throw 'C++ build failed.' }
$Saver = Join-Path $PSScriptRoot 'build\Release\LiquidClock.scr'
if (-not (Test-Path -LiteralPath $Saver -PathType Leaf)) { throw "Missing build output: $Saver" }
$Stream = [IO.File]::OpenRead($Saver)
try { if ($Stream.ReadByte() -ne 77 -or $Stream.ReadByte() -ne 90) { throw 'The output is not a PE executable.' } }
finally { $Stream.Dispose() }
if (-not $SkipShaderValidation) {
    $Log = Join-Path ([IO.Path]::GetTempPath()) 'LiquidClock-shaders.txt'
    Remove-Item -LiteralPath $Log -ErrorAction SilentlyContinue
    $Start = New-Object System.Diagnostics.ProcessStartInfo
    $Start.FileName = $Saver
    $Start.Arguments = '/v'
    $Start.UseShellExecute = $false
    $Process = [System.Diagnostics.Process]::Start($Start)
    $Process.WaitForExit()
    if (Test-Path -LiteralPath $Log) { Get-Content -LiteralPath $Log }
    if ($Process.ExitCode -ne 0 -or -not (Test-Path -LiteralPath $Log)) { throw 'HLSL validation failed.' }
}
Get-Item -LiteralPath $Saver | Select-Object FullName, Length
Get-FileHash -LiteralPath $Saver -Algorithm SHA256
Write-Host 'Run with /t to test in a window, or run install.ps1 as Administrator.'
