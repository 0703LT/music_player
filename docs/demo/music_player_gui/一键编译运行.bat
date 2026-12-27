@echo off
cd /d "%~dp0"

set "QT_DIR=D:\Qt\6.8.3\mingw_64"

set "CMAKE=cmake"
where cmake >nul 2>nul
if errorlevel 1 if exist "D:\Qt\Tools\CMake-4.5.1\bin\cmake.exe" set "CMAKE=D:\Qt\Tools\CMake-4.5.1\bin\cmake.exe"

set "NINJA=ninja"
where ninja >nul 2>nul
if errorlevel 1 if exist "D:\Qt\Tools\Ninja\ninja.exe" set "NINJA=D:\Qt\Tools\Ninja\ninja.exe"

echo Configuring...
"%CMAKE%" -S . -B build -G Ninja -DCMAKE_PREFIX_PATH="%QT_DIR%" -DCMAKE_BUILD_TYPE=Release
if errorlevel 1 goto fail

echo Building...
"%CMAKE%" --build build
if errorlevel 1 goto fail

echo Deploying Qt runtime...
"%QT_DIR%\bin\windeployqt.exe" --release --no-translations --no-system-d3d-compiler --no-opengl-sw MusicPlayerGui.exe >nul
if errorlevel 1 goto fail

echo Starting MusicPlayerGui.exe ...
start "" "%~dp0MusicPlayerGui.exe"
exit /b 0

:fail
echo.
echo Build failed. Please check Qt 6.8.3 / CMake / Ninja / MinGW installation.
pause
exit /b 1
