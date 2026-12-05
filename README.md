# Amiga-Boing-Ball-Screensaver-for-Windows
A screensaver for Windows* that mimics the iconic Amiga Boing  Ball demo with options.
There is a port of this for MacOS here: https://github.com/adamb3ll/Amiga-Boing-Ball-Screensaver.git


A Windows screensaver inspired by the classic Amiga **Boing Ball Demo**.  
This project recreates the bouncing red‑and‑white checkered ball with modern OpenGL, configurable options, and a nostalgic twist.

> **Enhanced fork (v2.5).** This is a fork of the original project by Sinphaltimus
> (https://github.com/Sinphaltimus/Amiga-Boing-Ball-Screensaver-for-Windows-10-and-11),
> with additional options and fixes by Markus Debus, CITRO Computer. The original
> **MIT license** and author credit are retained. See `CHANGELOG.md` for the full list
> of changes.

![BoingBallSaver running across multiple monitors](docs/screensaver.png)

---

## ✨ Features

- **Bouncing Boing Ball** with realistic gravity, restitution, and spin physics.
- **Configurable options** via dialog:
  - Floor shadow toggle
  - Wall shadow toggle
  - Grid overlay toggle
  - Sound effects toggle
  - Background color picker
  - Geometry mode toggle (Classic 16×8 vs Smooth 64×32 tessellation)
  - Lighting mode for ball illumination.
  - multiple modes for multiple monitors.
  - **Exit on mouse movement** (toggle) *(v2.4)*
  - **Frame rate**: VSync / unlimited / 30 / 60 / 120 FPS *(v2.4)*
  - **Ball speed** and **shadow opacity** *(v2.4)*
  - **Ball resolution** (Classic 16×8 / High 128×64), **ball size**, and **ball count 1–10** *(v2.5)*
  - **Random ball directions** and **squash & stretch on impact** *(v2.5)*
  - **Backgrounds**: Solid / Gradient / Starfield, plus themes (Classic Amiga, Mono, Ocean) *(v2.5)*
  - **Effects**: back wall grid, floor reflection, motion trail, scanlines (CRT), digital clock *(v2.5)*
  - **Anti-aliasing** (MSAA Off / 2× / 4× / 8×) *(v2.5)*
  - **Per-monitor grid** — each screen gets its own grid in Unified mode *(v2.5)*
  - In-dialog **Test** button and **tooltips** on every option *(v2.5)*
- **Ball-to-ball collisions** — balls bounce off each other instead of passing through *(v2.5)*.
- **Input triggers**: Screensaver exits on key press, mouse click, and (optionally) mouse movement.
- **Cursor hiding**: Mouse pointer is hidden during full‑screen saver mode.
- **Single-monitor mode blanks the other screens** *(v2.4)*.
- **Per-Monitor-V2 DPI awareness** for correct sizing on mixed-DPI setups *(v2.4)*.
- **Preview mode support**: Runs safely inside Windows Display Settings preview window.
- **Display-change resilient**: Survives monitor sleep/wake, display changes, and system sleep/resume — rebuilds and keeps bouncing.

---

## ⚙️ Settings

Open the settings dialog by right-clicking the `.scr` and choosing **Configure**,
or via the helper `BoingBallSaver.cmd` → *Settings*:

![BoingBallSaver settings dialog](docs/settings-dialog.png)

## 📂 Project Structure

- `src/BoingBallSaver_v2.5.cpp` — main source code (current version)
- `src/resource.h` — dialog and control IDs
- `src/BoingBallSaver.rc` — dialog layout and resources
- `src/BoingBallSaver.manifest` — Per-Monitor-V2 DPI + visual styles
- `sounds/` — Boing ball bounce and wall hit WAV files
- `vsproject/BoingBallSaver/BoingBallSaver.vcxproj` — Visual Studio project (builds a `.scr` directly)
- `CHANGELOG.md` — detailed change history (v2.4 / v2.4.1 / v2.4.2 / v2.5)
- `docs/` — screenshots
- `src/BoingBallSaver_v2.4.2.cpp`, `src/BoingBallSaver_v2.3.cpp`, `src/BoingBallSaver_v2.0.cpp` — previous versions (kept for reference)

---

## 🛠️ Installation

1. Clone the repository:
   ```bash
   git clone https://github.com/citrocom/Amiga-Boing-Ball-Screensaver-for-Windows-10-and-11.git

2. Open `vsproject/BoingBallSaver/BoingBallSaver.vcxproj` in Visual Studio (Windows), toolset v143.

3. Build Release / x64 — the output is a `.scr` file directly (see `BUILD.md` for details, incl. a MinGW-w64 build).

4. Copy the .scr file into your Windows system32 or sysWOW64 directory.

6. Right‑click on your desktop → Personalize → Lock Screen → Screen Saver Settings. Select BoingBallSaver from the list.

⚙️ Configuration:

Open the screensaver’s Settings dialog to adjust:

Enable Floor Shadow: Toggle cheesey shadow under the ball.

Enable Wall Shadow: Toggle shadow against the back wall.

Enable Grid: Toggle floor/wall grid lines.

Enable Sound: Enable/disable bounce sounds.

Classic Ball Geometry: Switch between Classic (Amiga‑style 16×8 sphere) and Smooth (high‑res 64×32 sphere).

Enable ball lighting: enable or disable the shadow on the ball itself.

Background Color: Choose any color for the scene.

Single Monitor Only: Restrict the screensaver to Windows' main monitor only, blank out the rest in multiple monitor setup.

Extended displays: In multiple monitor setup, render a screensaver on each monitor with their own physics with independant ball bouncing out of sync.

Replicated displays: In multiple monitor setup, render a screensaver on each monitor with balls bouncing in sync.

Unified displays: In multiple monitor setup, treat all monitors as one big display allows ball to bounce across monitors.

*Untested on windows 8 or older.

## Releases

### v2.5.1 — December 5, 2026 (this fork)
- **Fix:** the small settings preview now shows the actual scene (balls and grid) instead
  of an empty / misplaced view.

### v2.5.0 — December 5, 2026 (this fork)
- **New visual options** (all optional in the settings dialog): ball resolution
  (Classic 16×8 / High 128×64), ball size, ball count (1–10), random ball directions,
  squash & stretch on impact, ball lighting, anisotropic filtering.
- **Backgrounds & effects:** Solid / Gradient / Starfield types; Classic Amiga / Mono /
  Ocean themes; back wall grid, floor reflection, motion trail, scanlines (CRT), digital
  clock; anti-aliasing (MSAA Off / 2× / 4× / 8×).
- **Per-monitor grid** (new): in Unified mode every monitor gets its own centred grid so
  each screen looks like the primary, instead of one stretched grid.
- **Ball-to-ball collisions** (new): balls now bounce off each other instead of
  overlapping or passing through.
- **Settings dialog:** live **Test** button, **tooltips** on every option, **Restore
  Defaults**.
- **Fix:** balls could drift behind the back-wall grid — the ball depth is now bounded to
  the grid box.
- **Fix:** background/scanline/clock overlays wrote to the depth buffer and could
  incorrectly occlude the 3D scene — overlays no longer write depth.

See `CHANGELOG.md` for full technical detail.

### v2.4.2 — December 4, 2026 (this fork)
- **Settings dialog extended:** exit-on-mouse-movement toggle, frame-rate mode
  (VSync / unlimited / 30 / 60 / 120), ball speed, shadow opacity.
- **Exits on mouse movement** (configurable) and forces keyboard focus so key presses
  reliably dismiss the saver.
- **Single-monitor mode** now blacks out the other monitors.
- **Frame-rate control** (VSync or fixed cap) instead of an uncapped loop.
- **Per-Monitor-V2 DPI awareness** (manifest + runtime fallback).
- **Fix:** right-click → Configure (and any launch without `/s`) now opens the settings
  dialog instead of starting the screensaver (per Microsoft KB 182383).
- **Fix:** the saved multi-monitor mode is now pre-selected in the settings dialog.
- **Fix:** in Unified mode the ball no longer deforms when it crosses onto another monitor.
- Build now produces a `.scr` directly; app icon embedded.
- Added `BoingBallSaver.cmd` helper to install / uninstall / start the screensaver
  (copies to/from System32 with automatic elevation).

See `CHANGELOG.md` for full technical detail.

### V2.3 — November 26, 2026 (upstream)
- **Crash fix:** Fixed an access-violation crash in `nvoglv64.dll` (NVIDIA OpenGL driver) that could happen when the display setup changed while the screensaver was running — monitor sleep/wake, display changes, or system sleep/resume. The screensaver now detects the lost display surface, rebuilds its OpenGL windows for the new setup, and keeps bouncing instead of crashing.
- **Preview fix:** The Screen Saver Settings preview pane no longer goes black after a failed frame.

