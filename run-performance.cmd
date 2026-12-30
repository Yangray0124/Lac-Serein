@echo off
setlocal
cd /d "%~dp0"
if not exist Build\SereinViewer.exe call build.cmd
if errorlevel 1 exit /b 1
start "" /D "%CD%\Build" "%CD%\Build\SereinViewer.exe" dx12 fullscreen upscale
