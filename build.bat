@echo off
title RDP Wrapper Pro - Build Script
setlocal EnableDelayedExpansion

echo ==========================================
echo    RDP Wrapper Pro - Build Script
echo ==========================================
echo.

:: Configuration
set "SOLUTION_DIR=%~dp0src"
set "OUTPUT_DIR=%~dp0bin"
set "RES_DIR=%~dp0res"
set "MSBUILD="

:: Find MSBuild
if exist "%ProgramFiles%\Microsoft Visual Studio\2022\Community\MSBuild\Current\Bin\MSBuild.exe" (
    set "MSBUILD=%ProgramFiles%\Microsoft Visual Studio\2022\Community\MSBuild\Current\Bin\MSBuild.exe"
) else if exist "%ProgramFiles%\Microsoft Visual Studio\2022\Professional\MSBuild\Current\Bin\MSBuild.exe" (
    set "MSBUILD=%ProgramFiles%\Microsoft Visual Studio\2022\Professional\MSBuild\Current\Bin\MSBuild.exe"
) else if exist "%ProgramFiles%\Microsoft Visual Studio\2022\Enterprise\MSBuild\Current\Bin\MSBuild.exe" (
    set "MSBUILD=%ProgramFiles%\Microsoft Visual Studio\2022\Enterprise\MSBuild\Current\Bin\MSBuild.exe"
) else if exist "%ProgramFiles(x86)%\Microsoft Visual Studio\2019\Community\MSBuild\Current\Bin\MSBuild.exe" (
    set "MSBUILD=%ProgramFiles(x86)%\Microsoft Visual Studio\2019\Community\MSBuild\Current\Bin\MSBuild.exe"
) else if exist "%ProgramFiles(x86)%\Microsoft Visual Studio\2019\Professional\MSBuild\Current\Bin\MSBuild.exe" (
    set "MSBUILD=%ProgramFiles(x86)%\Microsoft Visual Studio\2019\Professional\MSBuild\Current\Bin\MSBuild.exe"
) else if exist "%ProgramFiles(x86)%\MSBuild\14.0\Bin\MSBuild.exe" (
    set "MSBUILD=%ProgramFiles(x86)%\MSBuild\14.0\Bin\MSBuild.exe"
)

if "!MSBUILD!"=="" (
    echo [ERROR] MSBuild not found!
    echo Please install Visual Studio 2019 or later with C++ workload.
    pause
    exit /b 1
)

echo [INFO] Found MSBuild: !MSBUILD!
echo.

:: Parse arguments
set "CONFIG=Release"
set "PLATFORM=x64"

if /I "%~1"=="debug" set "CONFIG=Debug"
if /I "%~1"=="release" set "CONFIG=Release"
if /I "%~2"=="x86" set "PLATFORM=Win32"
if /I "%~2"=="x64" set "PLATFORM=x64"

echo [INFO] Building: %CONFIG% ^| %PLATFORM%
echo.

:: Clean previous build
echo [INFO] Cleaning previous build...
if exist "%OUTPUT_DIR%" rmdir /S /Q "%OUTPUT_DIR%"
mkdir "%OUTPUT_DIR%\ReleasePackage"

:: Build solution
echo [INFO] Building solution...
"!MSBUILD!" "%SOLUTION_DIR%\RDPWrapperPro.sln" ^
    /p:Configuration=%CONFIG% ^
    /p:Platform=%PLATFORM% ^
    /p:OutDir="%OUTPUT_DIR%\%PLATFORM%\%CONFIG%\" ^
    /m ^
    /verbosity:minimal

if %errorLevel% neq 0 (
    echo [ERROR] Build failed!
    pause
    exit /b 1
)

echo [OK] Build completed successfully!
echo.

:: Create release package
echo [INFO] Creating release package...
set "PKG_DIR=%OUTPUT_DIR%\ReleasePackage\RDP Wrapper Pro"
mkdir "%PKG_DIR%"

:: Copy binaries
copy "%OUTPUT_DIR%\%PLATFORM%\%CONFIG%\RDPWrapPro.dll" "%PKG_DIR%\"
copy "%OUTPUT_DIR%\%PLATFORM%\%CONFIG%\RDPWInst.exe" "%PKG_DIR%\"
copy "%OUTPUT_DIR%\%PLATFORM%\%CONFIG%\RDPConf.exe" "%PKG_DIR%\"
copy "%OUTPUT_DIR%\%PLATFORM%\%CONFIG%\RDPCheck.exe" "%PKG_DIR%\"
copy "%OUTPUT_DIR%\%PLATFORM%\%CONFIG%\RDPUpdate.exe" "%PKG_DIR%\"

:: Copy resources
copy "%RES_DIR%\rdpwrap.ini" "%PKG_DIR%\"
copy "%SOLUTION_DIR%\autoupdate.bat" "%PKG_DIR%\"

:: Create install script
echo @echo off > "%PKG_DIR%\Install.bat"
echo :: RDP Wrapper Pro - Quick Installer >> "%PKG_DIR%\Install.bat"
echo echo ====================================== >> "%PKG_DIR%\Install.bat"
echo echo   RDP Wrapper Pro v2.0 >> "%PKG_DIR%\Install.bat"
echo echo ====================================== >> "%PKG_DIR%\Install.bat"
echo echo. >> "%PKG_DIR%\Install.bat"
echo RDPWInst.exe -i >> "%PKG_DIR%\Install.bat"
echo if %%errorLevel%% neq 0 pause >> "%PKG_DIR%\Install.bat"

:: Create uninstall script
echo @echo off > "%PKG_DIR%\Uninstall.bat"
echo RDPWInst.exe -u >> "%PKG_DIR%\Uninstall.bat"
echo pause >> "%PKG_DIR%\Uninstall.bat"

:: Copy README
copy "%~dp0README.md" "%PKG_DIR%\" 2>nul

echo [OK] Release package created!
echo.
echo ==========================================
echo    Build Summary
echo ==========================================
echo Package: %PKG_DIR%
echo Configuration: %CONFIG%
echo Platform: %PLATFORM%
echo.
echo Files:
dir /B "%PKG_DIR%"
echo.

pause
