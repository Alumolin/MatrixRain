@echo off
setlocal
pushd "%~dp0" || exit /b 1
where cl.exe >nul 2>nul || (
  echo Open "x64 Native Tools Command Prompt for VS 2022" and run build.cmd again.
  popd
  exit /b 1
)
if not exist build mkdir build
rc /nologo /c65001 /fo build\MatrixRain.res MatrixRain.rc
if errorlevel 1 goto failed
cl /nologo /std:c++17 /O2 /W4 /EHsc /utf-8 /MT /DUNICODE /D_UNICODE /Fobuild\MatrixRain.obj MatrixRain.cpp build\MatrixRain.res /link /SUBSYSTEM:WINDOWS /INCREMENTAL:NO /OUT:build\MatrixRain.scr user32.lib gdi32.lib advapi32.lib
if errorlevel 1 goto failed
echo Built: "%CD%\build\MatrixRain.scr"
popd
exit /b 0
:failed
popd
exit /b 1
