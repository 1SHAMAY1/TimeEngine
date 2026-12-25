@echo off
setlocal enabledelayedexpansion

:: Go to root (3 directories back from Scripts/Windows/MinGW/)
cd /d "%~dp0\..\..\.."
set "ROOT_DIR=%CD%"
set "SCRIPT_DIR=%ROOT_DIR%\Scripts\Windows\MinGW"

:: ========== Parse CLI Arguments ==========
set "BUILD_CONFIG=Debug"
set "MAKE_CONFIG=debug"
set "GRAPHICS_API=all"
set "UI_BACKEND=all"

:parse_args
if "%~1"=="" goto :args_done
set "ARG=%~1"

if /i "!ARG!"=="Debug" (
    set "BUILD_CONFIG=Debug"
    set "MAKE_CONFIG=debug"
    shift
    goto :parse_args
)
if /i "!ARG!"=="Release" (
    set "BUILD_CONFIG=Release"
    set "MAKE_CONFIG=release"
    shift
    goto :parse_args
)
if /i "!ARG!"=="Dist" (
    set "BUILD_CONFIG=Dist"
    set "MAKE_CONFIG=dist"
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

title Rebuilding TimeEngine (MinGW %BUILD_CONFIG%)
echo [=== Rebuilding TimeEngine: Full Clean + CMake + Premake + Rebuild (MinGW %BUILD_CONFIG%) ===]
echo [INFO] Config: %BUILD_CONFIG% ^| Graphics API: %GRAPHICS_API% ^| UI Backend: %UI_BACKEND%

:: ========== Full Clean ==========
echo [INFO] Cleaning previous build artifacts, CMake, and Makefile/project files...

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

:: ========== Locate MinGW / MSYS2 / GCC dynamically via PATH, Environment & Drives ==========
set "GCC_PATH="

:: 1. Check system PATH first
for /f "tokens=*" %%i in ('where gcc 2^>nul') do (
    if not defined GCC_PATH set "GCC_PATH=%%~dpi"
)

:: 2. Check standard environment variables
if not defined GCC_PATH (
    if defined MINGW_HOME   if exist "%MINGW_HOME%\bin\gcc.exe"          set "GCC_PATH=%MINGW_HOME%\bin"
    if defined MINGW64_HOME if exist "%MINGW64_HOME%\bin\gcc.exe"       set "GCC_PATH=%MINGW64_HOME%\bin"
    if defined MSYS2_HOME   if exist "%MSYS2_HOME%\mingw64\bin\gcc.exe" set "GCC_PATH=%MSYS2_HOME%\mingw64\bin"
    if defined MSYS_HOME    if exist "%MSYS_HOME%\mingw64\bin\gcc.exe"  set "GCC_PATH=%MSYS_HOME%\mingw64\bin"
)

:: 3. Dynamically discover all active system drives without hardcoding drive letters
if not defined GCC_PATH (
    for /f "tokens=*" %%d in ('powershell -NoProfile -Command "[System.IO.DriveInfo]::GetDrives() | Where-Object { $_.IsReady } | ForEach-Object { $_.Name.TrimEnd('\') }" 2^>nul') do (
        for %%s in (
            "%%d\MinGW\bin"
            "%%d\mingw64\bin"
            "%%d\mingw32\bin"
            "%%d\msys64\mingw64\bin"
            "%%d\msys64\ucrt64\bin"
            "%%d\msys64\mingw32\bin"
            "%%d\tools\msys64\mingw64\bin"
            "%%d\ProgramData\chocolatey\lib\mingw\tools\install\mingw64\bin"
        ) do (
            if not defined GCC_PATH if exist "%%~s\gcc.exe" (
                set "GCC_PATH=%%~s"
            )
        )
    )
)

if defined GCC_PATH (
    echo [INFO] Found MinGW GCC at "!GCC_PATH!"
    set "PATH=!GCC_PATH!;!PATH!"
) else (
    echo [ERROR] MinGW GCC was not found in PATH, environment variables, or on any drive.
    echo [INFO] Please ensure gcc is available in your PATH or set MINGW_HOME.
    if not defined CI pause
    exit /b 1
)

:: Locate make executable dynamically
set "MAKE_EXE=mingw32-make"
where mingw32-make >nul 2>&1
if !errorlevel! neq 0 (
    where make >nul 2>&1
    if !errorlevel! equ 0 set "MAKE_EXE=make"
)

:: ========== Logger ==========
echo [=== CMake configure/build: Logger ===]
cd /d "%ROOT_DIR%\ThirdParty\Customizable_Logger"
if not exist build mkdir build
cd /d "%ROOT_DIR%\ThirdParty\Customizable_Logger\build"

cmake .. -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=%CMAKE_CONFIG% -DCMAKE_C_COMPILER=gcc -DCMAKE_CXX_COMPILER=g++ -DCMAKE_MAKE_PROGRAM="!MAKE_EXE!"
if !errorlevel! neq 0 (
    echo [ERROR] Logger CMake configuration failed.
    if not defined CI pause
    exit /b 1
)

"!MAKE_EXE!" SHELL=cmd.exe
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

cmake ../glfw -G "MinGW Makefiles" -DGLFW_BUILD_DOCS=OFF -DGLFW_BUILD_TESTS=OFF -DGLFW_BUILD_EXAMPLES=OFF -DCMAKE_BUILD_TYPE=%CMAKE_CONFIG% -DCMAKE_C_COMPILER=gcc -DCMAKE_CXX_COMPILER=g++ -DCMAKE_MAKE_PROGRAM="!MAKE_EXE!"
if !errorlevel! neq 0 (
    echo [ERROR] GLFW CMake configuration failed.
    if not defined CI pause
    exit /b 1
)

"!MAKE_EXE!" SHELL=cmd.exe
if !errorlevel! neq 0 (
    echo [ERROR] GLFW build failed.
    if not defined CI pause
    exit /b 1
)
cd /d "%ROOT_DIR%"

:: ========== Premake ==========
set "MAKEFILE_DIR=%ROOT_DIR%\Artifacts\Intermediate\ProjectFiles\gmake2"
set "STAMP_FILE=%MAKEFILE_DIR%\.premake_flags.stamp"

echo [=== Generating Makefiles with Premake (Graphics API: %GRAPHICS_API%, UI Backend: %UI_BACKEND%) ===]
"ThirdParty\Premake\Windows\premake5.exe" --graphics-api=%GRAPHICS_API% --ui-backend=%UI_BACKEND% gmake2
if !errorlevel! neq 0 (
    echo [ERROR] Premake generation failed.
    if not defined CI pause
    exit /b 1
)

if not exist "%MAKEFILE_DIR%" mkdir "%MAKEFILE_DIR%"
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

:: ========== Full Clean + Rebuild (TEHT + MinGW Make) ==========
echo [INFO] Cleaning Makefiles target (%BUILD_CONFIG%)...
"!MAKE_EXE!" -C "%MAKEFILE_DIR%" SHELL=cmd.exe config=%MAKE_CONFIG% clean

echo [INFO] Building TEHT reflection generator first...
"!MAKE_EXE!" -C "%MAKEFILE_DIR%" SHELL=cmd.exe config=%MAKE_CONFIG% TEHT -j%NUMBER_OF_PROCESSORS%
if !errorlevel! neq 0 (
    echo [ERROR] TEHT build failed!
    if not defined CI pause
    exit /b 1
)

set "TEHT_EXE=%ROOT_DIR%\Artifacts\Bin\%BUILD_CONFIG%-windows-x86_64-gmake2\TEHT\TEHT.exe"
if exist "%TEHT_EXE%" (
    echo [INFO] Generating reflection files via TEHT...
    "%TEHT_EXE%" --root "%ROOT_DIR%" --module Engine --include-root "%ROOT_DIR%\Engine\Source" --scan "%ROOT_DIR%\Engine\Source\Runtime" --scan "%ROOT_DIR%\Engine\Source\Framework" --out-dir "%ROOT_DIR%\Artifacts\Generated\Reflection" --cache "%ROOT_DIR%\Artifacts\Intermediate\TEHT\Engine.teht_cache"
    if !errorlevel! neq 0 (
        echo [ERROR] TEHT reflection generation failed!
        if not defined CI pause
        exit /b 1
    )
)

echo [INFO] Running full !MAKE_EXE! (%BUILD_CONFIG%)...
"!MAKE_EXE!" -C "%MAKEFILE_DIR%" SHELL=cmd.exe config=%MAKE_CONFIG% -j%NUMBER_OF_PROCESSORS%
if !errorlevel! neq 0 (
    echo [ERROR] Rebuild failed!
    if not defined CI pause
    exit /b 1
)

echo.
echo [SUCCESS] Rebuild completed successfully.
if not defined CI pause
exit /b 0
