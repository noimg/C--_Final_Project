@echo off
setlocal
cd /d "%~dp0"
if not exist build mkdir build
g++ -std=c++11 -O2 -static -finput-charset=UTF-8 -DUNICODE -D_UNICODE src\table.cpp src\games.cpp tests\tarot.cpp -lgdiplus -lgdi32 -luser32 -o build\tarot-preview.exe
if errorlevel 1 exit /b 1
cd build
tarot-preview.exe
exit /b %errorlevel%
