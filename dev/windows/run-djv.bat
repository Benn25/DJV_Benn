@echo off
rem Runs the locally built DJV. Usage: run-djv.bat [file ...]
set PATH=C:\DJV_Benn\install-Release\bin;%PATH%
start "" C:\DJV_Benn\build-Release\bin\djv\Release\djv.exe %*
