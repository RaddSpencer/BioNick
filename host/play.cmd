@echo off
rem Double-click to run the game with a controller and logging on. The log goes to _debug_logs beside the exe.
rem The window closes by itself when the game exits normally (closing its window, Quit Game, or the restart for a setting); after a crash it stays
rem open and shows the exit code.
cd /d "%~dp0"
echo Starting Bionic Commando Rearmed. Close this window or press Ctrl+C to stop.
build\bcr1.exe --log
if "%ERRORLEVEL%"=="0" exit /b 0
echo.
echo The game exited with code %ERRORLEVEL%.
pause
