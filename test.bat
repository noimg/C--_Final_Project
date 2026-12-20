@echo off
setlocal
cd /d "%~dp0"
if not exist build mkdir build
pushd build || exit /b 1
set "compiler=g++ -std=c++11 -Wall -Wextra -O2 -static -finput-charset=UTF-8"
set "sources=..\src\table.cpp ..\src\games.cpp"
set "graphics=-DUNICODE -D_UNICODE -lgdiplus -lgdi32 -luser32"
set "runner=workshop-tests-%RANDOM%-%RANDOM%.exe"
if exist "%runner%" exit /b 1
set "status=1"

%compiler% %sources% ..\tests\check.cpp -o "%runner%" || goto cleanup
".\%runner%" || goto cleanup
".\%runner%" reload || goto cleanup
for %%T in (visual tarot) do (
    %compiler% %sources% ..\tests\%%T.cpp %graphics% -o "%runner%" || goto cleanup
    ".\%runner%" || goto cleanup
)
set "status=0"

:cleanup
if exist "%runner%" del /q "%runner%" || set "status=1"
popd
exit /b %status%
