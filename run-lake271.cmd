@echo off
setlocal
cd /d "%~dp0"
if not exist Build\LakeViewer271.exe exit /b 1
start "" /D "%CD%\Build" "%CD%\Build\LakeViewer271.exe" dx12
