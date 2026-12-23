@echo off
setlocal
cd /d "%~dp0"
set PATH=C:\msys64\mingw64\bin;%PATH%
if not exist bin mkdir bin
windres.exe src\resources.rc -O coff -o bin\resources.o
if errorlevel 1 exit /b 1
g++.exe -std=c++17 -O2 -Wall -Wextra -Wno-unknown-pragmas -municode -mwindows -static -static-libgcc -static-libstdc++ -Ideps\webview2\build\native\include -Isrc src\main.cpp bin\resources.o -o bin\Vortex.exe -luser32 -lgdi32 -lgdiplus -lole32 -loleaut32 -luuid -ldwmapi -lshell32 -lpsapi -lcomctl32 -lshlwapi -lwinhttp -lcomdlg32
if errorlevel 1 exit /b 1
echo Build complete: bin\Vortex.exe
