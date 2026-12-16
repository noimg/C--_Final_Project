@echo off
setlocal
cd /d "%~dp0"
g++ -std=c++11 -O2 -Wall -Wextra -static -finput-charset=UTF-8 -municode -mwindows src\table.cpp src\games.cpp src\gui.cpp -lgdiplus -lgdi32 -luser32 -o CardWorkshop.exe
if errorlevel 1 exit /b 1
echo Built CardWorkshop.exe
