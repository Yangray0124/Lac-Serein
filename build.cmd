@echo off
setlocal
cd /d "%~dp0"
call "%ProgramFiles(x86)%\Microsoft Visual Studio\2022\BuildTools\Common7\Tools\VsDevCmd.bat" -arch=x64 -host_arch=x64 || exit /b 1
cmake -S . -B Build -G Ninja -DCMAKE_BUILD_TYPE=Release || exit /b 1
cmake --build Build --target LakeViewer --parallel 5 || exit /b 1

