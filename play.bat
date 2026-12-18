@echo off
rem Run from "x64 Native Tools Command Prompt for VS".
rem   play.bat          starts the game, building it first if needed
rem   play.bat rebuild  builds it again (after replacing files)
cd /d "%~dp0"
if not defined PY set "PY=py"
if "%1"=="rebuild" if exist play.exe del play.exe
set ROUND=0
if not exist soundrom.bin %PY% build_sound.py
if errorlevel 1 goto failed
if exist play.exe goto run
:build
set SDL=
for /d %%D in (SDL2*) do set SDL=%%D
if "%SDL%"=="" goto nosdl
if not exist "%SDL%\include\SDL.h" goto nosdl
if not exist objplay mkdir objplay
copy /y "%SDL%\lib\x64\SDL2.dll" . > nul
%PY% generate.py
if errorlevel 1 goto failed
if exist play.exe del play.exe
echo Building. This takes a while, but only when something changed...
cl /nologo /std:c11 /O1 /MP /DPLAY /D_CRT_SECURE_NO_WARNINGS /I include /I generated /I runtime /I "%SDL%\include" generated\*.c runtime\*.c /Fo:objplay\ /Fe:play.exe /link "%SDL%\lib\x64\SDL2.lib" shell32.lib /SUBSYSTEM:CONSOLE > build.log
if errorlevel 1 goto failed
:run
set /a ROUND+=1
play.exe
if %errorlevel%==2 if %ROUND% LSS 40 goto build
goto :eof
:nosdl
echo SDL2 not found. Unzip SDL2-devel-...-VC.zip into this folder first.
exit /b 1
:failed
echo Something failed. See the messages above and build.log
exit /b 1
