@echo off
setlocal
cd /d "%~dp0"
where cmake >nul 2>nul || (echo Install CMake and Visual Studio Build Tools with Desktop development with C++.& exit /b 1)
where py >nul 2>nul || (echo Install Python 3.10+ for Windows with the py launcher and Tkinter.& exit /b 1)
cmake -S . -B build-win -DCMAKE_BUILD_TYPE=Release || exit /b 1
cmake --build build-win --config Release || exit /b 1
if not exist .venv\Scripts\python.exe py -3 -m venv .venv || exit /b 1
.venv\Scripts\python.exe -m pip install -r requirements.txt || exit /b 1
echo Build complete. Run start_windows.bat.
