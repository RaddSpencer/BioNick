@echo off
rem Release build: static C runtime (no redistributable needed), in host\build_release.
call "C:\Program Files\Microsoft Visual Studio\18\Professional\VC\Auxiliary\Build\vcvars64.bat" >nul
cd /d "%~dp0"
if not exist build_release\build.ninja cmake -S . -B build_release -G Ninja -DCMAKE_CXX_COMPILER=clang-cl -DCMAKE_BUILD_TYPE=Release -DBCR1_STATIC_CRT=ON
cmake --build build_release %*
