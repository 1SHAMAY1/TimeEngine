@echo off
title Cleaning TimeEngine Workspace

echo [=== Cleaning TimeEngine build artifacts, CMake, and Visual Studio files... ===]

:: Change to root directory from Scripts/Windows/
cd /d "%~dp0\..\.."
set "ROOT_DIR=%CD%"

:: === Root build & intermediate folders ===
rd /s /q "%ROOT_DIR%\Artifacts" >nul 2>&1
rd /s /q "%ROOT_DIR%\Saved" >nul 2>&1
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

:: === Legacy Visual Studio & Make files cleanup (from root/source if any) ===
for /r "%ROOT_DIR%" %%f in (*.sln) do del /f /q "%%f" >nul 2>&1
for /r "%ROOT_DIR%" %%f in (*.vcxproj) do del /f /q "%%f" >nul 2>&1
for /r "%ROOT_DIR%" %%f in (*.vcxproj.filters) do del /f /q "%%f" >nul 2>&1
for /r "%ROOT_DIR%" %%f in (*.vcxproj.user) do del /f /q "%%f" >nul 2>&1
for /r "%ROOT_DIR%" %%f in (Makefile) do del /f /q "%%f" >nul 2>&1
for /r "%ROOT_DIR%" %%f in (*.make) do del /f /q "%%f" >nul 2>&1

echo [SUCCESS] Cleanup complete. All build, CMake, Visual Studio, and Make artifacts removed.
pause
