@echo off
rem Run from "x64 Native Tools Command Prompt for VS": translate, build, run, and repeat
rem while boot.exe keeps finding code that still needs translating
cd /d "%~dp0"
set ROUND=0
:again
set /a ROUND+=1
echo --- Round %ROUND%
py generate.py
if errorlevel 1 goto failed
call build.bat
if not exist boot.exe goto failed
boot.exe
if %errorlevel%==2 if %ROUND% LSS 40 goto again
echo Finished after %ROUND% round(s).
goto :eof
:failed
echo Something failed. See the messages above.
