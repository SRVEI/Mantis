@echo off
setlocal
cd /d "%~dp0"

echo ============================================
echo  Mantis - BrowserMonitor autostart uninstaller
echo ============================================
echo.

if not exist "%~dp0main.exe" (
    echo [ERROR] main.exe not found in this folder.
    pause
    exit /b 1
)

echo Removing the scheduled task and stopping BrowserMonitor...
echo A UAC prompt will appear. Approve it to allow removal.
echo.

"%~dp0main.exe" uninstall
if errorlevel 1 (
    echo [ERROR] Uninstall failed.
    pause
    exit /b 1
)

echo.
echo Uninstall finished. BrowserMonitor will no longer start at logon.
pause
