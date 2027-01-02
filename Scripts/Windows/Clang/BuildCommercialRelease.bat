@echo off
title Building TimeEngine Commercial Release (Clang Dist)
echo [=== Building TimeEngine Commercial Release (Clang Dist) ===]

:: Go to root (3 directories back from Scripts/Windows/Clang/)
cd /d "%~dp0\..\..\.."
set "ROOT_DIR=%CD%"

:: Check for Solution
set "SLN_PATH=%ROOT_DIR%\Artifacts\Intermediate\ProjectFiles\vs2022\TimeEngine.sln"
if not exist "%SLN_PATH%" if exist "%ROOT_DIR%\TimeEngine.sln" set "SLN_PATH=%ROOT_DIR%\TimeEngine.sln"
if not exist "%SLN_PATH%" (
    echo [ERROR] Solution file not found. Please run Scripts\Windows\Clang\Build.bat first.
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

:: Find MSBuild path using vswhere dynamically via environment, registry & mounted drives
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

if "%VSWHERE%"=="" (
    echo [ERROR] vswhere.exe not found on any drive or registry.
    pause
    exit /b 1
)

for /f "usebackq tokens=*" %%i in (`"%VSWHERE%" -latest -products * -requires Microsoft.Component.MSBuild -property installationPath`) do (
    set "VS_INSTALL_DIR=%%i"
)

if "%VS_INSTALL_DIR%"=="" (
    echo [ERROR] Could not locate a Visual Studio installation with MSBuild.
    pause
    exit /b 1
)

if not exist "%VS_INSTALL_DIR%\Common7\Tools\VsDevCmd.bat" (
    echo [ERROR] VsDevCmd.bat not found in "%VS_INSTALL_DIR%".
    pause
    exit /b 1
)

echo [INFO] Found Visual Studio at: %VS_INSTALL_DIR%
echo [INFO] Setting up Build Environment...
call "%VS_INSTALL_DIR%\Common7\Tools\VsDevCmd.bat" -arch=x64 -host_arch=x64 -no_logo

:: Build Solution
set /a BUILD_JOBS=%NUMBER_OF_PROCESSORS% / 2
if %BUILD_JOBS% lss 1 set BUILD_JOBS=1
if %BUILD_JOBS% gtr 4 set BUILD_JOBS=4
echo [=== Building TimeEngine.sln (Clang Dist|x64, max %BUILD_JOBS% parallel jobs)... ===]
echo [Note: This may take a few minutes...]
msbuild "%SLN_PATH%" /p:Configuration=Dist /p:Platform=x64 /p:PlatformToolset=ClangCL /p:UseMultiToolTask=true /p:CL_MPCount=%BUILD_JOBS% /t:Rebuild /m:%BUILD_JOBS%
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
set "BUILD_OUTPUT=%ROOT_DIR%\Artifacts\Bin\Dist-windows-x86_64-clangcl\TimeEditor"
if not exist "%BUILD_OUTPUT%\TimeEditor.exe" set "BUILD_OUTPUT=%ROOT_DIR%\Artifacts\Bin\Dist-windows-x86_64-vs2022\TimeEditor"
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
