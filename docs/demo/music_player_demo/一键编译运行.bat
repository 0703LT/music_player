@echo off
chcp 936 >nul
cd /d "%~dp0"

set "GPP=g++"
where g++ >nul 2>nul
if errorlevel 1 (
    if exist "D:\Qt\Tools\mingw1310_64\bin\g++.exe" set "GPP=D:\Qt\Tools\mingw1310_64\bin\g++.exe"
)

echo Compiling music_player_demo.cpp ...
"%GPP%" -std=c++17 -O2 -fexec-charset=GBK music_player_demo.cpp -o MusicPlayerDemo.exe -lwinmm
if errorlevel 1 (
    echo.
    echo Build failed: please install MinGW-w64 g++ and add it to PATH.
    pause
    exit /b 1
)

echo Build succeeded, starting player...
echo.
MusicPlayerDemo.exe
pause
