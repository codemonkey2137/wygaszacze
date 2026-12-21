[CmdletBinding(SupportsShouldProcess=$true)]
param([string]$Source = (Join-Path $PSScriptRoot 'build\Release\LiquidClock.scr'), [switch]$Uninstall)
$ErrorActionPreference = 'Stop'
$Identity = [Security.Principal.WindowsIdentity]::GetCurrent()
$Principal = New-Object Security.Principal.WindowsPrincipal($Identity)
if (-not $Principal.IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)) { throw 'Run this script as Administrator.' }
$System = Join-Path $env:SystemRoot 'System32'
if ([Environment]::Is64BitOperatingSystem -and -not [Environment]::Is64BitProcess) { $System = Join-Path $env:SystemRoot 'Sysnative' }
$Destination = Join-Path $System 'LiquidClock.scr'
if ($Uninstall) {
    if (Test-Path -LiteralPath $Destination) { if ($PSCmdlet.ShouldProcess($Destination,'Remove screensaver')) { Remove-Item -LiteralPath $Destination } }
    return
}
$Resolved = (Resolve-Path -LiteralPath $Source).Path
if ([IO.Path]::GetExtension($Resolved) -ne '.scr') { throw 'Expected a .scr executable produced by build.ps1.' }
$Stream = [IO.File]::OpenRead($Resolved)
try { if ($Stream.ReadByte() -ne 77 -or $Stream.ReadByte() -ne 90) { throw 'Invalid PE signature.' } }
finally { $Stream.Dispose() }
if ($PSCmdlet.ShouldProcess($Destination,'Install LiquidClock screensaver')) {
    Copy-Item -LiteralPath $Resolved -Destination $Destination -Force
    Write-Host "Installed: $Destination"
    Write-Host 'Choose LiquidClock in the Windows screen saver settings.'
}
