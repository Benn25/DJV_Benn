@echo off
rem Rebuilds only DJV itself (not the dependencies) after code changes.
rem Much faster than build-djv.bat. Run build-djv.bat once first.

rem Explicit paths rather than whatever is first on PATH: another CMake
rem installed later (3.29) is too old for the project.
set PATH=C:\Program Files (x86)\Microsoft Visual Studio\Installer;%PATH%
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul
if %ERRORLEVEL% neq 0 exit /b %ERRORLEVEL%

set PATH=C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin;C:\Users\benn\AppData\Local\bin\NASM;C:\Strawberry\perl\bin;%PATH%
set VcpkgEnabled=false
set VcpkgAutoLink=false
IF "%CMAKE_BUILD_PARALLEL_LEVEL%"=="" set CMAKE_BUILD_PARALLEL_LEVEL=%NUMBER_OF_PROCESSORS%

cd /d C:\DJV_Benn
cmake --build build-Release --config Release --target djv

rem The DLLs beside the exe, so that DJV starts without run-djv.bat
rem putting them on PATH: opened by double-clicking a file, Windows looks
rem for them only beside the exe. Only the ones that changed are copied.
if exist C:\DJV_Benn\build-Release\bin\djv\Release\djv.exe xcopy /D /Y /Q C:\DJV_Benn\install-Release\bin\*.dll C:\DJV_Benn\build-Release\bin\djv\Release\ >nul
