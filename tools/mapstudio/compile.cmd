@echo off
cd /d "%~dp0"
set "PATH=C:\msys64\mingw64\bin;%PATH%"
if not exist preview mkdir preview
if exist node.exe (node.exe native.cjs) else (node native.cjs)
if errorlevel 1 exit /b 1
gcc -I. -O1 -I../../src/include build.c preview/writer.c -o builder.exe

