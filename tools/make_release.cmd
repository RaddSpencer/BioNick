@echo off
rem Builds the release folder release\BioNick and release\BioNick-v<version>-Windows-x64.zip from host\build_release (run host\build_release.cmd first).
rem The zip name says the system and processor, and recomplauncher.json sits beside bcr1.exe, as RecompLauncher installs it.
rem Usage: tools\make_release.cmd [version]   (default 1.0)
setlocal
set VER=%~1
if "%VER%"=="" set VER=1.0
set ROOT=%~dp0..
set OUT=%ROOT%\release\BioNick
set BIN=%ROOT%\host\build_release
if not exist "%BIN%\bcr1.exe" ( echo %BIN%\bcr1.exe is missing: run host\build_release.cmd first. & exit /b 1 )
if exist "%OUT%" rmdir /s /q "%OUT%"
mkdir "%OUT%\assets"
copy /y "%BIN%\bcr1.exe" "%OUT%\" >nul
copy /y "%BIN%\avcodec-*.dll" "%OUT%\" >nul
copy /y "%BIN%\avutil-*.dll" "%OUT%\" >nul
copy /y "%BIN%\swresample-*.dll" "%OUT%\" >nul
copy /y "%ROOT%\thirdparty\ffmpeg\LICENSE.txt" "%OUT%\FFMPEG-LICENSE.txt" >nul
copy /y "%ROOT%\README.md" "%OUT%\" >nul
copy /y "%ROOT%\recomplauncher.json" "%OUT%\" >nul
copy /y "%ROOT%\RELEASE_NOTES.md" "%OUT%\" >nul
mkdir "%OUT%\docs\images"
copy /y "%ROOT%\docs\images\bio-nick-logo.png" "%OUT%\docs\images\" >nul
rem The shader manifest recorded by play sessions (--log): beside the development exe, or in host\
if exist "%ROOT%\host\build\shader_manifest.txt" ( copy /y "%ROOT%\host\build\shader_manifest.txt" "%OUT%\" >nul ) else if exist "%ROOT%\host\shader_manifest.txt" copy /y "%ROOT%\host\shader_manifest.txt" "%OUT%\" >nul
rem assets\ marks the release layout (data files beside the exe): the gamma sample picture, the button label and key icon sets, the shader
rem progress digits and the save warning screen
xcopy /e /i /y /q "%ROOT%\host\assets" "%OUT%\assets" >nul
powershell -NoProfile -File "%~dp0zip_release.ps1" -Folder "%OUT%" -Zip "%ROOT%\release\BioNick-v%VER%-Windows-x64.zip"
if errorlevel 1 ( echo zipping failed & exit /b 1 )
echo Release: %ROOT%\release\BioNick-v%VER%-Windows-x64.zip
endlocal
