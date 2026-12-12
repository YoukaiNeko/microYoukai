@echo off
rem ===========================================================================
rem  microYoukai - Windows build helper (engine library only)
rem
rem  Uses the MinGW toolchain shipped inside the repository, so no system
rem  compiler and no PATH setup is required.
rem
rem  The demo and humanization programs are separate projects with their own
rem  Makefiles; build the engine here first, then run make inside their
rem  directories (see test\demo\README.md).
rem
rem  Usage:
rem    build.bat                build build\Debug and build\Release
rem    build.bat debug          build\Debug   (lib + include + bin)
rem    build.bat release        build\Release (lib + include + bin)
rem    build.bat clean          remove build\
rem    build.bat rebuild        clean, then all
rem    build.bat help           list make targets
rem
rem  Extra arguments are forwarded to make, e.g.  build.bat all -j4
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
