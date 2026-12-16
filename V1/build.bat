@echo off
setlocal
if not exist build mkdir build
g++ -std=c++11 -Wall -Wextra -O2 -Isrc src\main.cpp src\card_game.cpp -o build\CardSimulator.exe -mwindows -municode -luser32 -lgdi32
if errorlevel 1 exit /b 1
echo Built build\CardSimulator.exe
