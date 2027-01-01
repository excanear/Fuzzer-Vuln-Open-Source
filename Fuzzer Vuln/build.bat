@echo off
setlocal
cd /d "%~dp0"

REM Uses g++ from PATH. To use another one: set GCC_PATH=C:\mingw64\bin
if defined GCC_PATH set "PATH=%GCC_PATH%;%PATH%"

where g++ >nul 2>&1
if errorlevel 1 goto no_compiler

set "CXXFLAGS=-std=c++17 -O2 -Wall -Wextra"
set "CFLAGS=-O2 -Wall -Wextra"
set "ENGINE="

echo Building with g++...
if not exist build mkdir build

for %%f in (src\instrumentation\instrumentation.c src\mutators\*.c) do call :compile gcc "%%f" c_%%~nf "%CFLAGS%" || goto failed
for %%f in (src\engine\*.cpp src\ui\*.cpp) do call :compile g++ "%%f" cpp_%%~nf "%CXXFLAGS%" || goto failed

REM -static: the executables run on PCs without MinGW
g++ %CXXFLAGS% -static -o fuzzer_engine.exe src\main.cpp %ENGINE% || goto failed
g++ %CXXFLAGS% -static -mwindows -o gui_app.exe src\main_gui.cpp %ENGINE% -lcomctl32 -lcomdlg32 -lole32 || goto failed
gcc %CFLAGS% -static -o example_target.exe example_target.c build\c_instrumentation.o || goto failed
gcc %CFLAGS% -fsanitize-coverage=trace-pc -static -o auto_target.exe examples\auto_target.c build\c_instrumentation.o || goto failed

echo.
echo Build completed: fuzzer_engine.exe, gui_app.exe, example_target.exe, auto_target.exe
exit /b 0

:compile
%~1 %~4 -c %2 -o build\%3.o || exit /b 1
set "ENGINE=%ENGINE% build\%3.o"
exit /b 0

:no_compiler
echo ERROR: g++ not found.
echo Install it with:  winget install BrechtSanders.WinLibs.POSIX.UCRT
echo Then open a new terminal and run build.bat again.
exit /b 1

:failed
echo.
echo ERROR: build failed. See the messages above.
exit /b 1
