@echo off
setlocal
cd /d "%~dp0"

echo ============================================
echo  Mantis - BrowserMonitor autostart installer
echo ============================================
echo.

if not exist "%~dp0BrowserMonitor.exe" (
    echo [ERROR] BrowserMonitor.exe not found in this folder.
    echo Put this script in the same folder as BrowserMonitor.exe.
    pause
    exit /b 1
)

if not exist "%~dp0main.exe" (
    echo [ERROR] main.exe not found in this folder.
    echo Build main.exe from src\main.cpp first ^(see README.md^),
    echo then place main.exe next to this script.
    pause
    exit /b 1
)

echo Installing the scheduled task...
echo A UAC prompt will appear. Approve it to allow installation.
echo.

"%~dp0main.exe"
if errorlevel 1 (
    echo [ERROR] Installation failed.
    pause
    exit /b 1
)

echo.
echo Installation finished. BrowserMonitor will now start automatically
echo every time you log in, with administrator rights and no UAC prompt.
pause
