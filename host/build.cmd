@echo off
rem Builds host\build\bcr1.exe (clang-cl + Ninja). Extra arguments go to cmake --build, e.g. "build.cmd --target bcr1_extract".
call "C:\Program Files\Microsoft Visual Studio\18\Professional\VC\Auxiliary\Build\vcvars64.bat" >nul
cd /d "%~dp0"
if not exist build\build.ninja cmake -S . -B build -G Ninja -DCMAKE_CXX_COMPILER=clang-cl -DCMAKE_BUILD_TYPE=Release
cmake --build build %*
