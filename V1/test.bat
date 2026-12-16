@echo off
setlocal
if not exist build mkdir build
g++ -std=c++11 -Wall -Wextra -O2 tests\tests.cpp src\card_game.cpp -o build\tests.exe
if errorlevel 1 exit /b 1
build\tests.exe
