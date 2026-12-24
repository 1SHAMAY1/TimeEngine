@echo off
title Generating TimeEngine Workspace

echo [=== Generating TimeEngine Workspace: Clean + CMake + Premake ===]

:: Go to root (3 directories back from Scripts/Windows/MSVC/)
cd /d "%~dp0\..\..\.."
set "ROOT_DIR=%CD%"
set "SCRIPT_DIR=%ROOT_DIR%\Scripts\Windows\MSVC"

:: ========== Clean (inlined instead of calling CleanProjectFiles.bat) ==========
echo [INFO] Cleaning previous build artifacts, CMake, and Visual Studio files...

:: === Root build & intermediate folders ===
rd /s /q "%ROOT_DIR%\Artifacts" >nul 2>&1
rd /s /q "%ROOT_DIR%\.vs" >nul 2>&1

:: === Logger CMake cleanup ===
rd /s /q "%ROOT_DIR%\ThirdParty\Customizable_Logger\build" >nul 2>&1
rd /s /q "%ROOT_DIR%\ThirdParty\Customizable_Logger\bin" >nul 2>&1
rd /s /q "%ROOT_DIR%\ThirdParty\Customizable_Logger\lib" >nul 2>&1
del /f /q "%ROOT_DIR%\ThirdParty\Customizable_Logger\CMakeCache.txt" >nul 2>&1
rd /s /q "%ROOT_DIR%\ThirdParty\Customizable_Logger\CMakeFiles" >nul 2>&1
del /f /q "%ROOT_DIR%\ThirdParty\Customizable_Logger\Makefile" >nul 2>&1
del /f /q "%ROOT_DIR%\ThirdParty\Customizable_Logger\cmake_install.cmake" >nul 2>&1

:: === GLFW CMake cleanup ===
rd /s /q "%ROOT_DIR%\ThirdParty\GLFW\build" >nul 2>&1
rd /s /q "%ROOT_DIR%\ThirdParty\bin" >nul 2>&1
del /f /q "%ROOT_DIR%\ThirdParty\GLFW\CMakeCache.txt" >nul 2>&1
rd /s /q "%ROOT_DIR%\ThirdParty\GLFW\CMakeFiles" >nul 2>&1
del /f /q "%ROOT_DIR%\ThirdParty\GLFW\Makefile" >nul 2>&1
del /f /q "%ROOT_DIR%\ThirdParty\GLFW\cmake_install.cmake" >nul 2>&1

:: === Legacy Visual Studio generated files (from entire tree if any) ===
for /r "%ROOT_DIR%" %%f in (*.sln) do del /f /q "%%f" >nul 2>&1
for /r "%ROOT_DIR%" %%f in (*.vcxproj) do del /f /q "%%f" >nul 2>&1
for /r "%ROOT_DIR%" %%f in (*.vcxproj.filters) do del /f /q "%%f" >nul 2>&1
for /r "%ROOT_DIR%" %%f in (*.vcxproj.user) do del /f /q "%%f" >nul 2>&1

echo [SUCCESS] Cleanup complete.

:: ========== Locate vswhere dynamically via environment, registry & mounted drives ==========
set "VSWHERE="
if exist "%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if "%VSWHERE%"=="" if exist "%ProgramFiles%\Microsoft Visual Studio\Installer\vswhere.exe" set "VSWHERE=%ProgramFiles%\Microsoft Visual Studio\Installer\vswhere.exe"
if "%VSWHERE%"=="" (
    for /f "tokens=*" %%i in ('where vswhere 2^>nul') do set "VSWHERE=%%i"
)
if "%VSWHERE%"=="" (
    for /f "tokens=2*" %%a in ('reg query "HKLM\SOFTWARE\Microsoft\Windows\CurrentVersion\App Paths\vswhere.exe" /ve 2^>nul ^| findstr /i "REG_"') do (
        if exist "%%b" set "VSWHERE=%%b"
    )
)
if "%VSWHERE%"=="" (
    for /f "tokens=2*" %%a in ('reg query "HKLM\SOFTWARE\WOW6432Node\Microsoft\Windows\CurrentVersion\App Paths\vswhere.exe" /ve 2^>nul ^| findstr /i "REG_"') do (
        if exist "%%b" set "VSWHERE=%%b"
    )
)
if "%VSWHERE%"=="" (
    for /f "tokens=1*" %%a in ('fsutil fsinfo drives 2^>nul') do (
        for %%d in (%%b) do (
            if "%VSWHERE%"=="" if exist "%%dProgram Files (x86)\Microsoft Visual Studio\Installer\vswhere.exe" set "VSWHERE=%%dProgram Files (x86)\Microsoft Visual Studio\Installer\vswhere.exe"
            if "%VSWHERE%"=="" if exist "%%dProgram Files\Microsoft Visual Studio\Installer\vswhere.exe" set "VSWHERE=%%dProgram Files\Microsoft Visual Studio\Installer\vswhere.exe"
            if "%VSWHERE%"=="" if exist "%%dVisualStudio\Installer\vswhere.exe" set "VSWHERE=%%dVisualStudio\Installer\vswhere.exe"
            if "%VSWHERE%"=="" if exist "%%dMicrosoft Visual Studio\Installer\vswhere.exe" set "VSWHERE=%%dMicrosoft Visual Studio\Installer\vswhere.exe"
        )
    )
)

set "VS_INSTALL_DIR="
if not "%VSWHERE%"=="" (
    for /f "usebackq tokens=*" %%i in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do (
        if exist "%%i\Common7\Tools\VsDevCmd.bat" set "VS_INSTALL_DIR=%%i"
    )
    if "%VS_INSTALL_DIR%"=="" (
        for /f "usebackq tokens=*" %%i in (`"%VSWHERE%" -latest -products * -requires Microsoft.Component.MSBuild -property installationPath`) do (
            if exist "%%i\Common7\Tools\VsDevCmd.bat" set "VS_INSTALL_DIR=%%i"
        )
    )
)

if not "%VS_INSTALL_DIR%"=="" (
    if exist "%VS_INSTALL_DIR%\Common7\Tools\VsDevCmd.bat" (
        if "%VSCMD_VER%"=="" (
            echo [INFO] Found Visual Studio at "%VS_INSTALL_DIR%"
            echo [INFO] Initializing MSVC build environment...
            call "%VS_INSTALL_DIR%\Common7\Tools\VsDevCmd.bat" -arch=x64 -host_arch=x64 -no_logo
        )
    )
)

:: Allow specifying graphics API or PlatformToolset via command-line argument or environment variable
set "GRAPHICS_API=all"
for %%a in (%*) do (
    if /i "%%a"=="dx11" set "GRAPHICS_API=dx11"
    if /i "%%a"=="opengl" set "GRAPHICS_API=opengl"
    if /i "%%a"=="vulkan" set "GRAPHICS_API=vulkan"
    if /i "%%a"=="opengles" set "GRAPHICS_API=opengles"
    if /i "%%a"=="metal" set "GRAPHICS_API=metal"
    if /i "%%a"=="all" set "GRAPHICS_API=all"
    if /i "%%a"=="--graphics-api=dx11" set "GRAPHICS_API=dx11"
    if /i "%%a"=="--graphics-api=opengl" set "GRAPHICS_API=opengl"
    if /i "%%a"=="--graphics-api=vulkan" set "GRAPHICS_API=vulkan"
    if /i "%%a"=="--graphics-api=opengles" set "GRAPHICS_API=opengles"
    if /i "%%a"=="--graphics-api=metal" set "GRAPHICS_API=metal"
    if /i "%%a"=="--graphics-api=all" set "GRAPHICS_API=all"
)

if not "%~1"=="" (
    set "_arg1=%~1"
    if not "!_arg1:~0,1!"=="-" if not "!_arg1:~0,1!"=="/" if "!_arg1:=!"=="!_arg1!" (
        if /i not "%~1"=="dx11" if /i not "%~1"=="opengl" if /i not "%~1"=="vulkan" if /i not "%~1"=="opengles" if /i not "%~1"=="metal" if /i not "%~1"=="all" (
            set "PlatformToolset=%~1"
        )
    )
)

:: Auto-detect platform toolset dynamically from VCToolsVersion or MSBuild directory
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
if "%PlatformToolset%"=="" if not "%VS_INSTALL_DIR%"=="" (
    for /d %%P in ("%VS_INSTALL_DIR%\MSBuild\Microsoft\VC\*\Platforms\x64\PlatformToolsets\v*") do (
        set "PlatformToolset=%%~nxP"
    )
)
if not "%PlatformToolset%"=="" echo [INFO] Detected PlatformToolset: %PlatformToolset%
set "UI_BACKEND=%~2"
if "%UI_BACKEND%"=="" set "UI_BACKEND=all"
echo [INFO] Target Graphics API: %GRAPHICS_API%
echo [INFO] Target UI Backend: %UI_BACKEND%

:: ========== Logger ==========
echo [=== CMake configure/build: Logger ===]
cd "%ROOT_DIR%\ThirdParty\Customizable_Logger"
if not exist build mkdir build
cd build

if not "%VSCMD_VER%"=="" (
    cmake .. -G "NMake Makefiles" -DCMAKE_C_FLAGS="/Z7" -DCMAKE_CXX_FLAGS="/Z7"
) else (
    cmake .. -G "Visual Studio 17 2022" -A x64 -DCMAKE_C_FLAGS="/Z7" -DCMAKE_CXX_FLAGS="/Z7"
)

if %errorlevel% neq 0 (
    echo [ERROR] Logger CMake configuration failed.
    pause
    exit /b 1
)

cmake --build . --config Debug
if %errorlevel% neq 0 (
    echo [ERROR] Logger build failed.
    pause
    exit /b 1
)
cd "%ROOT_DIR%"

:: ========== GLFW ==========
echo [=== CMake configure/build: GLFW ===]
cd "%ROOT_DIR%\ThirdParty\GLFW"
if not exist build mkdir build
cd build

if not "%VSCMD_VER%"=="" (
    cmake ../glfw -G "NMake Makefiles" -DGLFW_BUILD_DOCS=OFF -DGLFW_BUILD_TESTS=OFF -DGLFW_BUILD_EXAMPLES=OFF -DCMAKE_C_FLAGS="/Z7 /FS" -DCMAKE_CXX_FLAGS="/Z7 /FS"
) else (
    cmake ../glfw -G "Visual Studio 17 2022" -A x64 -DGLFW_BUILD_DOCS=OFF -DGLFW_BUILD_TESTS=OFF -DGLFW_BUILD_EXAMPLES=OFF -DCMAKE_C_FLAGS="/Z7 /FS" -DCMAKE_CXX_FLAGS="/Z7 /FS"
)

if %errorlevel% neq 0 (
    echo [ERROR] GLFW CMake configuration failed.
    pause
    exit /b 1
)

cmake --build . --config Debug
if %errorlevel% neq 0 (
    echo [ERROR] GLFW build failed.
    pause
    exit /b 1
)
cd "%ROOT_DIR%"

:: ========== Premake ==========
echo [=== Generating Visual Studio solution with Premake (Graphics API: %GRAPHICS_API%, UI Backend: %UI_BACKEND%)... ===]
ThirdParty\Premake\Windows\premake5.exe --graphics-api=%GRAPHICS_API% --ui-backend=%UI_BACKEND% vs2022
if %errorlevel% neq 0 (
    echo [ERROR] Premake generation failed.
    pause
    exit /b 1
)

echo [SUCCESS] Setup complete. Open TimeEngine.sln from root to begin development.
pause
