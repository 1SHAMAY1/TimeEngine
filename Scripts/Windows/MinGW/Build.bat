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

title Building TimeEngine (MinGW %BUILD_CONFIG%)
echo [=== Building TimeEngine: Incremental (MinGW %BUILD_CONFIG%) ===]
echo [INFO] Config: %BUILD_CONFIG% ^| Graphics API: %GRAPHICS_API% ^| UI Backend: %UI_BACKEND%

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

:: ========== Incremental ThirdParty Check (Logger & GLFW) ==========
set "EXPECTED_CMAKE_STAMP=mingw-%CMAKE_CONFIG%"
set "LOGGER_STAMP=%ROOT_DIR%\ThirdParty\Customizable_Logger\build\.cmake_config.stamp"
set "NEED_LOGGER=1"
if exist "%ROOT_DIR%\ThirdParty\Customizable_Logger\build\lib\libCustomizable_Logger.a" set "NEED_LOGGER=0"
if "!NEED_LOGGER!"=="0" (
    set "SAVED_LOGGER_STAMP="
    if exist "%LOGGER_STAMP%" set /p SAVED_LOGGER_STAMP=<"%LOGGER_STAMP%"
    if /i not "!SAVED_LOGGER_STAMP!"=="%EXPECTED_CMAKE_STAMP%" (
        echo [INFO] Logger CMake cache config changed ^(!SAVED_LOGGER_STAMP! -^> %EXPECTED_CMAKE_STAMP%^). Rebuilding...
        set "NEED_LOGGER=1"
    )
)

set "GLFW_STAMP=%ROOT_DIR%\ThirdParty\GLFW\build\.cmake_config.stamp"
set "NEED_GLFW=1"
if exist "%ROOT_DIR%\ThirdParty\GLFW\build\src\libglfw3.a" set "NEED_GLFW=0"
if "!NEED_GLFW!"=="0" (
    set "SAVED_GLFW_STAMP="
    if exist "%GLFW_STAMP%" set /p SAVED_GLFW_STAMP=<"%GLFW_STAMP%"
    if /i not "!SAVED_GLFW_STAMP!"=="%EXPECTED_CMAKE_STAMP%" (
        echo [INFO] GLFW CMake cache config changed ^(!SAVED_GLFW_STAMP! -^> %EXPECTED_CMAKE_STAMP%^). Rebuilding...
        set "NEED_GLFW=1"
    )
)

if "!NEED_LOGGER!"=="1" (
    echo [=== CMake configure/build: Logger ^(%EXPECTED_CMAKE_STAMP%^) ===]
    if exist "%ROOT_DIR%\ThirdParty\Customizable_Logger\build" rd /s /q "%ROOT_DIR%\ThirdParty\Customizable_Logger\build"
    mkdir "%ROOT_DIR%\ThirdParty\Customizable_Logger\build"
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
    > "%LOGGER_STAMP%" echo %EXPECTED_CMAKE_STAMP%
    cd /d "%ROOT_DIR%"
) else (
    echo [INFO] Logger library already built ^(%EXPECTED_CMAKE_STAMP%^). Skipping.
)

if "!NEED_GLFW!"=="1" (
    echo [=== CMake configure/build: GLFW ^(%EXPECTED_CMAKE_STAMP%^) ===]
    if exist "%ROOT_DIR%\ThirdParty\GLFW\build" rd /s /q "%ROOT_DIR%\ThirdParty\GLFW\build"
    mkdir "%ROOT_DIR%\ThirdParty\GLFW\build"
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
    > "%GLFW_STAMP%" echo %EXPECTED_CMAKE_STAMP%
    cd /d "%ROOT_DIR%"
) else (
    echo [INFO] GLFW library already built ^(%EXPECTED_CMAKE_STAMP%^). Skipping.
)

:: ========== Incremental Premake Check ==========
set "MAKEFILE_DIR=%ROOT_DIR%\Artifacts\Intermediate\ProjectFiles\gmake2"
set "STAMP_FILE=%MAKEFILE_DIR%\.premake_flags.stamp"
set "EXPECTED_STAMP=graphics-api=%GRAPHICS_API%;ui-backend=%UI_BACKEND%"
set "NEED_PREMAKE=0"
set "PREMAKE_REASON="

if not exist "%MAKEFILE_DIR%\Makefile" (
    set "NEED_PREMAKE=1"
    set "PREMAKE_REASON=Makefile is missing"
)

if "!NEED_PREMAKE!"=="0" (
    if not exist "%STAMP_FILE%" (
        set "NEED_PREMAKE=1"
        set "PREMAKE_REASON=Premake flags stamp is missing"
    ) else (
        set "SAVED_STAMP="
        set /p SAVED_STAMP=<"%STAMP_FILE%"
        if /i not "!SAVED_STAMP!"=="%EXPECTED_STAMP%" (
            set "NEED_PREMAKE=1"
            set "PREMAKE_REASON=Premake flags changed (!SAVED_STAMP! -^> %EXPECTED_STAMP%)"
        )
    )
)

if "!NEED_PREMAKE!"=="0" (
    where git >nul 2>&1
    if !errorlevel! neq 0 (
        set "NEED_PREMAKE=1"
        set "PREMAKE_REASON=git is not available"
    ) else (
        git rev-parse --is-inside-work-tree >nul 2>&1
        if !errorlevel! neq 0 (
            set "NEED_PREMAKE=1"
            set "PREMAKE_REASON=not inside a git work tree"
        ) else (
            for /f "delims=" %%L in ('git status --porcelain -uall 2^>nul') do (
                if "!NEED_PREMAKE!"=="0" (
                    set "LINE=%%L"
                    set "XY=!LINE:~0,2!"
                    set "FILEPATH=!LINE:~3!"
                    set "FILEPATH=!FILEPATH:"=!"

                    if /i not "!FILEPATH:Premake5.lua=!"=="!FILEPATH!" (
                        set "NEED_PREMAKE=1"
                        set "PREMAKE_REASON=Premake5.lua changed"
                    )
                    if "!NEED_PREMAKE!"=="0" if /i not "!FILEPATH:Scripts/Premake/=!"=="!FILEPATH!" (
                        set "NEED_PREMAKE=1"
                        set "PREMAKE_REASON=Scripts/Premake/ changed"
                    )

                    if "!NEED_PREMAKE!"=="0" (
                        set "IS_STRUCTURAL=0"
                        if not "!XY:A=!"=="!XY!" set "IS_STRUCTURAL=1"
                        if not "!XY:D=!"=="!XY!" set "IS_STRUCTURAL=1"
                        if not "!XY:R=!"=="!XY!" set "IS_STRUCTURAL=1"
                        if not "!XY:?=!"=="!XY!" set "IS_STRUCTURAL=1"

                        if "!IS_STRUCTURAL!"=="1" (
                            for %%P in ("!FILEPATH: -> =" "!") do (
                                set "EXT=%%~xP"
                                if /i "!EXT!"==".cpp" set "NEED_PREMAKE=1"
                                if /i "!EXT!"==".hpp" set "NEED_PREMAKE=1"
                                if /i "!EXT!"==".h"   set "NEED_PREMAKE=1"
                                if /i "!EXT!"==".c"   set "NEED_PREMAKE=1"
                                if /i "!EXT!"==".inl" set "NEED_PREMAKE=1"
                            )
                            if "!NEED_PREMAKE!"=="1" set "PREMAKE_REASON=source file list changed (!FILEPATH!)"
                        )
                    )
                )
            )
        )
    )
)

if "!NEED_PREMAKE!"=="1" (
    echo [=== Regenerating Makefiles with Premake - !PREMAKE_REASON! ===]
    "ThirdParty\Premake\Windows\premake5.exe" --graphics-api=%GRAPHICS_API% --ui-backend=%UI_BACKEND% gmake2
    if !errorlevel! neq 0 (
        echo [ERROR] Premake generation failed.
        if not defined CI pause
        exit /b 1
    )
    if not exist "%MAKEFILE_DIR%" mkdir "%MAKEFILE_DIR%"
    > "%STAMP_FILE%" echo %EXPECTED_STAMP%
) else (
    echo [INFO] Makefiles up to date. Skipping Premake.
)

:: ========== Incremental Rule Check ==========
if exist "ThirdParty\Premake\Windows\premake5.exe" (
    echo [INFO] Running incremental architecture and code safety rule check...
    "ThirdParty\Premake\Windows\premake5.exe" --file="Premake5.lua" --changed-only check-rules
    if !errorlevel! neq 0 (
        echo [ERROR] Rule check failed! Build aborted.
        if not defined CI pause
        exit /b 1
    )
)

:: ========== Incremental Build (TEHT + MinGW Make) ==========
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

echo [INFO] Running incremental !MAKE_EXE! (%BUILD_CONFIG%)...
"!MAKE_EXE!" -C "%MAKEFILE_DIR%" SHELL=cmd.exe config=%MAKE_CONFIG% -j%NUMBER_OF_PROCESSORS%
if !errorlevel! neq 0 (
    echo [ERROR] Build failed!
    if not defined CI pause
    exit /b 1
)

echo.
echo [SUCCESS] Build completed successfully.
if not defined CI pause
exit /b 0
