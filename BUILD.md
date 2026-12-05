# BoingBallSaver v2.4.2 — Build & Installation Guide

Enhanced fork of the Amiga Boing Ball screensaver by Sinphaltimus
(original: https://github.com/Sinphaltimus/Amiga-Boing-Ball-Screensaver-for-Windows-10-and-11).
The original **MIT license** is retained; the v2.4.x changes are © 2026 Markus Debus, CITRO Computer.

Repository structure (relevant parts):
- `src/BoingBallSaver_v2.4.2.cpp` — source code
- `src/resource.h` — control / resource IDs
- `src/BoingBallSaver.rc` — dialog, icon, sounds, manifest (references the WAVs via `../sounds/`)
- `src/BoingBallSaver.manifest` — Per-Monitor-V2 DPI + visual styles
- `src/BoingBallSaver.ico` — application icon
- `sounds/BoingBallF.wav`, `sounds/BoingBallW.wav` — bounce sounds (floor / wall)
- `vsproject/BoingBallSaver/BoingBallSaver.vcxproj` — Visual Studio project (builds a `.scr` directly)

## Option A — Visual Studio (recommended)
1. Open `vsproject/BoingBallSaver/BoingBallSaver.vcxproj` (VS 2022, toolset v143).
2. Select **Release / x64** and build.
3. The output is `BoingBallSaver.scr` directly (thanks to `<TargetExt>.scr</TargetExt>`).

Notes:
- The manifest is embedded via the `.rc`, so the project sets `GenerateManifest=false`
  (otherwise you get a duplicate manifest → linker error).
- The required libraries (`opengl32, glu32, winmm, gdi32, comdlg32, advapi32, comctl32`)
  are linked via `#pragma comment(lib, …)` in the source.

## Option B — MinGW-w64 (portable, also for cross-builds)
Run from the `src/` folder (the `.rc` finds the WAVs via `../sounds/`):
```sh
cd src
x86_64-w64-mingw32-windres -DUNICODE -D_UNICODE -I. BoingBallSaver.rc -O coff -o resource.o
x86_64-w64-mingw32-g++ -municode -mwindows -O2 -DUNICODE -D_UNICODE \
  BoingBallSaver_v2.4.2.cpp resource.o -o ../BoingBallSaver_v2.4.2.scr \
  -lopengl32 -lglu32 -lwinmm -lgdi32 -lcomdlg32 -ladvapi32 -lcomctl32 \
  -static -static-libgcc -static-libstdc++
x86_64-w64-mingw32-strip ../BoingBallSaver_v2.4.2.scr
```
The MinGW build only depends on system DLLs (no VC++ redistributable required).

## Install

### Manual
- Right-click the `.scr` → **Test** (without installing) or **Install**.
- Permanent: copy the `.scr` into `C:\Windows\System32` (admin rights), then pick
  "BoingBallSaver" in the Screen Saver settings.
- Settings: right-click → **Configure** (or the "Settings…" button).

### Install / uninstall via CMD (no installer)
A helper script `BoingBallSaver.cmd` sits next to the `.scr`:

- Double-click → menu with **Install / Uninstall / Start / Settings**, or
- by argument: `BoingBallSaver.cmd install` · `uninstall` · `start` · `settings`

Install/uninstall copy the `.scr` to / remove it from `System32`
(as `BoingBallSaver.scr`) and request admin rights automatically (UAC).
"Start" runs a full-screen test, "Settings" opens the configuration dialog (`/c`).
The script auto-detects the `.scr` in its own folder (first `*.scr` next to it).

## New in v2.4.2
- **Fix:** no multi-monitor mode was pre-selected in the settings dialog
  (CheckRadioButton's id range was empty because of the ID order) — the radios are
  now set explicitly.
- **Fix:** in Unified mode the ball deformed when leaving the primary screen
  (ultra-wide field of view) — Unified now uses a flatter FOV with the camera pulled
  back; the ball stays round, physics unchanged.

## New in v2.4.1
- **Fix:** right-click → "Configure" (and any launch without `/s`) now opens the
  settings dialog instead of starting the screensaver. Command-line handling follows
  Microsoft KB 182383: only `/s` runs, `/p` previews, `/c` or no argument shows the
  settings (modal to the foreground window).

## New in v2.4
- Settings dialog extended: **exit on mouse movement**, **frame rate**
  (VSync / unlimited / 30 / 60 / 120), **ball speed**, **shadow opacity**.
- Exits on **mouse movement** (toggle); keyboard focus is forced.
- **Single mode** blanks the other monitors (previously the desktop was visible).
- **Frame-rate control** instead of an uncapped loop (VSync or a fixed cap).
- **Per-Monitor-V2 DPI** (manifest + runtime fallback).
- Robust `/c /p /s` parsing; internal cleanup (registry/window helpers, constants,
  debug scaffolding removed).

## Notes
- Untested: actual screensaver operation (full-screen / multi-monitor / OpenGL) should
  be verified on real Windows hardware.
- For a signed release, the built `.scr` can be code-signed and distributed as desired.
