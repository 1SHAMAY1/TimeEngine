@echo off
title Generating TopDownTemplate Workspace
echo [=== Generating TopDownTemplate Workspace ===]

:: Go to template root (4 directories back from Resources/Templates/TopDownTemplate/Scripts/Windows/MSVC/)
cd /d "%~dp0\..\..\.."
set "PROJECT_ROOT=%CD%"
cd /d "%PROJECT_ROOT%\..\..\.."
set "ENGINE_ROOT=%CD%"
cd /d "%PROJECT_ROOT%"

:: Locate vswhere dynamically
set "VSWHERE="
if exist "%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if "%VSWHERE%"=="" if exist "%ProgramFiles%\Microsoft Visual Studio\Installer\vswhere.exe" set "VSWHERE=%ProgramFiles%\Microsoft Visual Studio\Installer\vswhere.exe"
if "%VSWHERE%"=="" (
    for /f "tokens=*" %%i in ('where vswhere 2^>nul') do set "VSWHERE=%%i"
)

set "VS_INSTALL_DIR="
if not "%VSWHERE%"=="" (
    for /f "usebackq tokens=*" %%i in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do (
        if exist "%%i\Common7\Tools\VsDevCmd.bat" set "VS_INSTALL_DIR=%%i"
    )
)

if not "%VS_INSTALL_DIR%"=="" (
    if exist "%VS_INSTALL_DIR%\Common7\Tools\VsDevCmd.bat" (
        if "%VSCMD_VER%"=="" (
            echo [INFO] Initializing MSVC build environment...
            call "%VS_INSTALL_DIR%\Common7\Tools\VsDevCmd.bat" -arch=x64 -host_arch=x64 -no_logo
        )
    )
)

:: Auto-detect platform toolset dynamically from VCToolsVersion
if "%PlatformToolset%"=="" if not "%VCToolsVersion%"=="" (
    for /f "tokens=1,2 delims=." %%a in ("%VCToolsVersion%") do (
        set "_minor=%%b"
        setlocal enabledelayedexpansion
        set "PlatformToolset=v%%a!_minor:~0,1!"
        for /f "delims=" %%T in ("!PlatformToolset!") do (
            endlocal
            set "PlatformToolset=%%T"
        )
    )
)
if "%PlatformToolset%"=="" set "PlatformToolset=v145"
echo [INFO] Detected PlatformToolset: %PlatformToolset%

:: Locate Premake binary
set "PREMAKE_EXE=%ENGINE_ROOT%\ThirdParty\Premake\Windows\premake5.exe"
if not exist "%PREMAKE_EXE%" (
    echo [ERROR] Premake executable not found at "%PREMAKE_EXE%".
    pause
    exit /b 1
)

echo [=== Generating Visual Studio solution with Premake... ===]
"%PREMAKE_EXE%" --file=premake5.lua vs2022
if %errorlevel% neq 0 (
    echo [ERROR] Premake generation failed.
    pause
    exit /b 1
)

echo [SUCCESS] Project files generated at Artifacts/Intermediate/ProjectFiles/vs2022/TopDownTemplate.sln
pause
