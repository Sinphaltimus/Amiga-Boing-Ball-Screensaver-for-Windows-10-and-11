@echo off
setlocal EnableExtensions
title Amiga Boing Ball Screensaver

rem ===========================================================================
rem  BoingBallSaver.cmd  -  install / uninstall / start / settings
rem  Place this file next to the BoingBallSaver .scr and run it.
rem  Original project by Sinphaltimus (MIT); helper by Markus Debus, CITRO Computer.
rem
rem  Usage:  BoingBallSaver.cmd [install | uninstall | start | settings]
rem          (no argument -> interactive menu)
rem  install / uninstall copy to / remove from System32 and need admin rights;
rem  the script elevates itself automatically. start runs a full-screen test;
rem  settings opens the configuration dialog.
rem ===========================================================================

rem --- Name used in System32 (clean name shown in the Screen Saver list) ---
set "DEST=%SystemRoot%\System32\BoingBallSaver.scr"

rem --- Find the .scr shipped next to this script ---
set "SRC="
for %%F in ("%~dp0*.scr") do if not defined SRC set "SRC=%%~fF"

set "ACTION=%~1"
if not defined ACTION goto menu
goto dispatch

:menu
cls
echo ============================================
echo    Amiga Boing Ball Screensaver
echo ============================================
echo.
echo    [1]  Install      (to System32, admin rights)
echo    [2]  Uninstall    (from System32, admin rights)
echo    [3]  Start        (full-screen test)
echo    [4]  Settings     (configuration dialog)
echo    [5]  Exit
echo.
set "ACTION="
set /p "CH=Choice [1-5]: "
if "%CH%"=="1" set "ACTION=install"
if "%CH%"=="2" set "ACTION=uninstall"
if "%CH%"=="3" set "ACTION=start"
if "%CH%"=="4" set "ACTION=settings"
if "%CH%"=="5" goto :eof
if not defined ACTION goto menu

:dispatch
if /i "%ACTION%"=="install"   goto needadmin
if /i "%ACTION%"=="uninstall" goto needadmin
if /i "%ACTION%"=="start"     goto do_start
if /i "%ACTION%"=="settings"  goto do_settings
if /i "%ACTION%"=="config"    goto do_settings
echo Unknown action: %ACTION%
goto end

:needadmin
net session >nul 2>&1
if not errorlevel 1 goto admin_ok
echo This action requires administrator rights - relaunching elevated...
powershell -NoProfile -Command "Start-Process -Verb RunAs -FilePath '%~f0' -ArgumentList '%ACTION%'"
goto :eof

:admin_ok
if /i "%ACTION%"=="install"   goto do_install
if /i "%ACTION%"=="uninstall" goto do_uninstall
goto end

:do_install
if not defined SRC (
  echo ERROR: no .scr file found next to this script.
  goto end
)
echo Installing:
echo    from "%SRC%"
echo    to   "%DEST%"
copy /y "%SRC%" "%DEST%" >nul
if errorlevel 1 (
  echo ERROR while copying.
  goto end
)
echo.
echo Done. Select "BoingBallSaver" in the Screen Saver settings.
echo Settings: run this script and choose [4], or right-click the .scr and choose Configure.
goto end

:do_uninstall
if not exist "%DEST%" (
  echo Not installed (no file in System32).
  goto end
)
echo Removing "%DEST%" ...
del /f /q "%DEST%" >nul 2>&1
if exist "%DEST%" (
  echo ERROR: could not delete the file (is the screensaver still running?).
  goto end
)
echo Uninstalled.
goto end

:do_start
call :resolve_run || goto end
echo Starting full-screen test - move the mouse or press a key to exit ...
"%RUN%" /s
goto end

:do_settings
call :resolve_run || goto end
echo Opening settings ...
"%RUN%" /c
goto end

rem --- pick the installed copy if present, else the local .scr ---
:resolve_run
set "RUN=%DEST%"
if not exist "%RUN%" set "RUN=%SRC%"
if not defined RUN (
  echo No .scr found.
  exit /b 1
)
if not exist "%RUN%" (
  echo No .scr found.
  exit /b 1
)
exit /b 0

:end
echo.
pause
endlocal
