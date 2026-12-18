@echo off
title Building TopDownTemplate (MSVC Release)
echo [=== Building TopDownTemplate (MSVC Release) ===]

:: Go to template root
cd /d "%~dp0\..\..\.."
set "PROJECT_ROOT=%CD%"

set "SLN_PATH=%PROJECT_ROOT%\Artifacts\Intermediate\ProjectFiles\vs2022\TopDownTemplate.sln"
if not exist "%SLN_PATH%" (
    echo [INFO] Solution file not found. Generating project files first...
    call "%PROJECT_ROOT%\Scripts\Windows\MSVC\GenerateProjectFiles.bat"
)

if not exist "%SLN_PATH%" (
    echo [ERROR] Solution file not found at "%SLN_PATH%".
    pause
    exit /b 1
)

:: Locate vswhere dynamically
set "VSWHERE="
if exist "%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if "%VSWHERE%"=="" if exist "%ProgramFiles%\Microsoft Visual Studio\Installer\vswhere.exe" set "VSWHERE=%ProgramFiles%\Microsoft Visual Studio\Installer\vswhere.exe"
if "%VSWHERE%"=="" (
    for /f "tokens=*" %%i in ('where vswhere 2^>nul') do set "VSWHERE=%%i"
)

if "%VSWHERE%"=="" (
    echo [ERROR] vswhere.exe not found.
    pause
    exit /b 1
)

set "VS_INSTALL_DIR="
for /f "usebackq tokens=*" %%i in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do (
    if exist "%%i\Common7\Tools\VsDevCmd.bat" set "VS_INSTALL_DIR=%%i"
)
if "%VS_INSTALL_DIR%"=="" (
    for /f "usebackq tokens=*" %%i in (`"%VSWHERE%" -latest -products * -requires Microsoft.Component.MSBuild -property installationPath`) do (
        if exist "%%i\Common7\Tools\VsDevCmd.bat" set "VS_INSTALL_DIR=%%i"
    )
)

if "%VS_INSTALL_DIR%"=="" (
    echo [ERROR] Could not locate a Visual Studio installation with MSBuild.
    pause
    exit /b 1
)

if exist "%VS_INSTALL_DIR%\Common7\Tools\VsDevCmd.bat" (
    if "%VSCMD_VER%"=="" (
        echo [INFO] Initializing MSVC build environment...
        call "%VS_INSTALL_DIR%\Common7\Tools\VsDevCmd.bat" -arch=x64 -host_arch=x64 -no_logo
    )
)

:: Dynamically detect installed MSVC Platform Toolset from VCToolsVersion
set "TOOLSET_ARG="
if defined VCToolsVersion (
    for /f "tokens=1,2 delims=." %%a in ("%VCToolsVersion%") do (
        set "MAJOR_VER=%%a"
        set "MINOR_VER=%%b"
    )
)
if defined MAJOR_VER if defined MINOR_VER (
    set "TOOLSET_ARG=/p:PlatformToolset=v%MAJOR_VER%%MINOR_VER:~0,1%"
)

echo [INFO] Running MSBuild for TopDownTemplate (Release x64)...
msbuild "%SLN_PATH%" /p:Configuration=Release /p:Platform=x64 %TOOLSET_ARG% /m:4
if %errorlevel% neq 0 (
    echo [ERROR] Build failed!
    pause
    exit /b 1
)

echo.
echo [SUCCESS] Build completed successfully.
pause
