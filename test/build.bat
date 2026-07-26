@echo off
REM NOTE: this builds with MSVC (cl.exe). The Tasks tab dropdowns are
REM known to break on MSVC-built binaries - see README, "Known issues".
REM The verified-working compile/KATO.exe was built with static MinGW-w64
REM (g++) instead - see "Building it yourself" in the README for that
REM command if you want a build that actually works correctly.
setlocal

set "VS_ROOT=C:\Program Files\Microsoft Visual Studio\18\Community"
set "VS_BAT=%VS_ROOT%\VC\Auxiliary\Build\vcvars64.bat"

if not exist "%VS_BAT%" (
    echo Visual Studio C++ build tools not found at:
    echo   %VS_BAT%
    exit /b 1
)

taskkill /F /IM main.exe >nul 2>&1
timeout /t 2 /nobreak >nul

if exist main.exe (
    attrib -r main.exe
    del /f main.exe
    if errorlevel 1 (
        ren main.exe main.old 2>nul
        if errorlevel 1 (
            echo Could not remove or rename main.exe.
            echo Please close the app manually and run build.bat again.
            pause
            exit /b 1
        )
        del /f main.old >nul 2>&1
    )
)

call "%VS_BAT%"
cl /nologo /EHsc /std:c++17 /DUNICODE /D_UNICODE /Fe:main.exe main.cpp
if errorlevel 1 exit /b 1

echo.
echo Build finished: main.exe