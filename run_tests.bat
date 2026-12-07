@echo off
setlocal EnableExtensions
rem ===========================================================================
rem  qMDView - build and run the regression tests (tests\tst_*.cpp)
rem
rem  Double-click in File Explorer after every code change, before
rem  build_release.bat. The result is written to dist\test_results.log
rem  (last line RESULT=OK or RESULT=FAIL).
rem
rem  Usage:  run_tests.bat [clean] [nopause] [filter]
rem    clean     delete the test build folder first (full rebuild)
rem    nopause   do not wait for a key at the end
rem    filter    run only tests whose name contains this text,
rem              for example:  run_tests.bat markdownview
rem
rem  Tests are built in a separate folder (%LOCALAPPDATA%\qMDView_ms-tests),
rem  so the Release build of build_installer.bat is not touched.
rem  Tests use a temporary settings file; your real qMDView settings and
rem  session are never read or changed.
rem
rem  Keep this file ASCII-only with CRLF line endings. See MODULES.md.
rem ===========================================================================

rem ---- Settings: same as build_installer.bat --------------------------------
set "QT_ROOT=C:\Qt"
set "QT_VERSION=6.6.2"
set "QT_KIT=mingw_64"
set "MINGW_NAME=mingw1120_64"
set "WORK_DIR=%LOCALAPPDATA%\qMDView_ms-tests"
rem ---------------------------------------------------------------------------

set "DO_CLEAN="
set "NO_PAUSE="
set "FILTER="
for %%A in (%*) do call :parse_arg "%%~A"

set "PROJECT_DIR=%~dp0"
if "%PROJECT_DIR:~-1%"=="\" set "PROJECT_DIR=%PROJECT_DIR:~0,-1%"
set "BUILD_DIR=%WORK_DIR%\build"
set "DIST_DIR=%PROJECT_DIR%\dist"
set "LOG=%DIST_DIR%\test_results.log"
if not exist "%DIST_DIR%" mkdir "%DIST_DIR%"

rem UTF-8 console: test names and messages contain Chinese text
chcp 65001 >nul

> "%LOG%" echo qMDView tests started %date% %time%
echo.
echo ==================== qMDView regression tests ====================
echo  Project : %PROJECT_DIR%
echo  Work dir: %WORK_DIR%

rem ---------------------------------------------------------------------------
rem  [0] Locate tools (same search as build_installer.bat)
rem ---------------------------------------------------------------------------
set "QT_DIR=%QT_ROOT%\%QT_VERSION%\%QT_KIT%"
if exist "%QT_DIR%\bin\Qt6Test.dll" goto :qt_found
set "QT_DIR="
if not exist "%QT_ROOT%\" goto :qt_search_done
pushd "%QT_ROOT%"
for /d %%D in (6.*) do if exist "%%~fD\%QT_KIT%\bin\Qt6Test.dll" set "QT_DIR=%%~fD\%QT_KIT%"
popd
:qt_search_done
if not defined QT_DIR (
    set "FAIL_MSG=Qt kit with Qt Test not found: %QT_ROOT%\%QT_VERSION%\%QT_KIT%"
    goto :fail
)
:qt_found

set "MINGW_DIR=%QT_ROOT%\Tools\%MINGW_NAME%"
if exist "%MINGW_DIR%\bin\g++.exe" goto :mingw_found
set "MINGW_DIR="
if not exist "%QT_ROOT%\Tools\" goto :mingw_search_done
pushd "%QT_ROOT%\Tools"
for /d %%D in (mingw*_64) do if exist "%%~fD\bin\g++.exe" set "MINGW_DIR=%%~fD"
popd
:mingw_search_done
if not defined MINGW_DIR (
    set "FAIL_MSG=MinGW not found under %QT_ROOT%\Tools"
    goto :fail
)
:mingw_found

set "CMAKE_EXE=%QT_ROOT%\Tools\CMake_64\bin\cmake.exe"
if exist "%CMAKE_EXE%" goto :cmake_found
set "CMAKE_EXE="
for /f "delims=" %%P in ('where cmake.exe 2^>nul') do if not defined CMAKE_EXE set "CMAKE_EXE=%%P"
if not defined CMAKE_EXE (
    set "FAIL_MSG=cmake.exe not found"
    goto :fail
)
:cmake_found
for %%I in ("%CMAKE_EXE%") do set "CTEST_EXE=%%~dpIctest.exe"
if not exist "%CTEST_EXE%" (
    set "FAIL_MSG=ctest.exe not found next to cmake.exe"
    goto :fail
)

set "NINJA_EXE=%QT_ROOT%\Tools\Ninja\ninja.exe"
if exist "%NINJA_EXE%" goto :ninja_found
set "NINJA_EXE="
for /f "delims=" %%P in ('where ninja.exe 2^>nul') do if not defined NINJA_EXE set "NINJA_EXE=%%P"
if not defined NINJA_EXE (
    set "FAIL_MSG=ninja.exe not found"
    goto :fail
)
:ninja_found

echo  Qt      : %QT_DIR%
echo  MinGW   : %MINGW_DIR%
echo.
>> "%LOG%" echo Qt: %QT_DIR%

rem Qt DLLs and the compiler runtime must be found when the test exe files run
set "PATH=%QT_DIR%\bin;%MINGW_DIR%\bin;%PATH%"

if not defined DO_CLEAN goto :clean_done
echo [clean] Removing "%WORK_DIR%"
if exist "%WORK_DIR%" rmdir /s /q "%WORK_DIR%"
:clean_done

rem ---------------------------------------------------------------------------
rem  [1] Configure + build (Debug, tests on)
rem ---------------------------------------------------------------------------
echo [1/2] Building tests ...
set "QT_DIR_CM=%QT_DIR:\=/%"
set "NINJA_CM=%NINJA_EXE:\=/%"
set "CXX_CM=%MINGW_DIR:\=/%/bin/g++.exe"
"%CMAKE_EXE%" -S "%PROJECT_DIR%" -B "%BUILD_DIR%" -G Ninja -DCMAKE_BUILD_TYPE=Debug -DQMDVIEW_BUILD_TESTS=ON "-DCMAKE_PREFIX_PATH=%QT_DIR_CM%" "-DCMAKE_MAKE_PROGRAM=%NINJA_CM%" "-DCMAKE_CXX_COMPILER=%CXX_CM%" >> "%LOG%" 2>&1
if errorlevel 1 (
    set "FAIL_MSG=CMake configure failed - see dist\test_results.log. Try: run_tests.bat clean"
    goto :fail
)
"%CMAKE_EXE%" --build "%BUILD_DIR%" >> "%LOG%" 2>&1
if errorlevel 1 (
    set "FAIL_MSG=Build failed - compiler errors are in dist\test_results.log"
    goto :fail
)

rem ---------------------------------------------------------------------------
rem  [2] Run (offscreen: no windows pop up, mouse and keyboard stay free)
rem ---------------------------------------------------------------------------
echo [2/2] Running tests ...
set "QT_QPA_PLATFORM=offscreen"
>> "%LOG%" echo.
>> "%LOG%" echo ==================== ctest ====================
if defined FILTER goto :run_filtered
"%CTEST_EXE%" --test-dir "%BUILD_DIR%" --output-on-failure --timeout 180 > "%WORK_DIR%\ctest.out" 2>&1
goto :run_done
:run_filtered
"%CTEST_EXE%" --test-dir "%BUILD_DIR%" --output-on-failure --timeout 180 -R "%FILTER%" > "%WORK_DIR%\ctest.out" 2>&1
:run_done
set "RC=%errorlevel%"
type "%WORK_DIR%\ctest.out"
type "%WORK_DIR%\ctest.out" >> "%LOG%"
if not "%RC%"=="0" (
    set "FAIL_MSG=Some tests failed - search FAIL! in dist\test_results.log"
    goto :fail
)

>> "%LOG%" echo RESULT=OK
echo.
echo ==== All tests passed. Log: dist\test_results.log ====
echo.
if not defined NO_PAUSE pause
exit /b 0

:fail
>> "%LOG%" echo %FAIL_MSG%
>> "%LOG%" echo RESULT=FAIL
echo.
echo ==== FAILED: %FAIL_MSG% ====
echo.
if not defined NO_PAUSE pause
exit /b 1

:parse_arg
if /i "%~1"=="clean"   set "DO_CLEAN=1" & goto :eof
if /i "%~1"=="nopause" set "NO_PAUSE=1" & goto :eof
set "FILTER=%~1"
goto :eof
