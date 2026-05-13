@echo off
title RDP Wrapper Pro - Auto Updater
echo ==========================================
echo    RDP Wrapper Pro - Update Script
echo ==========================================
echo.

:: Check for admin rights
net session >nul 2>&1
if %errorLevel% neq 0 (
    echo [ERROR] Administrator rights required!
    echo Please right-click and select "Run as administrator"
    pause
    exit /b 1
)

set "RDP_DIR=%ProgramFiles%\RDP Wrapper Pro"
set "RDP_DLL=%RDP_DIR%\RDPWrapPro.dll"
set "RDP_INI=%RDP_DIR%\rdpwrap.ini"
set "RDP_UPDATE=%RDP_DIR%\RDPUpdate.exe"

echo [INFO] Installation directory: %RDP_DIR%
echo.

:: Check if installed
if not exist "%RDP_DIR%" (
    echo [ERROR] RDP Wrapper Pro not found!
    echo Please install first using RDPWInst.exe
    pause
    exit /b 1
)

:: Use updater executable if available
if exist "%RDP_UPDATE%" (
    echo [INFO] Using built-in updater...
    "%RDP_UPDATE%"
    goto :finish
)

:: Fallback to PowerShell method
echo [INFO] Downloading latest rdpwrap.ini...
echo.

:: Try multiple sources
echo [*] Trying GitHub source 1...
powershell -Command "& {$url='https://raw.githubusercontent.com/sebaxakerhtc/rdpwrap.ini/master/rdpwrap.ini'; $out='%TEMP%\rdpwrap_update.ini'; try { Invoke-WebRequest -Uri $url -OutFile $out -TimeoutSec 30; exit 0 } catch { exit 1 }}"

if %errorLevel% neq 0 (
    echo [*] Trying GitHub source 2...
    powershell -Command "& {$url='https://raw.githubusercontent.com/affinityv/INI-RDPWRAP/master/rdpwrap.ini'; $out='%TEMP%\rdpwrap_update.ini'; try { Invoke-WebRequest -Uri $url -OutFile $out -TimeoutSec 30; exit 0 } catch { exit 1 }}"
)

if %errorLevel% neq 0 (
    echo [ERROR] Failed to download update from all sources!
    echo Please check your internet connection.
    pause
    exit /b 1
)

echo [OK] Download complete
echo.

:: Validate downloaded file
echo [INFO] Validating downloaded file...
findstr "\[\]" "%TEMP%\rdpwrap_update.ini" >nul 2>&1
if %errorLevel% neq 0 (
    echo [ERROR] Downloaded file is not a valid INI!
    del "%TEMP%\rdpwrap_update.ini" 2>nul
    pause
    exit /b 1
)

:: Stop service
echo [INFO] Stopping Terminal Services...
net stop TermService >nul 2>&1
timeout /t 2 /nobreak >nul

:: Backup old INI
echo [INFO] Creating backup...
copy /Y "%RDP_INI%" "%RDP_INI%.bak" >nul 2>&1

:: Replace INI
echo [INFO] Installing new INI...
copy /Y "%TEMP%\rdpwrap_update.ini" "%RDP_INI%" >nul 2>&1
if %errorLevel% neq 0 (
    echo [ERROR] Cannot replace INI file!
    echo Try running as administrator.
    del "%TEMP%\rdpwrap_update.ini" 2>nul
    net start TermService >nul 2>&1
    pause
    exit /b 1
)

:: Cleanup
del "%TEMP%\rdpwrap_update.ini" 2>nul

:: Restart service
echo [INFO] Starting Terminal Services...
net start TermService >nul 2>&1
timeout /t 2 /nobreak >nul

echo.
echo ==========================================
echo    Update completed successfully!
echo ==========================================
echo.
echo [INFO] You can check status using RDPConf.exe

:finish
echo.
pause
