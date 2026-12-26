@echo off
cd /d "%~dp0"
if exist "C:\w64devkit\bin\g++.exe" set "PATH=C:\w64devkit\bin;%PATH%"
windres app.rc -O coff -o app.o || goto fail
g++ -O2 -s -static -mwindows main.cpp app.o -o FischMacro.exe -lgdi32 -luser32 -lwinmm || goto fail
echo Built FischMacro.exe
pause
exit /b 0
:fail
echo Build failed. See the message above.
pause
exit /b 1
