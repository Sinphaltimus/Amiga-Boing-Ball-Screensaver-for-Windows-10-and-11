// BoingBallSaver.cpp — Windows screensaver with a bouncing red/white checkered
// ball in the spirit of the Amiga Boing Ball demo.
//
// Original author: Sinphaltimus Exmortus (aka AirTwerx / Lenny Rivera) with Copilot AI.
// Project: https://github.com/Sinphaltimus/Amiga-Boing-Ball-Screensaver-for-Windows-10-and-11
// License: MIT (unchanged).
//
// Modifications (c) 2026 Markus Debus, CITRO Computer — v2.4 (see history below).
// The original MIT license and author credit are retained.
//
// ---------------------------------------------------------------------------
// Version history
//   v2.1  device-loss handling (WM_DISPLAYCHANGE / suspend / SwapBuffers fail).
//   v2.2  rebuild-and-continue instead of quitting on surface loss.
//   v2.3  preview-mode fix (never quit the settings preview on a failed frame).
//   v2.4  (Markus Debus, CITRO Computer):
//         - Settings dialog extended: "Exit on mouse movement", frame-rate mode,
//           ball speed, shadow opacity.
//         - Screensaver now also exits on mouse MOVEMENT (configurable), not just
//           clicks/keys; keyboard focus is forced so key presses reliably dismiss.
//         - Single-monitor mode now blacks out the other monitors (cover windows)
//           instead of leaving the desktop visible.
//         - Frame-rate control: VSync (wglSwapIntervalEXT) or a fixed cap
//           (30/60/120) or unlimited — no more uncapped Sleep(1) spin.
//         - Per-Monitor-V2 DPI awareness (manifest + runtime fallback).
//         - Robust /c /p /s command-line parsing (case-insensitive, ':' or space).
//         - Internal cleanup: generic registry helpers, a single GL-window init
//           helper, named constants, debug scaffolding removed.
//   v2.4.1 (Markus Debus, CITRO Computer):
//         - Fix: right-click > Configure (and any launch without /s) now opens
//           the settings dialog instead of starting the screensaver. Command-line
//           handling follows Microsoft KB 182383: only /s runs the saver, /p
//           previews, /c or no argument shows settings. The settings dialog is
//           made modal to the foreground window when no parent HWND is given.
//   v2.4.2 (Markus Debus, CITRO Computer):
//         - Fix: no monitor-mode radio was pre-selected in the settings dialog.
//           Cause: CheckRadioButton needs idFirst<=idLast, but IDC_MONITOR_SINGLE
//           has a higher ID than the others, making the range empty. The radios
//           are now set explicitly (order-independent).
//         - Fix: in Unified mode the ball deformed once it left the primary
//           screen. Cause: one perspective frustum across the ultra-wide virtual
//           screen gives a huge horizontal FOV that stretches off-axis spheres.
//           Unified now uses a flatter FOV with a matching camera pull-back, so
//           the ball stays round while visible height and physics are unchanged.
// ---------------------------------------------------------------------------

#include <windows.h>
#include <GL/gl.h>
#include <GL/glu.h>
#include <commctrl.h>
#include <commdlg.h>
#include <mmsystem.h>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstdint>
#include <cwchar>
#include <cwctype>
#include <vector>

#ifndef GL_CLAMP_TO_EDGE
#define GL_CLAMP_TO_EDGE 0x812F
#endif
#ifndef _countof
#define _countof(a) (sizeof(a) / sizeof((a)[0]))
#endif

// MSVC auto-links these; MinGW links via -l flags on the command line.
#ifdef _MSC_VER
#pragma comment(lib, "winmm.lib")
#pragma comment(lib, "opengl32.lib")
#pragma comment(lib, "glu32.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "Comdlg32.lib")
#pragma comment(lib, "Advapi32.lib")
#pragma comment(lib, "Comctl32.lib")
#endif

#include "resource.h"

// ---------------------------------------------------------------------------
// Constants
// ---------------------------------------------------------------------------
static const wchar_t* kSaverClassName = L"BoingBallSaver_v24";
static const wchar_t* kBlankClassName = L"BoingBlank_v24";
static const wchar_t* kRegPath        = L"Software\\AirTwerx\\BoingBallSaver";

static const float PI_F            = 3.14159265358979f;
static const float BALL_RADIUS     = 0.25f;
static const float GRAVITY         = -9.8f;
static const float BASE_TIME_SCALE = 0.5f;   // scaled by the ball-speed setting
static const float REBOUND_VY      = 4.5f;   // fixed upward velocity on floor hit
static const float INIT_VX         = 0.8f;
static const float SPIN_SPEED      = 120.0f; // degrees/sec
static const int   MOUSE_THRESHOLD = 6;      // px of movement (screen coords) to dismiss
static const float DEFAULT_FOV_Y   = 45.0f;  // vertical field of view (non-unified modes)
static const float UNIFIED_FOV_Y   = 20.0f;  // flatter FOV for the ultra-wide unified span
static const float VISIBLE_HALF_H  = 0.82842712f; // == tan(22.5deg)*2, shared visible half-height

// Frame-rate modes (stored as an index)
enum FrameRateMode { FR_VSYNC = 0, FR_UNLIMITED = 1, FR_30 = 2, FR_60 = 3, FR_120 = 4 };

// ---------------------------------------------------------------------------
// Global handles / run state
// ---------------------------------------------------------------------------
HINSTANCE g_hInst   = nullptr;
HWND      g_hWnd    = nullptr;   // primary saver window (message / quit target)
bool      g_running = false;
bool      g_preview = false;
bool      g_soundPlayedThisFrame = false;
bool      g_cursorHidden = false;
bool      g_deviceLost   = false;
bool      g_rebuildNeeded = false;
bool      g_suspended     = false;
bool      g_rebuilding    = false;

// Mouse-movement dismissal state (screen coords)
bool  g_mouseInit = false;
POINT g_lastMouse = { 0, 0 };

// ---------------------------------------------------------------------------
// User settings (loaded from the registry)
// ---------------------------------------------------------------------------
bool     g_floorShadowEnabled = true;
bool     g_wallShadowEnabled  = true;
bool     g_gridEnabled        = true;
bool     g_soundEnabled       = true;
COLORREF g_bgColor            = RGB(192, 192, 192);
int      g_geometryMode       = 1;   // 1 = classic 16x8, 0 = smooth 64x32
bool     g_ballLightingEnabled = true;
int      g_multiMonitorMode   = 0;   // 0=Single,1=Extended,2=Replicated,3=Unified
bool     g_exitOnMouseMove    = true;
int      g_frameRateMode      = FR_VSYNC;
int      g_ballSpeedPct       = 100;
int      g_shadowOpacityPct   = 40;

// Derived
float g_timeScale = BASE_TIME_SCALE;

// Defaults
static const bool     DEF_FLOOR_SHADOW   = true;
static const bool     DEF_WALL_SHADOW    = true;
static const bool     DEF_GRID           = true;
static const bool     DEF_SOUND          = true;
static const COLORREF DEF_BG_COLOR       = RGB(192, 192, 192);
static const int      DEF_GEOMETRY       = 1;
static const bool     DEF_BALL_LIGHTING  = true;
static const int      DEF_MULTIMON       = 0;
static const bool     DEF_EXIT_MOUSE     = true;
static const int      DEF_FRAMERATE      = FR_VSYNC;
static const int      DEF_BALLSPEED      = 100;
static const int      DEF_SHADOWOPACITY  = 40;

// Physics globals (Single / Replicated modes use these)
float g_ballX = 0.0f, g_ballY = 0.0f, g_ballZ = 0.0f;
float g_vx = INIT_VX, g_vy = REBOUND_VY, g_vz = 0.0f;
float g_spinAngle = 0.0f;
int   g_spinDir = 1;
float g_WALL_X = 1.0f, g_WALL_Z = 1.0f, g_FLOOR_Y = -1.0f;

// Timing
LARGE_INTEGER g_freq = {}, g_prev = {}, g_nextFrame = {};

// VSync entry point
typedef BOOL(WINAPI* PFN_wglSwapIntervalEXT)(int);
static PFN_wglSwapIntervalEXT p_wglSwapIntervalEXT = nullptr;
static bool g_vsyncAvailable = false;

static inline int IAbs(int v) { return v < 0 ? -v : v; }

// ---------------------------------------------------------------------------
// Diagnostics (watch with DebugView; nothing shows on screen)
// ---------------------------------------------------------------------------
static void LogDebug(const wchar_t* msg) {
    OutputDebugStringW(L"[BoingBall] ");
    OutputDebugStringW(msg);
    OutputDebugStringW(L"\n");
}
static void LogGLError(const wchar_t* where) {
    GLenum err;
    while ((err = glGetError()) != GL_NO_ERROR) {
        wchar_t buf[128];
        swprintf(buf, _countof(buf), L"[BoingBall] GL error 0x%X at %s\n", err, where);
        OutputDebugStringW(buf);
    }
}

// ---------------------------------------------------------------------------
// Registry — one generic DWORD read/write, thin typed wrappers on top.
// Values are mirrored into both the 32- and 64-bit hives.
// ---------------------------------------------------------------------------
static bool RegReadDword(const wchar_t* name, DWORD& out) {
    const REGSAM views[2] = { KEY_WOW64_64KEY, KEY_WOW64_32KEY };
    for (int i = 0; i < 2; ++i) {
        HKEY hKey;
        if (RegOpenKeyExW(HKEY_CURRENT_USER, kRegPath, 0, KEY_READ | views[i], &hKey) == ERROR_SUCCESS) {
            DWORD val = 0, type = 0, size = sizeof(DWORD);
            LONG r = RegQueryValueExW(hKey, name, nullptr, &type,
                                      reinterpret_cast<LPBYTE>(&val), &size);
            RegCloseKey(hKey);
            if (r == ERROR_SUCCESS && type == REG_DWORD) { out = val; return true; }
        }
    }
    return false;
}
static void RegWriteDword(const wchar_t* name, DWORD value) {
    const REGSAM views[2] = { KEY_WOW64_64KEY, KEY_WOW64_32KEY };
    for (int i = 0; i < 2; ++i) {
        HKEY hKey; DWORD disp = 0;
        if (RegCreateKeyExW(HKEY_CURRENT_USER, kRegPath, 0, nullptr, 0,
                            KEY_WRITE | views[i], nullptr, &hKey, &disp) == ERROR_SUCCESS) {
            RegSetValueExW(hKey, name, 0, REG_DWORD,
                           reinterpret_cast<const BYTE*>(&value), sizeof(DWORD));
            RegCloseKey(hKey);
        }
    }
}
static bool     RegReadBool(const wchar_t* n, bool d)  { DWORD v; return RegReadDword(n, v) ? (v != 0) : d; }
static int      RegReadInt (const wchar_t* n, int d)   { DWORD v; return RegReadDword(n, v) ? (int)v : d; }
static COLORREF RegReadColor(const wchar_t* n, COLORREF d){ DWORD v; return RegReadDword(n, v) ? (COLORREF)v : d; }
static void     RegWriteBool(const wchar_t* n, bool v) { RegWriteDword(n, v ? 1u : 0u); }
static void     RegWriteInt (const wchar_t* n, int v)  { RegWriteDword(n, (DWORD)v); }
static void     RegWriteColor(const wchar_t* n, COLORREF v){ RegWriteDword(n, (DWORD)v); }

static void ApplyDerivedSettings() {
    if (g_ballSpeedPct < 10)   g_ballSpeedPct = 10;
    if (g_ballSpeedPct > 400)  g_ballSpeedPct = 400;
    if (g_shadowOpacityPct < 0)   g_shadowOpacityPct = 0;
    if (g_shadowOpacityPct > 100) g_shadowOpacityPct = 100;
    if (g_frameRateMode < FR_VSYNC || g_frameRateMode > FR_120) g_frameRateMode = DEF_FRAMERATE;
    g_timeScale = BASE_TIME_SCALE * (g_ballSpeedPct / 100.0f);
}

static void LoadSettingsFromRegistry() {
    g_floorShadowEnabled  = RegReadBool (L"FloorShadow",      DEF_FLOOR_SHADOW);
    g_wallShadowEnabled   = RegReadBool (L"WallShadow",       DEF_WALL_SHADOW);
    g_gridEnabled         = RegReadBool (L"Grid",             DEF_GRID);
    g_soundEnabled        = RegReadBool (L"Sound",            DEF_SOUND);
    g_bgColor             = RegReadColor(L"BackgroundColor",  DEF_BG_COLOR);
    g_geometryMode        = RegReadInt  (L"GeometryMode",     DEF_GEOMETRY);
    g_ballLightingEnabled = RegReadBool (L"BallLighting",     DEF_BALL_LIGHTING);
    g_multiMonitorMode    = RegReadInt  (L"MultiMonitorMode", DEF_MULTIMON);
    g_exitOnMouseMove     = RegReadBool (L"ExitOnMouseMove",  DEF_EXIT_MOUSE);
    g_frameRateMode       = RegReadInt  (L"FrameRateMode",    DEF_FRAMERATE);
    g_ballSpeedPct        = RegReadInt  (L"BallSpeedPct",     DEF_BALLSPEED);
    g_shadowOpacityPct    = RegReadInt  (L"ShadowOpacityPct", DEF_SHADOWOPACITY);
    ApplyDerivedSettings();
}

static void QuitSaver() {
    g_running = false;
    if (!g_preview && g_cursorHidden) { ShowCursor(TRUE); g_cursorHidden = false; }
    if (g_hWnd) PostMessage(g_hWnd, WM_CLOSE, 0, 0);
}

// ---------------------------------------------------------------------------
// OpenGL helpers
// ---------------------------------------------------------------------------
static bool SetWindowPixelFormat(HDC hdc) {
    if (!hdc) return false;
    PIXELFORMATDESCRIPTOR pfd = {};
    pfd.nSize = sizeof(pfd);
    pfd.nVersion = 1;
    pfd.dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER;
    pfd.iPixelType = PFD_TYPE_RGBA;
    pfd.cColorBits = 24;
    pfd.cDepthBits = 24;
    pfd.cStencilBits = 8;
    int pf = ChoosePixelFormat(hdc, &pfd);
    if (pf == 0) return false;
    if (!SetPixelFormat(hdc, pf, &pfd)) return GetPixelFormat(hdc) != 0; // already set is fine
    return true;
}

struct MonitorWindow {
    HWND   hWnd = nullptr;
    HDC    hDC  = nullptr;
    HGLRC  hGL  = nullptr;
    GLuint      checkerTex = 0;
    GLUquadric* quadric    = nullptr;
    float wallX = 1.0f, wallZ = 1.0f, floorY = -1.0f;
    float camDist = 2.0f;   // camera pull-back; varies by mode (see ApplyViewportAndProjection)
    float ballX = -0.5f, ballY = 0.0f, ballZ = 0.0f;
    float vx = INIT_VX, vy = REBOUND_VY, vz = 0.0f;
    float spinAngle = 0.0f;
    int   spinDir = 1;
};

std::vector<MonitorWindow> g_monitorWindows;
std::vector<HWND>          g_blankWindows;   // black cover windows (Single mode)

static GLuint MakeCheckerTexture() {
    const int TEX = 128;
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    std::vector<unsigned char> data((size_t)TEX * TEX * 3);
    for (int y = 0; y < TEX; ++y) {
        for (int x = 0; x < TEX; ++x) {
            int cx = x / (TEX / 16), cy = y / (TEX / 8);
            bool red = ((cx + cy) % 2) == 0;
            int i = (y * TEX + x) * 3;
            data[i]     = red ? 220 : 240;
            data[i + 1] = red ? 30  : 240;
            data[i + 2] = red ? 30  : 240;
        }
    }
    GLuint tex = 0;
    glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_2D, tex);
    gluBuild2DMipmaps(GL_TEXTURE_2D, GL_RGB, TEX, TEX, GL_RGB, GL_UNSIGNED_BYTE, data.data());
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
    return tex;
}

static void ApplyViewportAndProjection(MonitorWindow& mw, int w, int h) {
    if (w <= 0) w = 1;
    if (h <= 0) h = 1;
    glViewport(0, 0, w, h);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    float aspect = (float)w / (float)h;

    // Unified spans the whole (often ultra-wide) virtual screen in ONE frustum.
    // A 45-deg vertical FOV there yields a very large horizontal FOV, which
    // projects the off-axis sphere as a stretched ellipse (the "deforming ball"
    // once it leaves the primary screen). Use a flatter FOV in Unified and pull
    // the camera back so the visible height — and thus the physics bounds — stay
    // identical to the other modes; only the perspective spread is reduced.
    float fovY = (g_multiMonitorMode == 3) ? UNIFIED_FOV_Y : DEFAULT_FOV_Y;
    gluPerspective(fovY, aspect, 0.1, 100.0);

    float halfHeight = VISIBLE_HALF_H;                           // same for every mode
    mw.camDist = halfHeight / tanf((fovY * (PI_F / 180.0f)) / 2.0f);
    float halfWidth  = halfHeight * aspect;
    mw.wallX  = halfWidth;
    mw.wallZ  = halfWidth;
    mw.floorY = -halfHeight;
}

static void ApplySwapInterval() {
    if (!p_wglSwapIntervalEXT) {
        p_wglSwapIntervalEXT = (PFN_wglSwapIntervalEXT)wglGetProcAddress("wglSwapIntervalEXT");
        g_vsyncAvailable = (p_wglSwapIntervalEXT != nullptr);
    }
    if (p_wglSwapIntervalEXT)
        p_wglSwapIntervalEXT(g_frameRateMode == FR_VSYNC ? 1 : 0);
}

static void SetupGL(MonitorWindow& mw, int w, int h) {
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_TEXTURE_2D);
    glEnable(GL_LIGHTING);
    glEnable(GL_LIGHT0);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    GLfloat lightDir[]     = { -0.5f, 0.8f, 0.6f, 0.0f };
    glLightfv(GL_LIGHT0, GL_POSITION, lightDir);
    GLfloat globalAmbient[] = { 0.3f, 0.3f, 0.3f, 1.0f };
    glLightModelfv(GL_LIGHT_MODEL_AMBIENT, globalAmbient);
    GLfloat ambient[]       = { 0.4f, 0.4f, 0.4f, 1.0f };
    glLightfv(GL_LIGHT0, GL_AMBIENT, ambient);

    mw.checkerTex = MakeCheckerTexture();
    glBindTexture(GL_TEXTURE_2D, mw.checkerTex);
    mw.quadric = gluNewQuadric();
    gluQuadricTexture(mw.quadric, GL_TRUE);
    gluQuadricNormals(mw.quadric, GLU_SMOOTH);

    ApplyViewportAndProjection(mw, w, h);
    ApplySwapInterval();
    LogGLError(L"SetupGL");
}

// Create DC + context + GL state for a window; false on any failure (window freed by caller).
static bool InitGLWindow(MonitorWindow& mw, HWND hWnd, int w, int h) {
    mw.hWnd = hWnd;
    mw.hDC  = GetDC(hWnd);
    if (!mw.hDC || !SetWindowPixelFormat(mw.hDC)) {
        if (mw.hDC) ReleaseDC(hWnd, mw.hDC);
        mw.hDC = nullptr;
        return false;
    }
    mw.hGL = wglCreateContext(mw.hDC);
    if (!mw.hGL || !wglMakeCurrent(mw.hDC, mw.hGL)) {
        if (mw.hGL) wglDeleteContext(mw.hGL);
        ReleaseDC(hWnd, mw.hDC);
        mw.hGL = nullptr; mw.hDC = nullptr;
        return false;
    }
    SetupGL(mw, w, h);
    return true;
}

static void SeedBallEdge(MonitorWindow& mw) {   // start near a wall (full-screen modes)
    mw.ballX = -0.5f;
    mw.ballY = mw.floorY + BALL_RADIUS;
    mw.ballZ = 0.0f;
    mw.vx = INIT_VX; mw.vy = REBOUND_VY; mw.vz = 0.0f;
    mw.spinAngle = 0.0f; mw.spinDir = 1;
}
static void SeedBallCentered(MonitorWindow& mw) { // start mid-air centered (single/preview)
    g_ballX = 0.0f;
    g_ballY = (mw.floorY + BALL_RADIUS) + (fabsf(mw.floorY) * 0.5f);
    g_ballZ = 0.0f;
    g_vx = INIT_VX; g_vy = 0.0f; g_vz = 0.0f;
    g_spinAngle = 0.0f; g_spinDir = 1;
    mw.ballX = g_ballX; mw.ballY = g_ballY; mw.ballZ = g_ballZ;
    mw.vx = g_vx; mw.vy = g_vy; mw.vz = g_vz;
    mw.spinAngle = g_spinAngle; mw.spinDir = g_spinDir;
}

// ---------------------------------------------------------------------------
// Timing
// ---------------------------------------------------------------------------
static void InitTimer() {
    QueryPerformanceFrequency(&g_freq);
    QueryPerformanceCounter(&g_prev);
    g_nextFrame.QuadPart = 0;
}
static float ComputeDeltaTime() {
    LARGE_INTEGER now; QueryPerformanceCounter(&now);
    float dt = (float)(now.QuadPart - g_prev.QuadPart) / (float)g_freq.QuadPart;
    g_prev = now;
    if (dt > 0.05f) dt = 0.05f;
    return dt;
}
static void LimitFrameRate(int fps) {
    if (fps <= 0 || g_freq.QuadPart == 0) return;
    LONGLONG period = g_freq.QuadPart / fps;
    LARGE_INTEGER now; QueryPerformanceCounter(&now);
    if (g_nextFrame.QuadPart == 0) g_nextFrame.QuadPart = now.QuadPart + period;
    LONGLONG remaining = g_nextFrame.QuadPart - now.QuadPart;
    if (remaining > 0) {
        double ms = (double)remaining * 1000.0 / (double)g_freq.QuadPart;
        if (ms > 2.0) Sleep((DWORD)(ms - 1.0));         // coarse wait
        do { QueryPerformanceCounter(&now); }           // spin the last bit
        while (now.QuadPart < g_nextFrame.QuadPart);
    }
    g_nextFrame.QuadPart += period;
    QueryPerformanceCounter(&now);
    if (g_nextFrame.QuadPart < now.QuadPart) g_nextFrame.QuadPart = now.QuadPart + period; // resync
}

// ---------------------------------------------------------------------------
// Physics
// ---------------------------------------------------------------------------
static inline void PlayBoing(int id) {
    if (g_soundEnabled && !g_soundPlayedThisFrame) {
        PlaySound(MAKEINTRESOURCE(id), g_hInst, SND_RESOURCE | SND_ASYNC);
        g_soundPlayedThisFrame = true;
    }
}

static void UpdatePhysicsGlobal(float dt) {
    g_spinAngle += g_spinDir * SPIN_SPEED * dt;
    if (g_spinAngle > 360.0f) g_spinAngle -= 360.0f;
    if (g_spinAngle < 0.0f)   g_spinAngle += 360.0f;
    g_vy += GRAVITY * dt;
    g_ballX += g_vx * dt; g_ballY += g_vy * dt; g_ballZ += g_vz * dt;
    if (g_ballY < g_FLOOR_Y + BALL_RADIUS) { g_ballY = g_FLOOR_Y + BALL_RADIUS; g_vy = REBOUND_VY; PlayBoing(BOINGF); }
    if (g_ballX > g_WALL_X - BALL_RADIUS)  { g_ballX = g_WALL_X - BALL_RADIUS; g_vx = -fabsf(g_vx); g_spinDir *= -1; PlayBoing(BOINGW); }
    else if (g_ballX < -g_WALL_X + BALL_RADIUS) { g_ballX = -g_WALL_X + BALL_RADIUS; g_vx = +fabsf(g_vx); g_spinDir *= -1; PlayBoing(BOINGW); }
    if (g_ballZ > g_WALL_Z - BALL_RADIUS)  { g_ballZ = g_WALL_Z - BALL_RADIUS; g_vz = -fabsf(g_vz); }
    else if (g_ballZ < -g_WALL_Z + BALL_RADIUS) { g_ballZ = -g_WALL_Z + BALL_RADIUS; g_vz = +fabsf(g_vz); }
}

static void UpdatePhysicsMW(MonitorWindow& mw, float dt) {
    mw.spinAngle += mw.spinDir * SPIN_SPEED * dt;
    if (mw.spinAngle > 360.0f) mw.spinAngle -= 360.0f;
    if (mw.spinAngle < 0.0f)   mw.spinAngle += 360.0f;
    mw.vy += GRAVITY * dt;
    mw.ballX += mw.vx * dt; mw.ballY += mw.vy * dt; mw.ballZ += mw.vz * dt;
    if (mw.ballY < mw.floorY + BALL_RADIUS) { mw.ballY = mw.floorY + BALL_RADIUS; mw.vy = REBOUND_VY; PlayBoing(BOINGF); }
    if (mw.ballX > mw.wallX - BALL_RADIUS)  { mw.ballX = mw.wallX - BALL_RADIUS; mw.vx = -fabsf(mw.vx); mw.spinDir *= -1; PlayBoing(BOINGW); }
    else if (mw.ballX < -mw.wallX + BALL_RADIUS) { mw.ballX = -mw.wallX + BALL_RADIUS; mw.vx = +fabsf(mw.vx); mw.spinDir *= -1; PlayBoing(BOINGW); }
    if (mw.ballZ > mw.wallZ - BALL_RADIUS)  { mw.ballZ = mw.wallZ - BALL_RADIUS; mw.vz = -fabsf(mw.vz); }
    else if (mw.ballZ < -mw.wallZ + BALL_RADIUS) { mw.ballZ = -mw.wallZ + BALL_RADIUS; mw.vz = +fabsf(mw.vz); }
}

static void DrawSphere(const MonitorWindow& mw, float r) {
    glBindTexture(GL_TEXTURE_2D, mw.checkerTex);
    int slices = (g_geometryMode == 1) ? 16 : 64;
    int stacks = (g_geometryMode == 1) ? 8  : 32;
    gluSphere(mw.quadric, r, slices, stacks);
}

static void RenderFrameMonitor(MonitorWindow& mw, bool useGlobalState, float dt) {
    if (!wglMakeCurrent(mw.hDC, mw.hGL)) return;

    if (mw.checkerTex == 0 || !glIsTexture(mw.checkerTex)) {
        if (mw.checkerTex) { glDeleteTextures(1, &mw.checkerTex); }   // avoid leaking the old name
        mw.checkerTex = MakeCheckerTexture();
    }
    glBindTexture(GL_TEXTURE_2D, mw.checkerTex);
    if (mw.quadric == nullptr) {
        mw.quadric = gluNewQuadric();
        gluQuadricTexture(mw.quadric, GL_TRUE);
        gluQuadricNormals(mw.quadric, GLU_SMOOTH);
    }

    RECT rc; GetClientRect(mw.hWnd, &rc);
    ApplyViewportAndProjection(mw, rc.right - rc.left, rc.bottom - rc.top);

    if (!useGlobalState) UpdatePhysicsMW(mw, dt * g_timeScale);

    glClearColor(GetRValue(g_bgColor) / 255.0f, GetGValue(g_bgColor) / 255.0f,
                 GetBValue(g_bgColor) / 255.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    glTranslatef(0, 0, -mw.camDist);

    glDisable(GL_LIGHTING);
    glColor3f(0.3f, 0.6f, 1.0f);
    glLineWidth(2.0f);

    if (g_gridEnabled) {
        glBegin(GL_LINES);
        for (float i = -1.0f; i <= 1.0f; i += 0.2f) {
            glVertex3f(i, mw.floorY, -1.0f); glVertex3f(i, mw.floorY, 1.0f);
            glVertex3f(-1.0f, mw.floorY, i); glVertex3f(1.0f, mw.floorY, i);
        }
        glEnd();
        glBegin(GL_LINES);
        for (float x = -1.0f; x <= 1.0f; x += 0.2f) {
            glVertex3f(x, mw.floorY, -1.0f); glVertex3f(x, mw.floorY + 2.0f, -1.0f);
        }
        for (float y = mw.floorY; y <= mw.floorY + 2.0f; y += 0.2f) {
            glVertex3f(-1.0f, y, -1.0f); glVertex3f(1.0f, y, -1.0f);
        }
        glEnd();
    }

    float shadowA = g_shadowOpacityPct / 100.0f;
    if (g_floorShadowEnabled) {
        glDisable(GL_LIGHTING);
        glColor4f(0.0f, 0.0f, 0.0f, shadowA);
        glPushMatrix();
        if (useGlobalState) glTranslatef(g_ballX, g_FLOOR_Y + 0.001f, g_ballZ);
        else                glTranslatef(mw.ballX, mw.floorY + 0.001f, mw.ballZ);
        glScalef(1.0f, 0.1f, 1.0f);
        DrawSphere(mw, BALL_RADIUS);
        glPopMatrix();
    }
    if (g_wallShadowEnabled) {
        glDisable(GL_LIGHTING);
        glColor4f(0.0f, 0.0f, 0.0f, shadowA * 0.75f);
        glPushMatrix();
        if (useGlobalState) glTranslatef(g_ballX, g_ballY, -1.0f);
        else                glTranslatef(mw.ballX, mw.ballY, -1.0f);
        glScalef(1.0f, 1.0f, 0.1f);
        DrawSphere(mw, BALL_RADIUS);
        glPopMatrix();
    }

    glEnable(GL_LIGHTING);
    glPushMatrix();
    if (useGlobalState) {
        glTranslatef(g_ballX, g_ballY, g_ballZ);
        glRotatef(90.0f, 1, 0, 0); glRotatef(-15.0f, 0, 1, 0); glRotatef(g_spinAngle, 0, 0, 1);
    } else {
        glTranslatef(mw.ballX, mw.ballY, mw.ballZ);
        glRotatef(90.0f, 1, 0, 0); glRotatef(-15.0f, 0, 1, 0); glRotatef(mw.spinAngle, 0, 0, 1);
    }
    if (!g_ballLightingEnabled) { glDisable(GL_LIGHTING); glColor3f(1.0f, 1.0f, 1.0f); }
    DrawSphere(mw, BALL_RADIUS);
    if (!g_ballLightingEnabled) glEnable(GL_LIGHTING);
    glPopMatrix();

    if (!SwapBuffers(mw.hDC)) {
        if (g_preview) {
            static bool loggedOnce = false;
            if (!loggedOnce) { LogDebug(L"SwapBuffers failed in preview — skipping frame"); loggedOnce = true; }
            return;
        }
        g_deviceLost = true;
        LogDebug(L"SwapBuffers failed — display surface lost, scheduling rebuild");
        g_rebuildNeeded = true;
        return;
    }
    LogGLError(L"RenderFrameMonitor");
}

// ---------------------------------------------------------------------------
// Config dialog
// ---------------------------------------------------------------------------
static const int kSpeedValues[]  = { 50, 75, 100, 125, 150, 200 };
static const int kShadowValues[] = { 20, 40, 60, 80 };

static int NearestIndex(const int* arr, int n, int val) {
    int best = 0, bestd = 0x7fffffff;
    for (int i = 0; i < n; ++i) { int d = IAbs(arr[i] - val); if (d < bestd) { bestd = d; best = i; } }
    return best;
}
static void FillCombo(HWND hDlg, int id, const wchar_t** items, int n, int sel) {
    HWND c = GetDlgItem(hDlg, id);
    SendMessageW(c, CB_RESETCONTENT, 0, 0);
    for (int i = 0; i < n; ++i) SendMessageW(c, CB_ADDSTRING, 0, (LPARAM)items[i]);
    SendMessageW(c, CB_SETCURSEL, (WPARAM)sel, 0);
}

static void DlgLoadControls(HWND hDlg) {
    static const wchar_t* frItems[]  = { L"VSync", L"Unlimited", L"30 FPS", L"60 FPS", L"120 FPS" };
    static const wchar_t* spItems[]  = { L"50%", L"75%", L"100%", L"125%", L"150%", L"200%" };
    static const wchar_t* shItems[]  = { L"20%", L"40%", L"60%", L"80%" };

    CheckDlgButton(hDlg, IDC_FLOORSHADOW,  g_floorShadowEnabled  ? BST_CHECKED : BST_UNCHECKED);
    CheckDlgButton(hDlg, IDC_WALLSHADOW,   g_wallShadowEnabled   ? BST_CHECKED : BST_UNCHECKED);
    CheckDlgButton(hDlg, IDC_GRID,         g_gridEnabled         ? BST_CHECKED : BST_UNCHECKED);
    CheckDlgButton(hDlg, IDC_SOUND,        g_soundEnabled        ? BST_CHECKED : BST_UNCHECKED);
    CheckDlgButton(hDlg, IDC_GEOMETRY,     g_geometryMode        ? BST_CHECKED : BST_UNCHECKED);
    CheckDlgButton(hDlg, IDC_BALLLIGHTING, g_ballLightingEnabled ? BST_CHECKED : BST_UNCHECKED);
    CheckDlgButton(hDlg, IDC_EXITMOUSE,    g_exitOnMouseMove     ? BST_CHECKED : BST_UNCHECKED);

    // Set the monitor-mode radios explicitly. CheckRadioButton needs idFirst<=idLast,
    // but IDC_MONITOR_SINGLE (1012) is numerically AFTER IDC_MONITOR_UNIFIED (1011),
    // so a range call would be empty and leave every radio unchecked. Set each one.
    CheckDlgButton(hDlg, IDC_MONITOR_SINGLE,     BST_UNCHECKED);
    CheckDlgButton(hDlg, IDC_MONITOR_EXTENDED,   BST_UNCHECKED);
    CheckDlgButton(hDlg, IDC_MONITOR_REPLICATED, BST_UNCHECKED);
    CheckDlgButton(hDlg, IDC_MONITOR_UNIFIED,    BST_UNCHECKED);
    int mId = (g_multiMonitorMode == 1) ? IDC_MONITOR_EXTENDED :
              (g_multiMonitorMode == 2) ? IDC_MONITOR_REPLICATED :
              (g_multiMonitorMode == 3) ? IDC_MONITOR_UNIFIED : IDC_MONITOR_SINGLE;
    CheckDlgButton(hDlg, mId, BST_CHECKED);

    FillCombo(hDlg, IDC_FRAMERATE, frItems, _countof(frItems), g_frameRateMode);
    FillCombo(hDlg, IDC_BALLSPEED, spItems, _countof(spItems),
              NearestIndex(kSpeedValues, _countof(kSpeedValues), g_ballSpeedPct));
    FillCombo(hDlg, IDC_SHADOWOPACITY, shItems, _countof(shItems),
              NearestIndex(kShadowValues, _countof(kShadowValues), g_shadowOpacityPct));
}

static INT_PTR CALLBACK ConfigDlgProc(HWND hDlg, UINT msg, WPARAM wParam, LPARAM) {
    switch (msg) {
    case WM_INITDIALOG:
        LoadSettingsFromRegistry();
        DlgLoadControls(hDlg);
        return TRUE;

    case WM_COMMAND:
        switch (LOWORD(wParam)) {
        case IDC_BGCOLOR: {
            static COLORREF custom[16] = { 0 };
            CHOOSECOLOR cc = { sizeof(cc) };
            cc.hwndOwner = hDlg; cc.lpCustColors = custom; cc.rgbResult = g_bgColor;
            cc.Flags = CC_RGBINIT | CC_FULLOPEN;
            if (ChooseColor(&cc)) g_bgColor = cc.rgbResult;
            return TRUE;
        }
        case IDC_RESTORE:
            g_floorShadowEnabled = DEF_FLOOR_SHADOW; g_wallShadowEnabled = DEF_WALL_SHADOW;
            g_gridEnabled = DEF_GRID; g_soundEnabled = DEF_SOUND; g_bgColor = DEF_BG_COLOR;
            g_geometryMode = DEF_GEOMETRY; g_ballLightingEnabled = DEF_BALL_LIGHTING;
            g_multiMonitorMode = DEF_MULTIMON; g_exitOnMouseMove = DEF_EXIT_MOUSE;
            g_frameRateMode = DEF_FRAMERATE; g_ballSpeedPct = DEF_BALLSPEED;
            g_shadowOpacityPct = DEF_SHADOWOPACITY;
            DlgLoadControls(hDlg);
            return TRUE;

        case IDOK: {
            g_floorShadowEnabled  = IsDlgButtonChecked(hDlg, IDC_FLOORSHADOW)  == BST_CHECKED;
            g_wallShadowEnabled   = IsDlgButtonChecked(hDlg, IDC_WALLSHADOW)   == BST_CHECKED;
            g_gridEnabled         = IsDlgButtonChecked(hDlg, IDC_GRID)         == BST_CHECKED;
            g_soundEnabled        = IsDlgButtonChecked(hDlg, IDC_SOUND)        == BST_CHECKED;
            g_geometryMode        = (IsDlgButtonChecked(hDlg, IDC_GEOMETRY)    == BST_CHECKED) ? 1 : 0;
            g_ballLightingEnabled = IsDlgButtonChecked(hDlg, IDC_BALLLIGHTING) == BST_CHECKED;
            g_exitOnMouseMove     = IsDlgButtonChecked(hDlg, IDC_EXITMOUSE)    == BST_CHECKED;

            if      (IsDlgButtonChecked(hDlg, IDC_MONITOR_EXTENDED)   == BST_CHECKED) g_multiMonitorMode = 1;
            else if (IsDlgButtonChecked(hDlg, IDC_MONITOR_REPLICATED) == BST_CHECKED) g_multiMonitorMode = 2;
            else if (IsDlgButtonChecked(hDlg, IDC_MONITOR_UNIFIED)    == BST_CHECKED) g_multiMonitorMode = 3;
            else g_multiMonitorMode = 0;

            int fr = (int)SendDlgItemMessage(hDlg, IDC_FRAMERATE, CB_GETCURSEL, 0, 0);
            if (fr == CB_ERR) fr = DEF_FRAMERATE;
            g_frameRateMode = fr;
            int sp = (int)SendDlgItemMessage(hDlg, IDC_BALLSPEED, CB_GETCURSEL, 0, 0);
            g_ballSpeedPct = (sp >= 0 && sp < (int)_countof(kSpeedValues)) ? kSpeedValues[sp] : DEF_BALLSPEED;
            int sh = (int)SendDlgItemMessage(hDlg, IDC_SHADOWOPACITY, CB_GETCURSEL, 0, 0);
            g_shadowOpacityPct = (sh >= 0 && sh < (int)_countof(kShadowValues)) ? kShadowValues[sh] : DEF_SHADOWOPACITY;

            RegWriteBool (L"FloorShadow",      g_floorShadowEnabled);
            RegWriteBool (L"WallShadow",       g_wallShadowEnabled);
            RegWriteBool (L"Grid",             g_gridEnabled);
            RegWriteBool (L"Sound",            g_soundEnabled);
            RegWriteColor(L"BackgroundColor",  g_bgColor);
            RegWriteInt  (L"GeometryMode",     g_geometryMode);
            RegWriteBool (L"BallLighting",     g_ballLightingEnabled);
            RegWriteInt  (L"MultiMonitorMode", g_multiMonitorMode);
            RegWriteBool (L"ExitOnMouseMove",  g_exitOnMouseMove);
            RegWriteInt  (L"FrameRateMode",    g_frameRateMode);
            RegWriteInt  (L"BallSpeedPct",     g_ballSpeedPct);
            RegWriteInt  (L"ShadowOpacityPct", g_shadowOpacityPct);

            EndDialog(hDlg, IDOK);
            return TRUE;
        }
        case IDCANCEL:
            EndDialog(hDlg, IDCANCEL);
            return TRUE;
        }
        break;
    }
    return FALSE;
}

// ---------------------------------------------------------------------------
// Input dismissal shared by both window procs
// ---------------------------------------------------------------------------
static void HandleMouseMove() {
    if (g_preview || !g_exitOnMouseMove) return;
    POINT p; GetCursorPos(&p);
    if (!g_mouseInit) { g_lastMouse = p; g_mouseInit = true; return; }
    if (IAbs(p.x - g_lastMouse.x) > MOUSE_THRESHOLD || IAbs(p.y - g_lastMouse.y) > MOUSE_THRESHOLD)
        QuitSaver();
}

static LRESULT CALLBACK WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case WM_CREATE:
        g_running = true;
        return 0;

    case WM_PAINT: {
        PAINTSTRUCT ps; BeginPaint(hWnd, &ps); EndPaint(hWnd, &ps);
        return 0;
    }

    case WM_DISPLAYCHANGE:
        if (g_preview) return 0;
        g_deviceLost = true; g_rebuildNeeded = true;
        LogDebug(L"WM_DISPLAYCHANGE — scheduling rebuild");
        return 0;

    case WM_POWERBROADCAST:
        if (wParam == PBT_APMQUERYSUSPEND || wParam == PBT_APMSUSPEND) {
            g_suspended = true; LogDebug(L"suspend — pausing render"); return TRUE;
        }
        if (wParam == PBT_APMRESUMESUSPEND || wParam == PBT_APMRESUMEAUTOMATIC) {
            g_suspended = false; g_deviceLost = true;
            if (!g_preview) g_rebuildNeeded = true;
            LogDebug(L"resume — scheduling rebuild"); return TRUE;
        }
        return DefWindowProc(hWnd, msg, wParam, lParam);

    case WM_MOUSEMOVE:
        HandleMouseMove();
        return 0;

    case WM_LBUTTONDOWN: case WM_RBUTTONDOWN: case WM_MBUTTONDOWN:
    case WM_MOUSEWHEEL:  case WM_KEYDOWN:     case WM_SYSKEYDOWN:
        if (!g_preview) QuitSaver();
        return 0;

    case WM_DESTROY:
        if (!g_rebuilding) PostQuitMessage(0);
        return 0;

    default:
        return DefWindowProc(hWnd, msg, wParam, lParam);
    }
}

// Black cover windows (Single mode on secondary monitors): paint black, catch input.
static LRESULT CALLBACK BlankWndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case WM_MOUSEMOVE:
        HandleMouseMove();
        return 0;
    case WM_LBUTTONDOWN: case WM_RBUTTONDOWN: case WM_MBUTTONDOWN:
    case WM_MOUSEWHEEL:  case WM_KEYDOWN:     case WM_SYSKEYDOWN:
        if (!g_preview) QuitSaver();
        return 0;
    default:
        return DefWindowProc(hWnd, msg, wParam, lParam);
    }
}

static void EnsureRegisteredClass(HINSTANCE hInst, const wchar_t* name, WNDPROC proc, HBRUSH bg) {
    WNDCLASSEX existing = { sizeof(WNDCLASSEX) };
    if (GetClassInfoEx(hInst, name, &existing)) return;
    WNDCLASSEX wcx = { sizeof(WNDCLASSEX) };
    wcx.style = CS_OWNDC;
    wcx.lpfnWndProc = proc;
    wcx.hInstance = hInst;
    wcx.hCursor = LoadCursor(NULL, IDC_ARROW);
    wcx.lpszClassName = name;
    wcx.hbrBackground = bg;
    RegisterClassEx(&wcx);
}

// ---------------------------------------------------------------------------
// Monitor enumeration
// ---------------------------------------------------------------------------
// Extended / Replicated: a GL popup on every monitor.
static BOOL CALLBACK EnumGLProc(HMONITOR, HDC, LPRECT r, LPARAM lParam) {
    HINSTANCE hInst = (HINSTANCE)lParam;
    const int w = r->right - r->left, h = r->bottom - r->top;
    HWND hWnd = CreateWindowEx(WS_EX_TOPMOST, kSaverClassName, L"", WS_POPUP,
                               r->left, r->top, w, h, NULL, NULL, hInst, NULL);
    if (!hWnd) return TRUE;
    SetWindowPos(hWnd, HWND_TOPMOST, r->left, r->top, w, h, SWP_SHOWWINDOW | SWP_NOACTIVATE);
    ShowWindow(hWnd, SW_SHOW); UpdateWindow(hWnd);

    MonitorWindow mw{};
    if (!InitGLWindow(mw, hWnd, w, h)) { DestroyWindow(hWnd); return TRUE; }
    SeedBallEdge(mw);
    if (g_multiMonitorMode == 1) {          // Extended: desync the balls a little
        int idx = (int)g_monitorWindows.size();
        mw.ballX += 0.5f * idx; mw.ballY += 0.2f * idx; mw.vx += 0.1f * idx;
    }
    g_monitorWindows.push_back(mw);
    if (!g_hWnd) g_hWnd = hWnd;
    return TRUE;
}

// Single: GL popup on the primary monitor, black cover windows on the others.
static BOOL CALLBACK EnumSingleProc(HMONITOR hMon, HDC, LPRECT r, LPARAM lParam) {
    HINSTANCE hInst = (HINSTANCE)lParam;
    const int w = r->right - r->left, h = r->bottom - r->top;
    MONITORINFO mi = { sizeof(mi) };
    GetMonitorInfo(hMon, &mi);
    bool primary = (mi.dwFlags & MONITORINFOF_PRIMARY) != 0;

    if (primary) {
        HWND hWnd = CreateWindowEx(WS_EX_TOPMOST, kSaverClassName, L"", WS_POPUP,
                                   r->left, r->top, w, h, NULL, NULL, hInst, NULL);
        if (!hWnd) return TRUE;
        SetWindowPos(hWnd, HWND_TOPMOST, r->left, r->top, w, h, SWP_SHOWWINDOW | SWP_NOACTIVATE);
        ShowWindow(hWnd, SW_SHOW); UpdateWindow(hWnd);
        MonitorWindow mw{};
        if (!InitGLWindow(mw, hWnd, w, h)) { DestroyWindow(hWnd); return TRUE; }
        SeedBallCentered(mw);
        g_monitorWindows.push_back(mw);
        g_hWnd = hWnd;
    } else {
        HWND hb = CreateWindowEx(WS_EX_TOPMOST, kBlankClassName, L"", WS_POPUP,
                                 r->left, r->top, w, h, NULL, NULL, hInst, NULL);
        if (hb) {
            SetWindowPos(hb, HWND_TOPMOST, r->left, r->top, w, h, SWP_SHOWWINDOW | SWP_NOACTIVATE);
            ShowWindow(hb, SW_SHOW); UpdateWindow(hb);
            g_blankWindows.push_back(hb);
        }
    }
    return TRUE;
}

static void DestroyBlankWindows() {
    for (HWND h : g_blankWindows) if (h) DestroyWindow(h);
    g_blankWindows.clear();
}

// ---------------------------------------------------------------------------
// Window creation for all modes
// ---------------------------------------------------------------------------
static HWND CreateSaverWindow(HINSTANCE hInst, HWND hParent, bool preview) {
    EnsureRegisteredClass(hInst, kSaverClassName, WndProc, NULL);
    EnsureRegisteredClass(hInst, kBlankClassName, BlankWndProc, (HBRUSH)GetStockObject(BLACK_BRUSH));

    if (preview && hParent) {
        g_preview = true;
        RECT rc; GetClientRect(hParent, &rc);
        HWND hWnd = CreateWindowEx(0, kSaverClassName, L"", WS_CHILD | WS_VISIBLE,
                                   rc.left, rc.top, rc.right - rc.left, rc.bottom - rc.top,
                                   hParent, NULL, hInst, NULL);
        if (!hWnd) return nullptr;
        ShowWindow(hWnd, SW_SHOW); UpdateWindow(hWnd);
        MonitorWindow mw{};
        if (!InitGLWindow(mw, hWnd, rc.right - rc.left, rc.bottom - rc.top)) { DestroyWindow(hWnd); return nullptr; }
        SeedBallCentered(mw);
        g_monitorWindows.push_back(mw);
        g_hWnd = hWnd;
        return hWnd;
    }

    g_monitorWindows.clear();
    g_blankWindows.clear();

    switch (g_multiMonitorMode) {
    case 1: // Extended
    case 2: // Replicated
        EnumDisplayMonitors(NULL, NULL, EnumGLProc, (LPARAM)hInst);
        g_ballX = -0.5f; g_ballY = 0.0f; g_ballZ = 0.0f;
        g_vx = INIT_VX; g_vy = REBOUND_VY; g_vz = 0.0f; g_spinAngle = 0.0f; g_spinDir = 1;
        return g_hWnd;

    case 3: { // Unified: one GL window spanning the virtual screen
        int x = GetSystemMetrics(SM_XVIRTUALSCREEN), y = GetSystemMetrics(SM_YVIRTUALSCREEN);
        int w = GetSystemMetrics(SM_CXVIRTUALSCREEN), h = GetSystemMetrics(SM_CYVIRTUALSCREEN);
        HWND hWnd = CreateWindowEx(WS_EX_TOPMOST, kSaverClassName, L"", WS_POPUP,
                                   x, y, w, h, NULL, NULL, hInst, NULL);
        if (!hWnd) return nullptr;
        SetWindowPos(hWnd, HWND_TOPMOST, x, y, w, h, SWP_SHOWWINDOW | SWP_NOACTIVATE);
        ShowWindow(hWnd, SW_SHOW); UpdateWindow(hWnd);
        MonitorWindow mw{};
        if (!InitGLWindow(mw, hWnd, w, h)) { DestroyWindow(hWnd); return nullptr; }
        SeedBallEdge(mw);
        g_monitorWindows.push_back(mw);
        g_hWnd = hWnd;
        return g_hWnd;
    }

    default: // 0 — Single (primary GL + black covers elsewhere)
        EnumDisplayMonitors(NULL, NULL, EnumSingleProc, (LPARAM)hInst);
        return g_hWnd;
    }
}

static void TeardownWindows(bool keepDeviceObjects) {
    for (auto& mw : g_monitorWindows) {
        if (mw.hDC && mw.hGL && !g_deviceLost && keepDeviceObjects) {
            if (wglMakeCurrent(mw.hDC, mw.hGL)) {
                if (mw.checkerTex) { glDeleteTextures(1, &mw.checkerTex); mw.checkerTex = 0; }
                wglMakeCurrent(NULL, NULL);
            }
        }
        if (mw.quadric) { gluDeleteQuadric(mw.quadric); mw.quadric = nullptr; } // host-side, always safe
        if (mw.hGL) { wglDeleteContext(mw.hGL); mw.hGL = nullptr; }
        if (mw.hDC) { ReleaseDC(mw.hWnd, mw.hDC); mw.hDC = nullptr; }
        if (mw.hWnd) { DestroyWindow(mw.hWnd); mw.hWnd = nullptr; }
    }
    g_monitorWindows.clear();
    DestroyBlankWindows();
    g_hWnd = nullptr;
}

static void CleanupGL() {
    TeardownWindows(true);
    if (!g_preview && g_cursorHidden) { ShowCursor(TRUE); g_cursorHidden = false; }
}

static void RebuildWindows() {
    LogDebug(L"rebuilding windows after display/power event");
    g_rebuilding = true;
    TeardownWindows(true);
    g_deviceLost = false;
    CreateSaverWindow(g_hInst, nullptr, false);
    g_rebuilding = false;
    InitTimer();
    if (g_monitorWindows.empty()) { LogDebug(L"rebuild produced no windows — quitting"); QuitSaver(); }
    else if (g_hWnd) { SetForegroundWindow(g_hWnd); SetFocus(g_hWnd); }
}

// ---------------------------------------------------------------------------
// Command line: returns 'c' (config), 'p' (preview) or 's' (saver); fills parent.
// Per Microsoft KB 182383 the convention is: "/s" runs the saver, "/p <hwnd>"
// previews, "/c[:hwnd]" shows settings, and NO argument also shows settings.
// So anything that is not an explicit /s or /p defaults to the settings dialog.
// (The earlier default of "run the saver" is exactly why right-click > Configure
//  started the screensaver instead of opening settings.)
// ---------------------------------------------------------------------------
static wchar_t ParseCmdLine(const wchar_t* cmd, HWND& parent) {
    parent = nullptr;
    if (!cmd) return L'c';
    const wchar_t* p = cmd;
    while (*p == L' ' || *p == L'\t') ++p;
    if (*p == 0) return L'c';                 // no argument -> settings
    if (*p == L'/' || *p == L'-') ++p;
    wchar_t c = (wchar_t)towlower(*p);
    if (c == L's') return L's';               // run the saver (only explicit /s)
    const wchar_t* q = p + 1;                 // for /p and /c: optional ":hwnd" or " hwnd"
    if (*q == L':') ++q;
    while (*q == L' ' || *q == L'\t') ++q;
    if (*q) parent = (HWND)(uintptr_t)_wtoi(q);
    if (c == L'p') return L'p';               // preview
    return L'c';                              // /c, -c, or anything else -> settings
}

static void EnablePerMonitorDpi() {
    // Manifest already requests PerMonitorV2; this is a belt-and-suspenders fallback.
    typedef BOOL(WINAPI* PFN_SetCtx)(HANDLE);
    HMODULE u = GetModuleHandleW(L"user32.dll");
    if (!u) return;
    PFN_SetCtx fn = (PFN_SetCtx)GetProcAddress(u, "SetProcessDpiAwarenessContext");
    if (fn) fn((HANDLE)-4); // DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2
}

// ---------------------------------------------------------------------------
// Entry point
// ---------------------------------------------------------------------------
int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE, LPWSTR lpCmdLine, int) {
    g_hInst = hInstance;
    EnablePerMonitorDpi();

    INITCOMMONCONTROLSEX icc = { sizeof(icc), ICC_STANDARD_CLASSES };
    InitCommonControlsEx(&icc);

    HWND parent = nullptr;
    wchar_t mode = ParseCmdLine(lpCmdLine, parent);

    if (mode == L'c') {
        if (!parent) parent = GetForegroundWindow();   // KB 182383: modal to foreground window
        DialogBoxParamW(hInstance, MAKEINTRESOURCE(IDD_CONFIG), parent, ConfigDlgProc, 0);
        return 0;
    }

    LoadSettingsFromRegistry();

    bool preview = (mode == L'p' && parent != nullptr);
    g_hWnd = CreateSaverWindow(hInstance, parent, preview);
    if (!g_hWnd) {
        MessageBox(nullptr, L"Failed to create window!", L"BoingBallSaver", MB_OK | MB_ICONERROR);
        return 1;
    }

    ShowWindow(g_hWnd, SW_SHOW);
    UpdateWindow(g_hWnd);
    if (!g_preview) {
        if (!g_cursorHidden) { ShowCursor(FALSE); g_cursorHidden = true; }
        SetForegroundWindow(g_hWnd);
        SetFocus(g_hWnd);
    }

    timeBeginPeriod(1);
    InitTimer();

    MSG msg;
    while (g_running) {
        while (PeekMessage(&msg, nullptr, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) g_running = false;
            TranslateMessage(&msg);
            DispatchMessage(&msg);
        }
        if (!g_running) break;

        if (g_suspended) { Sleep(10); continue; }

        if (g_rebuildNeeded) {
            g_rebuildNeeded = false;
            RebuildWindows();
            if (!g_running) break;
        }

        g_soundPlayedThisFrame = false;
        float dt = ComputeDeltaTime();

        if (g_multiMonitorMode == 0 || g_multiMonitorMode == 2) {
            if (!g_monitorWindows.empty()) {
                MonitorWindow& first = g_monitorWindows[0];
                RECT rc; GetClientRect(first.hWnd, &rc);
                if (wglMakeCurrent(first.hDC, first.hGL)) {
                    ApplyViewportAndProjection(first, rc.right - rc.left, rc.bottom - rc.top);
                    g_WALL_X = first.wallX; g_WALL_Z = first.wallZ; g_FLOOR_Y = first.floorY;
                }
            }
            UpdatePhysicsGlobal(dt * g_timeScale);
        }

        for (auto& mw : g_monitorWindows) {
            bool global = (g_multiMonitorMode == 0 || g_multiMonitorMode == 2);
            RenderFrameMonitor(mw, global, dt);
        }

        // Frame pacing
        int fps = 0;
        if (g_frameRateMode == FR_VSYNC)        fps = g_vsyncAvailable ? 0 : 60; // vsync blocks in SwapBuffers
        else if (g_frameRateMode == FR_UNLIMITED) fps = 0;
        else if (g_frameRateMode == FR_30)      fps = 30;
        else if (g_frameRateMode == FR_60)      fps = 60;
        else if (g_frameRateMode == FR_120)     fps = 120;
        if (fps > 0) LimitFrameRate(fps);
        else         Sleep(0);
    }

    timeEndPeriod(1);
    CleanupGL();
    return 0;
}

// END OF FILE
