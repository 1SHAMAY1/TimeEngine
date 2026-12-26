@echo off
setlocal enabledelayedexpansion

:: Go to root (3 directories back from Scripts/Windows/Clang/)
cd /d "%~dp0\..\..\.."
set "ROOT_DIR=%CD%"
set "SCRIPT_DIR=%ROOT_DIR%\Scripts\Windows\Clang"

:: ========== Parse CLI Arguments ==========
set "BUILD_CONFIG=Debug"
set "GRAPHICS_API=all"
set "UI_BACKEND=all"

:parse_args
if "%~1"=="" goto :args_done
set "ARG=%~1"

if /i "!ARG!"=="Debug" (
    set "BUILD_CONFIG=Debug"
    shift
    goto :parse_args
)
if /i "!ARG!"=="Release" (
    set "BUILD_CONFIG=Release"
    shift
    goto :parse_args
)
if /i "!ARG!"=="Dist" (
    set "BUILD_CONFIG=Dist"
    shift
    goto :parse_args
)

if /i "!ARG!"=="--graphics-api" (
    if not "%~2"=="" (
        set "GRAPHICS_API=%~2"
        shift
    )
    shift
    goto :parse_args
)
if /i "!ARG:~0,15!"=="--graphics-api=" (
    set "GRAPHICS_API=!ARG:~15!"
    shift
    goto :parse_args
)

if /i "!ARG!"=="--ui-backend" (
    if not "%~2"=="" (
        set "UI_BACKEND=%~2"
        shift
    )
    shift
    goto :parse_args
)
if /i "!ARG:~0,13!"=="--ui-backend=" (
    set "UI_BACKEND=!ARG:~13!"
    shift
    goto :parse_args
)

:: Bare graphics API / UI backend shorthands
if /i "!ARG!"=="dx11" set "GRAPHICS_API=dx11"
if /i "!ARG!"=="opengl" set "GRAPHICS_API=opengl"
if /i "!ARG!"=="vulkan" set "GRAPHICS_API=vulkan"
if /i "!ARG!"=="opengles" set "GRAPHICS_API=opengles"
if /i "!ARG!"=="metal" set "GRAPHICS_API=metal"
if /i "!ARG!"=="all" set "GRAPHICS_API=all"
if /i "!ARG!"=="imgui" set "UI_BACKEND=imgui"
if /i "!ARG!"=="forgeui" set "UI_BACKEND=forgeui"

shift
goto :parse_args

:args_done
set "CMAKE_CONFIG=Debug"
if /i not "%BUILD_CONFIG%"=="Debug" set "CMAKE_CONFIG=Release"

title Rebuilding TimeEngine (ClangCL %BUILD_CONFIG%)
echo [=== Rebuilding TimeEngine: Full Clean + CMake + Premake + Rebuild (ClangCL %BUILD_CONFIG%) ===]
echo [INFO] Config: %BUILD_CONFIG% ^| Graphics API: %GRAPHICS_API% ^| UI Backend: %UI_BACKEND%

:: ========== Full Clean ==========
echo [INFO] Cleaning previous build artifacts, CMake, and Visual Studio files...

rd /s /q "%ROOT_DIR%\Artifacts\Bin" >nul 2>&1
rd /s /q "%ROOT_DIR%\Artifacts\Intermediate" >nul 2>&1

rd /s /q "%ROOT_DIR%\ThirdParty\Customizable_Logger\build" >nul 2>&1
rd /s /q "%ROOT_DIR%\ThirdParty\Customizable_Logger\bin" >nul 2>&1
rd /s /q "%ROOT_DIR%\ThirdParty\Customizable_Logger\lib" >nul 2>&1
del /f /q "%ROOT_DIR%\ThirdParty\Customizable_Logger\CMakeCache.txt" >nul 2>&1
rd /s /q "%ROOT_DIR%\ThirdParty\Customizable_Logger\CMakeFiles" >nul 2>&1
del /f /q "%ROOT_DIR%\ThirdParty\Customizable_Logger\Makefile" >nul 2>&1
del /f /q "%ROOT_DIR%\ThirdParty\Customizable_Logger\cmake_install.cmake" >nul 2>&1

rd /s /q "%ROOT_DIR%\ThirdParty\GLFW\build" >nul 2>&1
rd /s /q "%ROOT_DIR%\ThirdParty\bin" >nul 2>&1
del /f /q "%ROOT_DIR%\ThirdParty\GLFW\CMakeCache.txt" >nul 2>&1
rd /s /q "%ROOT_DIR%\ThirdParty\GLFW\CMakeFiles" >nul 2>&1
del /f /q "%ROOT_DIR%\ThirdParty\GLFW\Makefile" >nul 2>&1
del /f /q "%ROOT_DIR%\ThirdParty\GLFW\cmake_install.cmake" >nul 2>&1

for /r "%ROOT_DIR%" %%f in (*.sln) do del /f /q "%%f" >nul 2>&1
for /r "%ROOT_DIR%" %%f in (*.vcxproj) do del /f /q "%%f" >nul 2>&1
for /r "%ROOT_DIR%" %%f in (*.vcxproj.filters) do del /f /q "%%f" >nul 2>&1
for /r "%ROOT_DIR%" %%f in (*.vcxproj.user) do del /f /q "%%f" >nul 2>&1

for /r "%ROOT_DIR%" %%f in (Makefile) do del /f /q "%%f" >nul 2>&1
for /r "%ROOT_DIR%" %%f in (*.make) do del /f /q "%%f" >nul 2>&1

rd /s /q "%ROOT_DIR%\.vs" >nul 2>&1

echo [SUCCESS] Cleanup complete.

:: ========== Locate vswhere dynamically via environment, registry & mounted drives ==========
set "VSWHERE="
if exist "%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if "!VSWHERE!"=="" if exist "%ProgramFiles%\Microsoft Visual Studio\Installer\vswhere.exe" set "VSWHERE=%ProgramFiles%\Microsoft Visual Studio\Installer\vswhere.exe"
if "!VSWHERE!"=="" (
    for /f "tokens=*" %%i in ('where vswhere 2^>nul') do if "!VSWHERE!"=="" set "VSWHERE=%%i"
)
if "!VSWHERE!"=="" (
    for /f "tokens=2*" %%a in ('reg query "HKLM\SOFTWARE\Microsoft\Windows\CurrentVersion\App Paths\vswhere.exe" /ve 2^>nul ^| findstr /i "REG_"') do (
        if exist "%%b" set "VSWHERE=%%b"
    )
)
if "!VSWHERE!"=="" (
    for /f "tokens=2*" %%a in ('reg query "HKLM\SOFTWARE\WOW6432Node\Microsoft\Windows\CurrentVersion\App Paths\vswhere.exe" /ve 2^>nul ^| findstr /i "REG_"') do (
        if exist "%%b" set "VSWHERE=%%b"
    )
)
if "!VSWHERE!"=="" (
    for /f "tokens=1*" %%a in ('fsutil fsinfo drives 2^>nul') do (
        for %%d in (%%b) do (
            if "!VSWHERE!"=="" if exist "%%dProgram Files (x86)\Microsoft Visual Studio\Installer\vswhere.exe" set "VSWHERE=%%dProgram Files (x86)\Microsoft Visual Studio\Installer\vswhere.exe"
            if "!VSWHERE!"=="" if exist "%%dProgram Files\Microsoft Visual Studio\Installer\vswhere.exe" set "VSWHERE=%%dProgram Files\Microsoft Visual Studio\Installer\vswhere.exe"
            if "!VSWHERE!"=="" if exist "%%dVisualStudio\Installer\vswhere.exe" set "VSWHERE=%%dVisualStudio\Installer\vswhere.exe"
            if "!VSWHERE!"=="" if exist "%%dMicrosoft Visual Studio\Installer\vswhere.exe" set "VSWHERE=%%dMicrosoft Visual Studio\Installer\vswhere.exe"
        )
    )
)

if "!VSWHERE!"=="" (
    echo [ERROR] vswhere.exe not found on any drive or registry.
    if not defined CI pause
    exit /b 1
)

set "VS_INSTALL_DIR="
for /f "usebackq tokens=*" %%i in (`"!VSWHERE!" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do (
    if exist "%%i\MSBuild\Current\Bin\amd64\MSBuild.exe" set "VS_INSTALL_DIR=%%i"
    if "!VS_INSTALL_DIR!"=="" if exist "%%i\MSBuild\Current\Bin\MSBuild.exe" set "VS_INSTALL_DIR=%%i"
)
if "!VS_INSTALL_DIR!"=="" (
    for /f "usebackq tokens=*" %%i in (`"!VSWHERE!" -latest -products * -requires Microsoft.Component.MSBuild -property installationPath`) do (
        if exist "%%i\MSBuild\Current\Bin\amd64\MSBuild.exe" set "VS_INSTALL_DIR=%%i"
        if "!VS_INSTALL_DIR!"=="" if exist "%%i\MSBuild\Current\Bin\MSBuild.exe" set "VS_INSTALL_DIR=%%i"
    )
)

if "!VS_INSTALL_DIR!"=="" (
    echo [ERROR] Could not locate a Visual Studio installation with MSBuild.
    if not defined CI pause
    exit /b 1
)

set "MSBUILD_PATH=!VS_INSTALL_DIR!\MSBuild\Current\Bin\amd64\MSBuild.exe"
if not exist "!MSBUILD_PATH!" (
    set "MSBUILD_PATH=!VS_INSTALL_DIR!\MSBuild\Current\Bin\MSBuild.exe"
)

if exist "!VS_INSTALL_DIR!\Common7\Tools\VsDevCmd.bat" (
    if not defined VSCMD_VER (
        echo [INFO] Found Visual Studio at "!VS_INSTALL_DIR!"
        echo [INFO] Initializing MSVC build environment...
        call "!VS_INSTALL_DIR!\Common7\Tools\VsDevCmd.bat" -arch=x64 -host_arch=x64 -no_logo
    )
)

:: ========== Logger ==========
echo [=== CMake configure/build: Logger ===]
cd /d "%ROOT_DIR%\ThirdParty\Customizable_Logger"
if not exist build mkdir build
cd /d "%ROOT_DIR%\ThirdParty\Customizable_Logger\build"

if defined VSCMD_VER (
    cmake .. -G "NMake Makefiles" -DCMAKE_BUILD_TYPE=%CMAKE_CONFIG% -DCMAKE_C_COMPILER=clang-cl -DCMAKE_CXX_COMPILER=clang-cl -DCMAKE_C_FLAGS="/Z7" -DCMAKE_CXX_FLAGS="/Z7"
) else (
    cmake .. -G "Visual Studio 17 2022" -T ClangCL -A x64
)
if !errorlevel! neq 0 (
    echo [ERROR] Logger CMake configuration failed.
    if not defined CI pause
    exit /b 1
)

cmake --build . --config %CMAKE_CONFIG%
if !errorlevel! neq 0 (
    echo [ERROR] Logger build failed.
    if not defined CI pause
    exit /b 1
)
cd /d "%ROOT_DIR%"

:: ========== GLFW ==========
echo [=== CMake configure/build: GLFW ===]
cd /d "%ROOT_DIR%\ThirdParty\GLFW"
if not exist build mkdir build
cd /d "%ROOT_DIR%\ThirdParty\GLFW\build"

if defined VSCMD_VER (
    cmake ../glfw -G "NMake Makefiles" -DCMAKE_BUILD_TYPE=%CMAKE_CONFIG% -DCMAKE_C_COMPILER=clang-cl -DCMAKE_CXX_COMPILER=clang-cl -DGLFW_BUILD_DOCS=OFF -DGLFW_BUILD_TESTS=OFF -DGLFW_BUILD_EXAMPLES=OFF -DCMAKE_C_FLAGS="/Z7 /FS" -DCMAKE_CXX_FLAGS="/Z7 /FS"
) else (
    cmake ../glfw -G "Visual Studio 17 2022" -T ClangCL -A x64 -DGLFW_BUILD_DOCS=OFF -DGLFW_BUILD_TESTS=OFF -DGLFW_BUILD_EXAMPLES=OFF
)
if !errorlevel! neq 0 (
    echo [ERROR] GLFW CMake configuration failed.
    if not defined CI pause
    exit /b 1
)

cmake --build . --config %CMAKE_CONFIG%
if !errorlevel! neq 0 (
    echo [ERROR] GLFW build failed.
    if not defined CI pause
    exit /b 1
)
cd /d "%ROOT_DIR%"

:: ========== Premake ==========
set "PROJ_DIR=%ROOT_DIR%\Artifacts\Intermediate\ProjectFiles\vs2022"
set "SLN_PATH=%PROJ_DIR%\TimeEngine.sln"
set "STAMP_FILE=%PROJ_DIR%\.premake_flags.stamp"

echo [=== Generating Visual Studio solution with Premake (Graphics API: %GRAPHICS_API%, UI Backend: %UI_BACKEND%) ===]
"ThirdParty\Premake\Windows\premake5.exe" --graphics-api=%GRAPHICS_API% --ui-backend=%UI_BACKEND% vs2022
if !errorlevel! neq 0 (
    echo [ERROR] Premake generation failed.
    if not defined CI pause
    exit /b 1
)

if not exist "%PROJ_DIR%" mkdir "%PROJ_DIR%"
> "%STAMP_FILE%" echo graphics-api=%GRAPHICS_API%;ui-backend=%UI_BACKEND%

:: ========== Full Rule Check ==========
if exist "ThirdParty\Premake\Windows\premake5.exe" (
    echo [INFO] Running full architecture and code safety rule check...
    "ThirdParty\Premake\Windows\premake5.exe" --file="Premake5.lua" check-rules
    if !errorlevel! neq 0 (
        echo [ERROR] Rule check failed! Rebuild aborted.
        if not defined CI pause
        exit /b 1
    )
)

:: ========== Full MSBuild Rebuild (ClangCL) ==========
set /a CLANG_JOBS=%NUMBER_OF_PROCESSORS% * 3 / 4
if !CLANG_JOBS! lss 1 set CLANG_JOBS=1
echo [INFO] Running full MSBuild Rebuild with ClangCL toolset (%BUILD_CONFIG%, max !CLANG_JOBS! parallel jobs)...
"!MSBUILD_PATH!" "%SLN_PATH%" /t:Rebuild /p:Configuration=%BUILD_CONFIG% /p:Platform=x64 /p:PlatformToolset=ClangCL /p:UseMultiToolTask=true /p:CL_MPCount=!CLANG_JOBS! /m:!CLANG_JOBS!
if !errorlevel! neq 0 (
    echo [ERROR] Rebuild failed!
    if not defined CI pause
    exit /b 1
)

echo.
echo [SUCCESS] Rebuild completed successfully.
if not defined CI pause
exit /b 0
