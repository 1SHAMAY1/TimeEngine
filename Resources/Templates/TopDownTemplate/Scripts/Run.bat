@echo off
title Running TopDownTemplate
echo [=== Launching TopDownTemplate Game ===]

cd /d "%~dp0\.."
set "PROJECT_ROOT=%CD%"
cd /d "%PROJECT_ROOT%\..\..\.."
set "ENGINE_ROOT=%CD%"
cd /d "%PROJECT_ROOT%"

set "CONFIG=Debug"
set "EXE_PATH=%PROJECT_ROOT%\Bin\Debug\TopDownTemplate.exe"
if not exist "%EXE_PATH%" (
    set "CONFIG=Release"
    set "EXE_PATH=%PROJECT_ROOT%\Bin\Release\TopDownTemplate.exe"
)

if not exist "%EXE_PATH%" (
    echo [ERROR] TopDownTemplate.exe not found. Please run Scripts\Windows\MSVC\BuildDebug.bat first.
    pause
    exit /b 1
)

:: Add engine runtime DLL search paths to PATH
set "PATH=%ENGINE_ROOT%\Artifacts\Bin\%CONFIG%-windows-x86_64-v145\Engine;%ENGINE_ROOT%\Artifacts\Bin\%CONFIG%-windows-x86_64-v145\Velox;%ENGINE_ROOT%\Artifacts\Bin\%CONFIG%-windows-x86_64-v143\Engine;%ENGINE_ROOT%\Artifacts\Bin\%CONFIG%-windows-x86_64-v143\Velox;%PATH%"

echo [INFO] Running: "%EXE_PATH%"
"%EXE_PATH%"
pause
