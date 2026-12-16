@echo off
setlocal
cd /d "%~dp0"
if not exist build mkdir build
g++ -std=c++11 -Wall -Wextra -O2 -static -finput-charset=UTF-8 -DUNICODE -D_UNICODE src\table.cpp src\games.cpp tests\visual.cpp -lgdiplus -lgdi32 -luser32 -o build\visual.exe
if errorlevel 1 exit /b 1
cd build
visual.exe
exit /b %errorlevel%
