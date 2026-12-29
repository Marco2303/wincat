@echo off
rem Builds bin\wincat.exe from src\wincat.c.
rem Requires gcc in PATH (e.g. MSYS2 UCRT64: C:\msys64\ucrt64\bin).
rem -static: no MinGW runtime DLLs are needed, the exe is self-contained.
rem -O2 -s:  optimized and stripped of debug symbols.

if not exist bin mkdir bin
gcc -Wall -Wextra -O2 -s -static src\wincat.c -o bin\wincat.exe
if errorlevel 1 (
    echo Build failed.
    exit /b 1
)
echo Built bin\wincat.exe
