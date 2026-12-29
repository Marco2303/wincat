@echo off
rem Builds bin\cat.exe from src\wincat.c without make.
rem Requires gcc in PATH (e.g. MSYS2 UCRT64: C:\msys64\ucrt64\bin).
rem Same flags as the Makefile:
rem   -static  no MinGW runtime DLLs are needed, the exe is self-contained
rem   -O2 -s   optimized and stripped of debug symbols

if not exist bin mkdir bin
gcc -std=c11 -Wall -Wextra -O2 src\wincat.c -o bin\cat.exe -s -static
if errorlevel 1 (
    echo Build failed.
    exit /b 1
)
echo Built bin\cat.exe
