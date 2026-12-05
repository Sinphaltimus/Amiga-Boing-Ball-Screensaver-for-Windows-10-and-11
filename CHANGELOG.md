# BoingBallSaver – Change Documentation v2.4 / v2.4.1 / v2.4.2 / v2.5

This file documents the changes relative to the original **v2.3** by Sinphaltimus
(Amiga Boing Ball screensaver for Windows 10/11).

- **Base:** v2.3, **MIT** license (unchanged; the original author credit and MIT license are retained).
- **Changes (v2.4 / v2.4.1 / v2.4.2 / v2.5):** © 2026 Markus Debus, CITRO Computer.
- **Affected file:** `src/BoingBallSaver_v2.5.cpp` (plus `resource.h`, `BoingBallSaver.rc`,
  `BoingBallSaver.manifest`, updated `BoingBallSaver.vcxproj`).

---

## Unreleased (cosmetic)
- New application icon: a rendered red/white checkered Amiga Boing Ball, used for the
  `.scr` and shown in the settings dialog (title bar and header).
- Settings dialog refreshed: a header with icon and title, consistent column alignment,
  and the grid-across-monitors options grouped with the multi-monitor modes.
- Settings dialog: an "About" section with clickable links to the original author's and
  the fork's repositories.

---

## 0. v2.5 — visual options, per-monitor grids, and physics

v2.5 builds on v2.4.2 with a large set of optional visual features (all toggleable in
the settings dialog), a reworked grid system, and ball-to-ball collisions. All new
effects are off/on configurable so the classic look remains available.

Released in two steps: **v2.5.0** carries the features and the depth fixes; **v2.5.1**
adds the settings-preview fix (see 0.5).

### 0.1 New ball and scene options
- **Resolution** selector — Classic (16×8) or High (128×64) sphere tessellation.
- **Ball size** (50–150 %) and **ball count** (1–10).
- **Random ball directions** — with several balls, each starts in its own direction
  (default on) instead of all moving alike.
- **Squash & stretch on impact** — a short elastic deformation when the ball hits a
  surface (optional).
- **Ball lighting** and **anisotropic filtering** toggles.

### 0.2 Backgrounds and effects
- **Background type:** Solid, Gradient, or Starfield.
- **Theme:** Custom, Classic Amiga, Mono, or Ocean (drives background, grid, and tint).
  The *Background color* button applies to the Solid type and the Custom theme; other
  themes define their own colour.
- **Back wall grid**, **floor reflection**, **motion trail**, **scanlines (CRT)**, and a
  **digital clock** (anchored to the top-right of the primary monitor in multi-monitor
  setups).
- **Anti-aliasing (MSAA):** Off / 2× / 4× / 8× via `WGL_ARB_pixel_format`.

### 0.3 Grid system and multi-monitor
- **Grid on all monitors** — stretch the floor/back-wall grid across the full width.
- **Per-monitor grid** *(new)* — in Unified mode, draw a separate centred grid on every
  monitor so each screen looks like the primary, instead of one stretched grid. Takes
  precedence over *Grid on all monitors*.
- Note: the *Extended* and *Replicated* modes already render an independent grid per
  monitor; the new option brings that look to *Unified* (where balls bounce across
  screens).

### 0.4 Ball-to-ball collisions *(new)*
Previously balls moved independently and could overlap or appear to merge when their
paths crossed. v2.5 adds an elastic sphere–sphere collision: overlapping balls are
separated along the contact normal and exchange the velocity component along that
normal (equal mass), with a small impact deformation.

### 0.5 Fixes
- **Balls behind the grid:** the ball depth range was as large as the scene width, so a
  ball could drift behind the back-wall grid (z &lt; −1). Depth is now bounded to the grid
  box (z ∈ [−1, 1]); the width still spans the full (possibly unified) view.
- **Background depth artefacts:** full-screen background overlays (gradient / starfield)
  and the scanline/clock overlays wrote to the depth buffer, which could incorrectly
  occlude parts of the 3D scene. Overlays no longer write depth.
- **Preview pane:** the small preview in the Screen Saver settings now shows the actual
  scene. Previously it could show no balls (it rendered the per-window ball set while the
  balls were seeded into the shared set) and a misplaced grid (the per-monitor grid logic
  mapped real monitor rectangles onto the tiny preview window). The preview now runs as a
  self-contained single view, independent of the saved multi-monitor mode.

### 0.6 Settings dialog
- **Test** button (launches a live preview), **tooltips** on every option, and
  **Restore Defaults**.
- Updated default configuration.

---

## 1. First things first: a launch without parameters no longer starts the screensaver

### 1.1 Symptom
Right-clicking the `.scr` and choosing **Configure** started the screensaver full-screen
instead of opening the settings dialog.

### 1.2 Cause
A Windows screensaver is a normal executable driven by **command-line arguments**. Windows
communicates the requested action solely through those arguments. The relevant convention is
documented by Microsoft (KB 182383, "Screen Saver Command Line Arguments"):

| Invocation          | Meaning                                                |
|---------------------|--------------------------------------------------------|
| `ScreenSaver`       | **Show the settings dialog** (no argument!)            |
| `ScreenSaver /c`    | Show the settings dialog, modal to the foreground window |
| `ScreenSaver /c:N`  | Show the settings dialog, modal to window handle `N`   |
| `ScreenSaver /p N`  | Preview inside window handle `N` (small preview)       |
| `ScreenSaver /s`    | Run the screensaver full-screen                        |

The **key point**: "no argument" means **settings**, not "run the screensaver". The Explorer
"Configure" action invokes the `.scr` exactly that way — without `/s`, and depending on the
Windows version either with no argument or with `/c`.

The previous parser (v2.3/v2.4) was built like this:

```text
command line contains "/c" or "-c"  -> settings
command line contains "/p" or "-p"  -> preview
otherwise (EVERYTHING else, incl. empty)  -> run the screensaver   <-- WRONG
```

The **default branch "otherwise → run"** is the bug: any invocation not recognized as
`/c`/`/p` — including the empty invocation of the "Configure" action — fell into the run
branch. Result: the screensaver started instead of the dialog.

### 1.3 Fix (v2.4.1)
The logic now follows the Microsoft convention exactly. The crucial part is inverting the
default: the saver now runs **only on an explicit `/s`**; everything else — including "no
argument" — opens the settings:

```text
/s  or -s             -> run the screensaver   (ONLY here)
/p  or -p  [:|_ ]N     -> preview (parent handle N)
/c  or -c  [:|_ ]N     -> settings (modal to N)
no argument / empty    -> settings
unknown argument       -> settings             (safe default)
```

Implemented in `ParseCmdLine()`; the config branch in `wWinMain()` additionally uses
`GetForegroundWindow()` as the parent window when no handle was supplied
(KB: "modal to the foreground window"). This also keeps the dialog from appearing behind
the Screen Saver settings window.

### 1.4 Why this is safe and breaks nothing
The obvious worry: "If 'no parameter' now opens the settings — does the screensaver still
start in normal operation?" **Yes**, for a simple reason: Windows always starts a screensaver
**with `/s`** —

- on the automatic start after the idle timeout (from `HKCU\Control Panel\Desktop\SCRNSAVE.EXE`),
- via the **Preview** button in the Screen Saver settings,
- via the Explorer **Test** action.

All three pass `/s` and are therefore unchanged. **Without** `/s` the saver is only invoked by
things that should show the dialog anyway:

- the Explorer **Configure** action,
- the **Settings…** button in the Screen Saver settings (`/c:HWND`),
- launching the file directly by double-clicking it from a folder.

So there is **no** regular situation where "no parameter" should mean "run". The old variant
simply contradicted the specification and caused exactly the observed behavior. The new safe
default ("unknown → settings") is also more robust: even if a future Windows version uses a
slightly different configuration command line, you end up in the dialog rather than full-screen.

### 1.5 Verification
The decision table was tested deterministically (a standalone unit test of the pure parser
logic, without Windows). All cases pass:

| Input         | Result           | Parent handle |
|---------------|------------------|---------------|
| (null) / `""` / `"   "` | settings | – |
| `/s` `/S` `-s` `  /s` | run | – |
| `/c` `/C` `-c` | settings | – |
| `/c:1234` / `/c 1234` | settings | 1234 |
| `/p 5678` / `/p:5678` / `/P 42` | preview | 5678 / 42 |
| `/a 99` (unknown) | settings | 99 |

> Note: actual screensaver/preview operation (full-screen, OpenGL, multi-monitor) cannot be
> tested in a non-Windows environment and should be verified on real Windows hardware.

---

## 2. New, extended settings dialog

The dialog (`IDD_CONFIG`, procedure `ConfigDlgProc`) was enlarged and gained several options.
All values are stored under `HKCU\Software\AirTwerx\BoingBallSaver` (mirrored into both the
32- and 64-bit hives).

### 2.1 Existing options (unchanged)
- Floor shadow, wall shadow, grid, **sound**, classic ball geometry, ball lighting,
  background color, multi-monitor mode (Single/Extended/Replicated/Unified).

### 2.2 New options
| Option (dialog) | Registry value | Values | Default | Effect |
|-----------------|----------------|--------|---------|--------|
| Exit on mouse movement | `ExitOnMouseMove` (DWORD 0/1) | on/off | on | See 3.1 |
| Frame rate | `FrameRateMode` (DWORD 0–4) | VSync / unlimited / 30 / 60 / 120 | VSync | See 3.4 |
| Ball speed | `BallSpeedPct` (DWORD) | 50–200 % | 100 % | scales `g_timeScale` |
| Shadow opacity | `ShadowOpacityPct` (DWORD) | 20–80 % | 40 % | shadow alpha |

Dialog details: `DS_CENTER` (centered), numeric values as drop-down lists
(`CBS_DROPDOWNLIST`), Common Controls v6 via the manifest; `InitCommonControlsEx` is called
before the dialog. "Restore Defaults" also resets the new values.

---

## 3. Implemented improvements from the code review

### 3.1 Exit on mouse movement (toggle)
Previously only a click/keystroke dismissed the saver, **not** mouse movement — unusual for a
screensaver. New: both window procedures handle `WM_MOUSEMOVE` (`HandleMouseMove()`). The
comparison is done in **screen coordinates** (`GetCursorPos`) so it is consistent across
monitors/windows; it only dismisses beyond a threshold of `MOUSE_THRESHOLD` (6 px) to avoid a
false trigger from the initial `WM_MOUSEMOVE`. Can be turned off via the new option.

### 3.2 Reliable keyboard dismissal
`WS_POPUP` windows with `SWP_NOACTIVATE` do not automatically receive keyboard focus — keys
might not arrive anywhere. New: after creation the main window gets `SetForegroundWindow` +
`SetFocus` (also after a rebuild).

### 3.3 Single mode blanks the other monitors
Previously "Single" only covered the primary monitor; the desktop stayed visible on the others
(also a minor security concern). New: `EnumSingleProc` creates the OpenGL window on the primary
monitor and black cover windows on all others (a dedicated window class `kBlankClassName` with
a black background brush, `BlankWndProc`). These cover windows also dismiss the saver on input.

### 3.4 Frame-rate control instead of an uncapped loop
The old main loop ran with `Sleep(1)`, essentially uncapped (needless GPU load, heat, power).
New:
- **VSync** (default): `wglSwapIntervalEXT(1)`; `SwapBuffers` synchronizes to the refresh rate.
  If VSync is unavailable, it falls back to a 60 FPS cap automatically.
- **Fixed cap** (30/60/120): `LimitFrameRate()` with QPC-based timing
  (`timeBeginPeriod(1)` for accurate `Sleep`, the last bit via a spin-wait).
- **Unlimited**: uncapped as before (for benchmarks).

### 3.5 Per-Monitor-V2 DPI awareness
The old version only had the default `asInvoker` manifest (no DPI awareness) → wrong window
sizes/blurriness on mixed-DPI multi-monitor setups. New: `BoingBallSaver.manifest` declares
**PerMonitorV2**; additionally `EnablePerMonitorDpi()` calls `SetProcessDpiAwarenessContext` at
runtime as a fallback.

### 3.6 Build produces a `.scr` directly
The VS project was `Application` without `<TargetExt>`, so it produced an `.exe`. New:
`<TargetExt>.scr</TargetExt>` → the build yields `BoingBallSaver.scr` directly. Because the
manifest is embedded via the `.rc`, `<GenerateManifest>false</GenerateManifest>` is set
(otherwise a duplicate manifest → linker error).

### 3.7 App icon
`BoingBallSaver.ico` is now embedded via the `.rc` (`IDI_APPICON`) so the `.scr` has its own
icon in the Screen Saver list.

### 3.8 Fix (v2.4.2): no multi-monitor mode pre-selected in the dialog
**Symptom:** none of the four radio buttons (Single/Extended/Replicated/Unified) was active in
the settings dialog.
**Cause:** the pre-selection used
`CheckRadioButton(hDlg, IDC_MONITOR_SINGLE, IDC_MONITOR_UNIFIED, …)`. That API expects
`idFirst ≤ idLast`. But the IDs are:
`IDC_MONITOR_EXTENDED=1009`, `REPLICATED=1010`, `UNIFIED=1011`, `SINGLE=1012` —
so `IDC_MONITOR_SINGLE` (1012) is numerically **after** `IDC_MONITOR_UNIFIED` (1011). The
supplied range `[1012 … 1011]` is therefore empty and **no** radio is checked. (The original
author deliberately set the radios individually and noted "without relying on grouping" in the
code — that was lost in the refactor to `CheckRadioButton`.)
**Fix:** the radios are set **explicitly** again (all four to `BST_UNCHECKED`, then the active
one to `BST_CHECKED`). This is independent of ID order and dialog grouping.

### 3.9 Fix (v2.4.2): ball deforms in Unified mode
**Symptom:** as soon as the ball left the primary screen in Unified mode, it looked
distorted/stretched.
**Cause:** Unified puts **one** perspective window across the entire virtual screen. With
several monitors side by side this window is extremely wide (e.g. 32:9). With the previous
45° vertical field of view this gives a **very large horizontal FOV** (around 110° at 32:9). In
a perspective projection a sphere off the optical axis is necessarily projected as an ellipse —
the further out and the larger the FOV, the stronger. That is the visible "deform" effect when
crossing to the second monitor (not a logic bug, purely projection geometry).
**Fix:** Unified mode now uses a **flatter** vertical FOV (`UNIFIED_FOV_Y`, 20°) and pulls the
**camera back accordingly** (`camDist`), so the visible height — and thus all physics bounds —
stay identical; only the perspective stretch is reduced significantly (horizontal FOV at 32:9
drops from ~110° to ~64°). The other modes are **not** affected (there `camDist` remains
exactly 2.0 as before). Mechanics: `ApplyViewportAndProjection` picks FOV and `camDist` per
mode; `RenderFrameMonitor` translates the camera by `-mw.camDist`.

> Tuning note: `UNIFIED_FOV_Y` (20°) is a compromise between "round" and "spatial". Smaller →
> rounder/flatter (almost orthographic), larger → more depth but more distortion again. The
> value can be adjusted in a constant. The fully distortion-free solution would be a dedicated
> viewport / sub-frustum **per monitor** (a larger change; can be done separately if needed).

---

## 4. Internal cleanup (no behavior change)

- **Registry:** the three near-identical read and three write functions were replaced with a
  generic `RegReadDword`/`RegWriteDword` plus thin typed wrappers.
- **Window init:** DC/pixel-format/context/`SetupGL` now live in a single helper
  `InitGLWindow()` instead of four almost identical blocks.
- **Constants:** physics/start values (`BALL_RADIUS`, `GRAVITY`, `REBOUND_VY`, `INIT_VX`,
  `SPIN_SPEED`, `PI_F`, `MOUSE_THRESHOLD`) are named instead of scattered magic numbers.
- **Debug scaffolding:** the commented-out `DebugMode` blocks were removed.
- **`#pragma comment(lib, …)`** is now under `#ifdef _MSC_VER` so the MinGW build stays
  warning-free (MinGW links via `-l` flags).

---

## 5. New/changed registry values (overview)

Path: `HKEY_CURRENT_USER\Software\AirTwerx\BoingBallSaver` (REG_DWORD)

| Value | Meaning | Default |
|-------|---------|---------|
| `FloorShadow`, `WallShadow`, `Grid`, `Sound`, `BallLighting` | on/off (0/1) | 1 |
| `GeometryMode` | 1 = classic 16×8, 0 = smooth 64×32 | 1 |
| `BackgroundColor` | COLORREF | 0xC0C0C0 |
| `MultiMonitorMode` | 0=Single,1=Extended,2=Replicated,3=Unified | 0 |
| `ExitOnMouseMove` *(new)* | on/off (0/1) | 1 |
| `FrameRateMode` *(new)* | 0=VSync,1=unlimited,2=30,3=60,4=120 | 0 |
| `BallSpeedPct` *(new)* | 50–200 | 100 |
| `ShadowOpacityPct` *(new)* | 20–80 | 40 |

---

## 6. Build & test

- **Visual Studio:** open `BoingBallSaver.vcxproj`, build Release/x64 → `BoingBallSaver.scr`.
- **MinGW-w64:** see `BUILD.md` (statically linked, no VC++ redistributable needed).
- The required libraries (`opengl32, glu32, winmm, gdi32, comdlg32, advapi32, comctl32`) are
  linked via pragmas under MSVC and via `-l` flags under MinGW.

**To verify on Windows:**
1. Right-click → **Configure** opens the settings dialog (not the saver).
2. **Test** / idle start runs the saver (via `/s`).
3. Mouse movement dismisses the saver (if enabled); a keystroke/click does too.
4. Single mode: the secondary monitors are black.
5. The frame-rate option takes effect (VSync vs. fixed cap).
6. Settings dialog: the saved multi-monitor mode is pre-selected.
7. Unified mode: the ball stays round when crossing monitor boundaries.

Diagnostics: the saver writes `[BoingBall]` messages via `OutputDebugString`
(visible with **DebugView**/Sysinternals) — handy for display-change/suspend problems.

---

## 7. Version history (short)

- **v2.1** – device-loss handling (display change / standby / `SwapBuffers` failure).
- **v2.2** – rebuild-and-continue instead of quitting on surface loss.
- **v2.3** – preview fix (the preview no longer goes black).
- **v2.4** – extended settings dialog, mouse-exit, keyboard focus, single-mode blanking,
  frame-rate control, DPI awareness, robust command-line parsing, internal cleanup.
- **v2.4.1** – fix: a launch without `/s` (incl. "Configure" with no argument) opens the
  settings instead of starting the saver (see section 1).
- **v2.4.2** – fix: the multi-monitor radio is pre-selected in the dialog again (section 3.8);
  fix: ball deformation in Unified mode resolved via a flatter FOV (section 3.9).
