@echo off
setlocal
cd /d "%~dp0"
if not exist build mkdir build
g++ -std=c++11 -Wall -Wextra -O2 -static -finput-charset=UTF-8 src\table.cpp src\games.cpp tests\check.cpp -o build\check.exe
if errorlevel 1 exit /b 1
cd build
check.exe && check.exe reload
exit /b %errorlevel%
