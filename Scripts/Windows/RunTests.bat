@echo off
setlocal enabledelayedexpansion

REM ==============================================================================
REM TimeEngine Headless Unit & Integration Test Runner (Windows)
REM Runs tests against the current built binary without compiling.
REM ==============================================================================

set "SCRIPT_DIR=%~dp0"
set "ROOT_DIR=%SCRIPT_DIR%..\..\"
set "EXE_DEBUG=%ROOT_DIR%Artifacts\Bin\Debug-windows-x86_64\TimeEditor\TimeEditor.exe"
set "EXE_DEBUG_VS=%ROOT_DIR%Artifacts\Bin\Debug-windows-x86_64-vs2022\TimeEditor\TimeEditor.exe"
set "EXE_DEBUG_V145=%ROOT_DIR%Artifacts\Bin\Debug-windows-x86_64-v145\TimeEditor\TimeEditor.exe"
set "EXE_DEBUG_CLANGCL=%ROOT_DIR%Artifacts\Bin\Debug-windows-x86_64-clangcl\TimeEditor\TimeEditor.exe"
set "EXE_DEBUG_GMAKE2=%ROOT_DIR%Artifacts\Bin\Debug-windows-x86_64-gmake2\TimeEditor\TimeEditor.exe"
set "EXE_RELEASE=%ROOT_DIR%Artifacts\Bin\Release-windows-x86_64\TimeEditor\TimeEditor.exe"
set "EXE_RELEASE_VS=%ROOT_DIR%Artifacts\Bin\Release-windows-x86_64-vs2022\TimeEditor\TimeEditor.exe"
set "EXE_RELEASE_V145=%ROOT_DIR%Artifacts\Bin\Release-windows-x86_64-v145\TimeEditor\TimeEditor.exe"
set "EXE_RELEASE_CLANGCL=%ROOT_DIR%Artifacts\Bin\Release-windows-x86_64-clangcl\TimeEditor\TimeEditor.exe"
set "EXE_RELEASE_GMAKE2=%ROOT_DIR%Artifacts\Bin\Release-windows-x86_64-gmake2\TimeEditor\TimeEditor.exe"

set "TARGET_EXE="
for /f "usebackq delims=" %%I in (`powershell -NoProfile -Command "$base = Join-Path '%ROOT_DIR%' 'Artifacts\Bin'; $dbg = @('Debug-windows-x86_64','Debug-windows-x86_64-v145','Debug-windows-x86_64-vs2022','Debug-windows-x86_64-clangcl','Debug-windows-x86_64-gmake2') | ForEach-Object { Join-Path $base ($_ + '\TimeEditor\TimeEditor.exe') } | Where-Object { Test-Path $_ } | Sort-Object { (Get-Item $_).LastWriteTimeUtc } -Descending | Select-Object -First 1; if (-not $dbg) { $dbg = @('Release-windows-x86_64','Release-windows-x86_64-v145','Release-windows-x86_64-vs2022','Release-windows-x86_64-clangcl','Release-windows-x86_64-gmake2') | ForEach-Object { Join-Path $base ($_ + '\TimeEditor\TimeEditor.exe') } | Where-Object { Test-Path $_ } | Sort-Object { (Get-Item $_).LastWriteTimeUtc } -Descending | Select-Object -First 1 }; if ($dbg) { Write-Output $dbg }" 2^>nul`) do set "TARGET_EXE=%%I"

if "%TARGET_EXE%"=="" (
    if exist "%EXE_DEBUG%" (
        set "TARGET_EXE=%EXE_DEBUG%"
    ) else if exist "%EXE_DEBUG_V145%" (
        set "TARGET_EXE=%EXE_DEBUG_V145%"
    ) else if exist "%EXE_DEBUG_VS%" (
        set "TARGET_EXE=%EXE_DEBUG_VS%"
    ) else if exist "%EXE_DEBUG_CLANGCL%" (
        set "TARGET_EXE=%EXE_DEBUG_CLANGCL%"
    ) else if exist "%EXE_DEBUG_GMAKE2%" (
        set "TARGET_EXE=%EXE_DEBUG_GMAKE2%"
    ) else if exist "%EXE_RELEASE%" (
        set "TARGET_EXE=%EXE_RELEASE%"
    ) else if exist "%EXE_RELEASE_V145%" (
        set "TARGET_EXE=%EXE_RELEASE_V145%"
    ) else if exist "%EXE_RELEASE_VS%" (
        set "TARGET_EXE=%EXE_RELEASE_VS%"
    ) else if exist "%EXE_RELEASE_CLANGCL%" (
        set "TARGET_EXE=%EXE_RELEASE_CLANGCL%"
    ) else if exist "%EXE_RELEASE_GMAKE2%" (
        set "TARGET_EXE=%EXE_RELEASE_GMAKE2%"
    )
)

if "%TARGET_EXE%"=="" (
    echo [ERROR] TimeEngine executable not found in Artifacts\Bin\Debug-windows-x86_64 or Artifacts\Bin\Release-windows-x86_64.
    echo Please build the project first using Scripts\Windows\MSVC\Build.bat
    if not defined CI pause
    exit /b 1
)

echo [TimeEngine] Executing headless tests with: %TARGET_EXE%
cd /d "%ROOT_DIR%"
"%TARGET_EXE%" --headless --test %*
set "TEST_EXIT=!ERRORLEVEL!"
if not defined CI pause
exit /b !TEST_EXIT!
