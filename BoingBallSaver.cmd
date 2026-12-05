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
echo    [1]  Installieren    (nach System32, Adminrechte)
echo    [2]  Deinstallieren  (aus System32, Adminrechte)
echo    [3]  Starten         (Vollbild-Test)
echo    [4]  Einstellungen   (Konfigurationsdialog)
echo    [5]  Beenden
echo.
set "ACTION="
set /p "CH=Auswahl [1-5]: "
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
echo Unbekannte Aktion: %ACTION%
goto end

:needadmin
net session >nul 2>&1
if not errorlevel 1 goto admin_ok
echo Diese Aktion benoetigt Administratorrechte - starte neu mit Elevation...
powershell -NoProfile -Command "Start-Process -Verb RunAs -FilePath '%~f0' -ArgumentList '%ACTION%'"
goto :eof

:admin_ok
if /i "%ACTION%"=="install"   goto do_install
if /i "%ACTION%"=="uninstall" goto do_uninstall
goto end

:do_install
if not defined SRC (
  echo FEHLER: Keine .scr-Datei neben diesem Skript gefunden.
  goto end
)
echo Installiere:
echo    von "%SRC%"
echo    nach "%DEST%"
copy /y "%SRC%" "%DEST%" >nul
if errorlevel 1 (
  echo FEHLER beim Kopieren.
  goto end
)
echo.
echo Fertig. Jetzt in den Bildschirmschoner-Einstellungen "BoingBallSaver" waehlen.
echo Einstellungen: dieses Skript -^> [4], oder Rechtsklick auf die .scr -^> "Konfigurieren".
goto end

:do_uninstall
if not exist "%DEST%" (
  echo Nicht installiert (keine Datei in System32).
  goto end
)
echo Entferne "%DEST%" ...
del /f /q "%DEST%" >nul 2>&1
if exist "%DEST%" (
  echo FEHLER: Datei konnte nicht geloescht werden (laeuft der Schoner evtl. noch?).
  goto end
)
echo Deinstalliert.
goto end

:do_start
call :resolve_run || goto end
echo Starte Vollbild-Test - Maus bewegen / Taste druecken beendet ...
"%RUN%" /s
goto end

:do_settings
call :resolve_run || goto end
echo Oeffne Einstellungen ...
"%RUN%" /c
goto end

rem --- pick the installed copy if present, else the local .scr ---
:resolve_run
set "RUN=%DEST%"
if not exist "%RUN%" set "RUN=%SRC%"
if not defined RUN (
  echo Keine .scr gefunden.
  exit /b 1
)
if not exist "%RUN%" (
  echo Keine .scr gefunden.
  exit /b 1
)
exit /b 0

:end
echo.
pause
endlocal
