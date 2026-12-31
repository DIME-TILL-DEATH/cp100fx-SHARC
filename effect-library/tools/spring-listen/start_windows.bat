@echo off
setlocal
cd /d "%~dp0"
if not exist .venv\Scripts\python.exe (echo Run build_windows.bat first.& exit /b 1)
.venv\Scripts\python.exe spring_listen.py %*
