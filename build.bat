@echo off
rem ===========================================================================
rem  microYoukai - Windows build helper
rem
rem  Uses the MinGW toolchain shipped inside the repository, so no system
rem  compiler and no PATH setup is required.
rem
rem  Usage:
rem    build.bat                build Debug and Release
rem    build.bat debug          console build, for printf output
rem    build.bat release        optimised GUI build
rem    build.bat clean          remove obj\ and bin\
rem    build.bat help           list make targets
rem
rem  Extra arguments are forwarded to make, e.g.  build.bat release -j4
rem ===========================================================================
setlocal

pushd "%~dp0"
set "MAKE=%~dp0win32sdk\MinGW\bin\mingw32-make.exe"

if not exist "%MAKE%" (
    echo [build] error: mingw32-make not found at "%MAKE%"
    popd
    exit /b 1
)

if "%~1"=="" (
    "%MAKE%" -f Makefile all
) else (
    "%MAKE%" -f Makefile %*
)
set "RC=%ERRORLEVEL%"

popd
exit /b %RC%
