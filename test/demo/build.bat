@echo off
rem ===========================================================================
rem  microYoukai - Windows build helper (demo subproject)
rem
rem  Uses the MinGW toolchain shipped inside the repository, so no system
rem  compiler and no PATH setup is required.
rem
rem  Build the engine library first (build.bat in the project root), then this
rem  script links the executable against build\<cfg>\lib\libmicroYoukai.a.
rem
rem  Usage:
rem    build.bat                build build\Debug\bin\microYoukai.exe
rem    build.bat all            build build\Debug and build\Release
rem    build.bat release        build build\Release\bin\microYoukai.exe
rem    build.bat run            build the Debug executable and run it
rem    build.bat clean          remove build\
rem    build.bat help           list make targets
rem
rem  Extra arguments are forwarded to make, e.g.  build.bat all -j4
rem ===========================================================================
setlocal

pushd "%~dp0"
set "MAKE=..\..\win32sdk\MinGW\bin\mingw32-make.exe"

if not exist "%MAKE%" (
    echo [build] error: mingw32-make not found at "%MAKE%"
    popd
    exit /b 1
)

if "%~1"=="" (
    "%MAKE%" -f Makefile debug
) else (
    "%MAKE%" -f Makefile %*
)
set "RC=%ERRORLEVEL%"

popd
exit /b %RC%
