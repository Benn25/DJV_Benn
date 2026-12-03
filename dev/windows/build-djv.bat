@echo off
rem Builds DJV and all of its dependencies (Release by default).
rem Usage: build-djv.bat [Release|Debug]
rem Runs from C:\DJV_Benn, a junction to this folder, because the FFmpeg/MSYS2
rem build breaks on paths that contain spaces.

set BUILD_TYPE=%1
IF "%BUILD_TYPE%"=="" set BUILD_TYPE=Release

rem Explicit paths rather than whatever is first on PATH: another CMake
rem installed later (3.29) is too old for the project.
set PATH=C:\Program Files (x86)\Microsoft Visual Studio\Installer;%PATH%
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat"
if %ERRORLEVEL% neq 0 exit /b %ERRORLEVEL%

set PATH=C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin;C:\Users\benn\AppData\Local\bin\NASM;C:\Strawberry\perl\bin;%PATH%
set MSYS_INSTALL_PATH=C:/msys64
rem C:\vcpkg is integrated into MSBuild and would auto-link its own copies of
rem zlib, OpenColorIO etc. into DJV (duplicate symbols). Disable it here.
set VcpkgEnabled=false
set VcpkgAutoLink=false

cd /d C:\DJV_Benn
call DJV\sbuild-win.bat DJV %BUILD_TYPE%

rem The DLLs beside the exe, so that DJV starts without run-djv.bat
rem putting them on PATH: opened by double-clicking a file, Windows looks
rem for them only beside the exe. Only the ones that changed are copied.
if exist C:\DJV_Benn\build-Release\bin\djv\Release\djv.exe xcopy /D /Y /Q C:\DJV_Benn\install-Release\bin\*.dll C:\DJV_Benn\build-Release\bin\djv\Release\ >nul
