@echo off
title Building TimeEngine Commercial Release (MinGW Dist)
echo [=== Building TimeEngine Commercial Release (MinGW Dist) ===]

:: Go to root (3 directories back from Scripts/Windows/MinGW/)
cd /d "%~dp0\..\..\.."
set "ROOT_DIR=%CD%"

:: Check for Makefile
set "MAKEFILE_DIR=%ROOT_DIR%\Artifacts\Intermediate\ProjectFiles\gmake2"
if not exist "%MAKEFILE_DIR%\Makefile" if exist "%ROOT_DIR%\Makefile" set "MAKEFILE_DIR=%ROOT_DIR%"
if not exist "%MAKEFILE_DIR%\Makefile" (
    echo [ERROR] Makefile not found. Please run Scripts\Windows\MinGW\Build.bat first.
    if not defined CI pause
    exit /b 1
)

:: Run TimeEngine code quality and architecture safety checks once upfront
if exist "ThirdParty\Premake\Windows\premake5.exe" (
    echo [INFO] Running architecture and code safety rule check...
    "ThirdParty\Premake\Windows\premake5.exe" --file="Premake5.lua" check-rules
    if %errorlevel% neq 0 (
        echo [ERROR] Rule check failed! Build aborted.
        if not defined CI pause
        exit /b 1
    )
    set "TE_RULES_CHECKED=1"
)

:: Build Solution using mingw32-make
echo [=== Building Makefile (Dist)... ===]
echo [Note: This may take a few minutes...]
set /a BUILD_JOBS=%NUMBER_OF_PROCESSORS% / 2
if %BUILD_JOBS% lss 1 set BUILD_JOBS=1
if %BUILD_JOBS% gtr 4 set BUILD_JOBS=4
echo [INFO] Using %BUILD_JOBS% parallel build job(s) (thermal-safe cap).
mingw32-make -C "%MAKEFILE_DIR%" SHELL=cmd.exe config=dist -j%BUILD_JOBS%
if %errorlevel% neq 0 (
    echo [ERROR] Build Failed!
    if not defined CI pause
    exit /b 1
)

echo.
echo [SUCCESS] Build Successful!

:: Packaging
set "DIST_DIR=%ROOT_DIR%\Build_Release"
echo [=== Packaging to: %DIST_DIR% ===]

if exist "%DIST_DIR%" rd /s /q "%DIST_DIR%"
mkdir "%DIST_DIR%"

:: Copy Exe and DLLs
set "BUILD_OUTPUT=%ROOT_DIR%\Artifacts\Bin\Dist-windows-x86_64-gmake2\TimeEditor"
if not exist "%BUILD_OUTPUT%\TimeEditor.exe" set "BUILD_OUTPUT=%ROOT_DIR%\Artifacts\Bin\Dist-windows-x86_64\TimeEditor"

if not exist "%BUILD_OUTPUT%\TimeEditor.exe" (
    echo [ERROR] Build output not found at %BUILD_OUTPUT%\TimeEditor.exe
    pause
    exit /b 1
)

echo [INFO] Copying Binaries...
xcopy /s /y /q "%BUILD_OUTPUT%\*.*" "%DIST_DIR%\" >nul

:: Copy Resources
echo [INFO] Copying Assets and Resources...
if exist "%ROOT_DIR%\Resources" (
    xcopy /s /y /i /q "%ROOT_DIR%\Resources" "%DIST_DIR%\Resources" >nul
) else (
    echo [WARNING] Resources folder not found at %ROOT_DIR%\Resources
)

:: Create a Run script for convenience
echo @echo off > "%DIST_DIR%\RunEngine.bat"
echo start "" "TimeEditor.exe" >> "%DIST_DIR%\RunEngine.bat"

echo.
echo [SUCCESS] Packaging Complete!
echo [Executable located at: %DIST_DIR%\TimeEditor.exe]
echo.
pause
