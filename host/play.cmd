@echo off
rem Double-click to run the game with a controller and logging on. The log goes to _debug_logs beside the exe.
cd /d "%~dp0"
echo Starting Bionic Commando Rearmed. Close this window or press Ctrl+C to stop.
build\bcr1.exe --log
echo.
echo The game exited with code %ERRORLEVEL%.
pause
