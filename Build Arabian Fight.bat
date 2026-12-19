@echo off
rem Double-click this file. It finds your ROM, sets everything up, builds the game and starts it.
rem   Build Arabian Fight.bat           build the game (first time), then play it
rem   Build Arabian Fight.bat rebuild   build the game again from scratch
rem After the first build, "Play Arabian Fight.exe" starts the game directly.
setlocal
title Arabian Fight
cd /d "%~dp0"
echo.
echo   Arabian Fight
echo   =============
echo.

set "NEED=0"
if not exist "Play Arabian Fight.exe" set "NEED=1"
if /i "%~1"=="rebuild" set "NEED=1"

rem ---- Python
set "PY="
py -3 --version >nul 2>nul
if not errorlevel 1 set "PY=py -3"
if defined PY goto python_done
python --version >nul 2>nul
if not errorlevel 1 set "PY=python"
:python_done
if defined PY goto python_ok
if "%NEED%"=="0" goto python_ok
echo   Python was not found. Install it from https://www.python.org/downloads/
echo   (tick "Add python.exe to PATH" in the installer), then run this again.
goto failed
:python_ok

rem ---- the Visual Studio C++ compiler (found for you: no special command prompt needed)
where cl >nul 2>nul
if not errorlevel 1 goto compiler_ok
set "VCVARS="
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if exist "%VSWHERE%" for /f "usebackq delims=" %%I in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VCVARS=%%I\VC\Auxiliary\Build\vcvars64.bat"
if defined VCVARS if exist "%VCVARS%" goto found_vc
set "VCVARS="
for %%Y in (18 2026 2022 2019) do for %%E in (Community Professional Enterprise BuildTools) do if not defined VCVARS if exist "%ProgramFiles%\Microsoft Visual Studio\%%Y\%%E\VC\Auxiliary\Build\vcvars64.bat" set "VCVARS=%ProgramFiles%\Microsoft Visual Studio\%%Y\%%E\VC\Auxiliary\Build\vcvars64.bat"
:found_vc
if defined VCVARS call "%VCVARS%" >nul 2>nul
where cl >nul 2>nul
if not errorlevel 1 goto compiler_ok
if "%NEED%"=="0" goto compiler_ok
echo   The Visual Studio C++ compiler was not found.
echo   Open the Visual Studio Installer, choose Modify, and tick
echo   "Desktop development with C++". Then run this again.
goto failed
:compiler_ok

if "%NEED%"=="0" goto start

rem ---- the ROM
if exist maincpu.bin if exist tiles.bin if exist sprites.bin if exist soundrom.bin goto data_ready
for %%P in ("roms\arabfgt.zip" "..\arabfgt.zip" "..\roms\arabfgt.zip" "%USERPROFILE%\Downloads\arabfgt.zip") do if not exist arabfgt.zip if exist %%P copy /y %%P arabfgt.zip >nul
if exist arabfgt.zip goto have_rom
echo   I could not find arabfgt.zip in this folder, so please show me where it is.
echo   (A window is opening. Your file is only copied, never changed or moved.)
powershell -NoProfile -ExecutionPolicy Bypass -STA -File "%~dp0launcher\pick_rom.ps1" > "%TEMP%\arabfgt_rom_path.txt"
set "PICKED="
set /p PICKED=<"%TEMP%\arabfgt_rom_path.txt"
if not defined PICKED goto no_rom
if not exist "%PICKED%" goto no_rom
set "PNAME=arabfgt.zip"
for %%F in ("%PICKED%") do set "PNAME=%%~nxF"
if /i not "%PNAME:~0,7%"=="arabfgt" set "PNAME=arabfgt.zip"
copy /y "%PICKED%" "%PNAME%" >nul
:have_rom
echo   Found your ROM: arabfgt.zip

echo   Making the game's data files from it...
%PY% build_rom.py
if errorlevel 1 goto failed
if not exist maincpu.bin goto failed
%PY% build_gfx.py
if errorlevel 1 goto failed
if not exist tiles.bin goto failed
%PY% build_sound.py
if errorlevel 1 goto failed
if not exist soundrom.bin goto failed
:data_ready

rem ---- SDL2 (the window, sound and controller library)
set "HAVE_SDL="
for /d %%D in (SDL2*) do if exist "%%D\include\SDL.h" set "HAVE_SDL=1"
if defined HAVE_SDL goto sdl_ready
echo   Downloading SDL2 (a small library for the window and sound)...
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0launcher\get_sdl.ps1"
for /d %%D in (SDL2*) do if exist "%%D\include\SDL.h" set "HAVE_SDL=1"
if defined HAVE_SDL goto sdl_ready
echo.
echo   The download did not work. Please download SDL2-devel-2.x.x-VC.zip from
echo   https://github.com/libsdl-org/SDL/releases (SDL 2, not 3), unzip it into
echo   this folder, and run this again.
goto failed
:sdl_ready

echo.
echo   Building the game. The first time takes several minutes, and the window may
echo   close and open again by itself a few times while it learns the game's code.
echo   That is normal. Please leave it alone.
echo.

:start
call "%~dp0launcher\build_and_run.bat" %*
if errorlevel 1 pause
exit /b 0

:no_rom
echo.
echo   No ROM was chosen. Put arabfgt.zip in this folder and run this again.
:failed
echo.
pause
exit /b 1
