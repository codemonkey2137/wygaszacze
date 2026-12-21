@echo off
setlocal
cd /d "%~dp0"
where cl.exe >nul 2>nul || (
  echo Uruchom ten plik w x64 Native Tools Command Prompt for VS 2022.
  exit /b 1
)
if not exist build mkdir build
rem Compile every shader separately when fxc is available; runtime D3DCompile is also used.
where fxc.exe >nul 2>nul && (
  for %%S in (initPaper paper advect correct react divergence jacobi project plate sparks) do (
    fxc /nologo /T cs_5_0 /E %%S /Ges /O3 /Fo "build\%%S.cso" simulation.hlsl || exit /b 1
  )
  for %%S in (vs sparkVS) do (
    fxc /nologo /T vs_5_0 /E %%S /Ges /O3 /Fo "build\%%S.cso" simulation.hlsl || exit /b 1
  )
  for %%S in (ps sparkPS) do (
    fxc /nologo /T ps_5_0 /E %%S /Ges /O3 /Fo "build\%%S.cso" simulation.hlsl || exit /b 1
  )
)
rc /nologo /fo "build\ignis.res" ignis.rc || exit /b 1
cl /nologo /std:c++20 /EHsc /O2 /MT /utf-8 /W4 /DUNICODE /D_UNICODE /D_WIN32_WINNT=0x0A00 /Fo"build\main.obj" /Fe"build\IgnisHorologium.exe" main.cpp build\ignis.res /link /SUBSYSTEM:WINDOWS d3d11.lib dxgi.lib d3dcompiler.lib user32.lib gdi32.lib advapi32.lib shell32.lib wtsapi32.lib winmm.lib || exit /b 1
copy /y "build\IgnisHorologium.exe" "build\IgnisHorologium.scr" >nul || exit /b 1
echo Built: %CD%\build\IgnisHorologium.scr
endlocal
