@echo off
rem Builds the release folder release\BioNick and release\BioNick-<version>.zip from host\build_release (run host\build_release.cmd first).
rem Usage: tools\make_release.cmd [version]   (default 0.1)
setlocal
set VER=%~1
if "%VER%"=="" set VER=0.1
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
copy /y "%BIN%\SDL3.dll" "%OUT%\" >nul
copy /y "%ROOT%\thirdparty\sdl\LICENSE.txt" "%OUT%\SDL3-LICENSE.txt" >nul
copy /y "%ROOT%\thirdparty\ffmpeg\LICENSE.txt" "%OUT%\FFMPEG-LICENSE.txt" >nul
copy /y "%ROOT%\README.md" "%OUT%\" >nul
rem The shader manifest recorded by play sessions (--log): beside the development exe, or in host\
if exist "%ROOT%\host\build\shader_manifest.txt" ( copy /y "%ROOT%\host\build\shader_manifest.txt" "%OUT%\" >nul ) else if exist "%ROOT%\host\shader_manifest.txt" copy /y "%ROOT%\host\shader_manifest.txt" "%OUT%\" >nul
rem assets\ marks the release layout (data files beside the exe); the gamma sample picture is the only asset used so far
copy /y "%ROOT%\host\assets\gamma.png" "%OUT%\assets\" >nul
if exist "%ROOT%\release\BioNick-%VER%.zip" del "%ROOT%\release\BioNick-%VER%.zip"
powershell -NoProfile -Command "Compress-Archive -Path '%OUT%' -DestinationPath '%ROOT%\release\BioNick-%VER%.zip'"
echo Release: %ROOT%\release\BioNick-%VER%.zip
endlocal
