$ErrorActionPreference = 'Stop'
Set-Location $PSScriptRoot
if (-not (Get-Command cl.exe -ErrorAction SilentlyContinue)) {
    throw 'Uruchom x64 Native Tools Command Prompt for VS 2022, a potem powershell -ExecutionPolicy Bypass -File build.ps1.'
}
$shader = [IO.File]::ReadAllText((Join-Path $PSScriptRoot 'cosmic.hlsl'))
$header = "#pragma once`nstatic constexpr char kShaderSource[] = R`"COSMIC_SHADER($shader)COSMIC_SHADER`";`n"
[IO.File]::WriteAllText((Join-Path $PSScriptRoot 'shader_source.h'), $header, [Text.UTF8Encoding]::new($false))
& cl.exe /nologo /std:c++20 /O2 /EHsc /utf-8 /DUNICODE /D_UNICODE main.cpp /Fe:CosmicLava.exe /link /SUBSYSTEM:WINDOWS d3d11.lib dxgi.lib d3dcompiler.lib user32.lib gdi32.lib advapi32.lib shell32.lib comctl32.lib wtsapi32.lib
if ($LASTEXITCODE -ne 0) { throw 'Kompilacja nie powiodła się.' }
Copy-Item CosmicLava.exe CosmicLava.scr -Force
Write-Host "Utworzono: $PSScriptRoot\CosmicLava.scr"
