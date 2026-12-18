@echo off
set "ROOT_DIR=%~dp0\..\.."
if exist "%ROOT_DIR%\Artifacts\Bin\Debug-windows-x86_64-vs2022\TimeEditor\TimeEngineCLI.exe" (
    "%ROOT_DIR%\Artifacts\Bin\Debug-windows-x86_64-vs2022\TimeEditor\TimeEngineCLI.exe" %*
) else if exist "%ROOT_DIR%\Binaries\Win64\Debug\TimeEngineCLI.exe" (
    "%ROOT_DIR%\Binaries\Win64\Debug\TimeEngineCLI.exe" %*
) else (
    echo [TimeEngine] TimeEngineCLI.exe not found. Please build the project first.
    exit /b 1
)
