@echo off
rem Run from "x64 Native Tools Command Prompt for VS"
cd /d "%~dp0"
if not exist obj mkdir obj
if exist boot.exe del boot.exe
cl /nologo /std:c11 /O1 /MP /D_CRT_SECURE_NO_WARNINGS /I include /I generated /I runtime generated\*.c runtime\*.c /Fo:obj\ /Fe:boot.exe > build.log
if errorlevel 1 (echo FAILED. See build.log) else (echo OK: built boot.exe)
