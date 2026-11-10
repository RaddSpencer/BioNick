@echo off
rem Pilot run: plays with your controller, records your input to logs\pilot_input.txt and logs to logs\pilot.log.
rem Shader recording (shader_manifest.txt) is on because of --log. F9 saves the last 90 frames to logs\pilot_shots.
rem Replay later with BCR1_INPUTPLAY=C:\dev\bcr1\logs\pilot_input.txt.
cd /d "%~dp0"
set BCR1_INPUTREC=%~dp0..\logs\pilot_input.txt
set BCR1_LOGFILE=%~dp0..\logs\pilot.log
set BCR1_SHOTDIR=%~dp0..\logs\pilot_shots
set BCR1_SHOTEVERY=1000000
set BCR1_SHOTRING=90
if not exist "%~dp0..\logs\pilot_shots" mkdir "%~dp0..\logs\pilot_shots"
build\bcr1.exe --log C:\dev\bcr1\game\basefile.bin C:\dev\bcr1\game\extracted_out
echo The game exited with code %ERRORLEVEL%.
pause
