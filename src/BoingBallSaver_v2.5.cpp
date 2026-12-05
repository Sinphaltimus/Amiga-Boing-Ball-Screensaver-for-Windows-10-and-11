// BoingBallSaver.cpp - Amiga-style bouncing Boing Ball screensaver for Windows 10/11.
//
// Original author: Sinphaltimus Exmortus (aka AirTwerx / Lenny Rivera) with Copilot AI.
// Project: https://github.com/Sinphaltimus/Amiga-Boing-Ball-Screensaver-for-Windows-10-and-11
// License: MIT (unchanged).
//
// Modifications (c) 2026 Markus Debus, CITRO Computer. v2.5 adds many optional,
// individually toggleable effects (see CHANGELOG.md). The original MIT license
// and author credit are retained.
//
// v2.5 highlights (all optional in the settings dialog):
//   Ball:  resolution (16x8 / 64x32 / 128x64), size, count (multiple balls),
//          authentic 20deg tilt, squash & stretch on impact, anisotropic filtering.
//   Background: solid / vertical gradient / starfield, optional back-wall grid,
//          color themes.
//   Effects: floor reflection, motion trail, CRT scanlines, digital clock.
//   Performance: MSAA anti-aliasing (2x/4x/8x), frame-rate control.

#include <windows.h>
#include <GL/gl.h>
#include <GL/glu.h>
#include <commctrl.h>
#include <commdlg.h>
#include <shellapi.h>
#include <mmsystem.h>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstdint>
#include <cstring>
#include <cwchar>
#include <cwctype>
#include <vector>

#ifndef GL_CLAMP_TO_EDGE
#define GL_CLAMP_TO_EDGE 0x812F
#endif
#ifndef GL_MULTISAMPLE
#define GL_MULTISAMPLE 0x809D
#endif
#ifndef GL_TEXTURE_MAX_ANISOTROPY_EXT
#define GL_TEXTURE_MAX_ANISOTROPY_EXT 0x84FE
#define GL_MAX_TEXTURE_MAX_ANISOTROPY_EXT 0x84FF
#endif
#ifndef _countof
#define _countof(a) (sizeof(a) / sizeof((a)[0]))
#endif

// WGL_ARB_pixel_format tokens (for MSAA format selection)
#define WGL_DRAW_TO_WINDOW_ARB 0x2001
#define WGL_SUPPORT_OPENGL_ARB 0x2010
#define WGL_DOUBLE_BUFFER_ARB  0x2011
#define WGL_PIXEL_TYPE_ARB     0x2013
#define WGL_COLOR_BITS_ARB     0x2014
#define WGL_DEPTH_BITS_ARB     0x2022
#define WGL_STENCIL_BITS_ARB   0x2023
#define WGL_TYPE_RGBA_ARB      0x202B
#define WGL_SAMPLE_BUFFERS_ARB 0x2041
#define WGL_SAMPLES_ARB        0x2042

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
static const wchar_t* kSaverClassName = L"BoingBallSaver_v25";
static const wchar_t* kBlankClassName = L"BoingBlank_v25";
static const wchar_t* kRegPath        = L"Software\\AirTwerx\\BoingBallSaver";

static const float PI_F            = 3.14159265358979f;
static const float BALL_RADIUS     = 0.25f;
static const float GRAVITY         = -9.8f;
static const float BASE_TIME_SCALE = 0.5f;
static const float REBOUND_VY      = 4.5f;
static const float INIT_VX         = 0.8f;
static const float SPIN_SPEED      = 120.0f;
static const int   MOUSE_THRESHOLD = 6;
static const float DEFAULT_FOV_Y   = 45.0f;
static const float UNIFIED_FOV_Y   = 20.0f;
static const float VISIBLE_HALF_H  = 0.82842712f;
static const float IMPACT_DEFORM   = 0.30f;   // squash amount on impact
static const int   TRAIL_LEN       = 8;       // motion-trail ghost count
static const int   STAR_COUNT      = 220;

enum FrameRateMode { FR_VSYNC = 0, FR_UNLIMITED = 1, FR_30 = 2, FR_60 = 3, FR_120 = 4 };

// ---------------------------------------------------------------------------
// Run state
// ---------------------------------------------------------------------------
HINSTANCE g_hInst   = nullptr;
HWND      g_hWnd    = nullptr;
bool      g_running = false;
bool      g_preview = false;
bool      g_soundPlayedThisFrame = false;
bool      g_cursorHidden = false;
bool      g_deviceLost   = false;
bool      g_rebuildNeeded = false;
bool      g_suspended     = false;
bool      g_rebuilding    = false;

bool  g_mouseInit = false;
POINT g_lastMouse = { 0, 0 };

// ---------------------------------------------------------------------------
// Settings (loaded from the registry)
// ---------------------------------------------------------------------------
bool     g_floorShadowEnabled = true;
bool     g_wallShadowEnabled  = true;
bool     g_gridEnabled        = true;
bool     g_soundEnabled       = true;
COLORREF g_bgColor            = RGB(192, 192, 192);
bool     g_ballLightingEnabled = true;
int      g_multiMonitorMode   = 0;
bool     g_exitOnMouseMove    = true;
int      g_frameRateMode      = FR_VSYNC;
int      g_ballSpeedPct       = 100;
int      g_shadowOpacityPct   = 40;
// v2.5
int      g_ballRes            = 0;    // 0=16x8, 1=64x32, 2=128x64
int      g_ballSizePct        = 100;  // 50..150
bool     g_authTilt           = false;
bool     g_squash             = true;
bool     g_aniso              = true;
int      g_ballCount          = 1;    // 1..5
bool     g_randomDir          = true; // random starting direction per ball
int      g_bgType             = 0;    // 0=solid, 1=gradient, 2=starfield
int      g_colorTheme         = 0;    // 0=custom, 1=amiga, 2=mono, 3=ocean
bool     g_backWallGrid       = false;
bool     g_gridAllMonitors    = true; // extend grids across the whole scene width
bool     g_gridPerMonitor     = false;// unified: draw a separate centred grid per monitor
bool     g_reflection         = false;
bool     g_motionTrail        = false;
bool     g_scanlines          = false;
bool     g_showClock          = false;
int      g_msaaSamples        = 0;    // 0,2,4,8

// Derived
float    g_timeScale = BASE_TIME_SCALE;
COLORREF g_gridColor = RGB(77, 153, 255);
COLORREF g_ballColA  = RGB(220, 30, 30);     // checker color A (red)
COLORREF g_ballColB  = RGB(240, 240, 240);   // checker color B (white)
COLORREF g_effBg     = RGB(192, 192, 192);   // effective background base

// Defaults
static const bool DEF_FLOOR_SHADOW = true, DEF_WALL_SHADOW = false, DEF_GRID = true, DEF_SOUND = false;
static const COLORREF DEF_BG_COLOR = RGB(192, 192, 192);
static const bool DEF_BALL_LIGHTING = true, DEF_EXIT_MOUSE = true;
static const int  DEF_MULTIMON = 3, DEF_FRAMERATE = FR_VSYNC, DEF_BALLSPEED = 75, DEF_SHADOWOPACITY = 40;
static const int  DEF_BALLRES = 2, DEF_BALLSIZE = 100, DEF_BALLCOUNT = 4, DEF_BGTYPE = 2, DEF_COLORTHEME = 1, DEF_MSAA = 0;
static const bool DEF_AUTHTILT = false, DEF_SQUASH = false, DEF_ANISO = true, DEF_RANDOMDIR = true;
static const bool DEF_BACKWALLGRID = true, DEF_REFLECTION = true, DEF_MOTIONTRAIL = false, DEF_SCANLINES = true, DEF_SHOWCLOCK = true;
static const bool DEF_GRIDALLMON = true, DEF_GRIDPERMON = true;

// ---------------------------------------------------------------------------
// Ball + per-monitor state
// ---------------------------------------------------------------------------
struct Ball {
    float x = 0, y = 0, z = 0;
    float vx = INIT_VX, vy = REBOUND_VY, vz = 0;
    float spin = 0; int spinDir = 1;
    float deform = 0; int deformAxis = 0;   // 0=floor(Y), 1=wall(X)
    float hx[TRAIL_LEN] = {0}, hy[TRAIL_LEN] = {0}, hz[TRAIL_LEN] = {0};
    int   hcount = 0, hhead = 0;
};

struct MonitorWindow {
    HWND   hWnd = nullptr;
    HDC    hDC  = nullptr;
    HGLRC  hGL  = nullptr;
    GLuint checkerTex = 0;
    GLUquadric* quadric = nullptr;
    GLuint fontBase = 0;
    int    winX = 0, winY = 0;                 // window top-left in virtual-screen coords
    float  wallX = 1.0f, wallZ = 1.0f, floorY = -1.0f, camDist = 2.0f;
    std::vector<Ball> balls;
};

RECT g_primaryRect = { 0, 0, 0, 0 };            // primary monitor rect (virtual-screen coords)
std::vector<RECT> g_monitorRects;               // all monitor rects (virtual-screen coords)

std::vector<MonitorWindow> g_monitorWindows;
std::vector<HWND>          g_blankWindows;

// Global ball set (Single / Replicated modes)
std::vector<Ball> g_balls;

// Starfield (screen-fraction coords)
struct Star { float x, y, speed, size; };
std::vector<Star> g_stars;

LARGE_INTEGER g_freq = {}, g_prev = {}, g_nextFrame = {};

typedef BOOL(WINAPI* PFN_wglSwapIntervalEXT)(int);
static PFN_wglSwapIntervalEXT p_wglSwapIntervalEXT = nullptr;
static bool g_vsyncAvailable = false;

typedef BOOL(WINAPI* PFN_wglChoosePixelFormatARB)(HDC, const int*, const FLOAT*, UINT, int*, UINT*);
static PFN_wglChoosePixelFormatARB p_wglChoosePixelFormatARB = nullptr;
static bool g_wglArbTried = false;
static float g_maxAniso = 1.0f;

static inline int IAbs(int v) { return v < 0 ? -v : v; }
static inline float ClampF(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }

// ---------------------------------------------------------------------------
// Diagnostics
// ---------------------------------------------------------------------------
static void LogDebug(const wchar_t* msg) {
    OutputDebugStringW(L"[BoingBall] "); OutputDebugStringW(msg); OutputDebugStringW(L"\n");
}

// ---------------------------------------------------------------------------
// Registry
// ---------------------------------------------------------------------------
static bool RegReadDword(const wchar_t* name, DWORD& out) {
    const REGSAM views[2] = { KEY_WOW64_64KEY, KEY_WOW64_32KEY };
    for (int i = 0; i < 2; ++i) {
        HKEY hKey;
        if (RegOpenKeyExW(HKEY_CURRENT_USER, kRegPath, 0, KEY_READ | views[i], &hKey) == ERROR_SUCCESS) {
            DWORD val = 0, type = 0, size = sizeof(DWORD);
            LONG r = RegQueryValueExW(hKey, name, nullptr, &type, reinterpret_cast<LPBYTE>(&val), &size);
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
        if (RegCreateKeyExW(HKEY_CURRENT_USER, kRegPath, 0, nullptr, 0, KEY_WRITE | views[i], nullptr, &hKey, &disp) == ERROR_SUCCESS) {
            RegSetValueExW(hKey, name, 0, REG_DWORD, reinterpret_cast<const BYTE*>(&value), sizeof(DWORD));
            RegCloseKey(hKey);
        }
    }
}
static bool     RRBool (const wchar_t* n, bool d)  { DWORD v; return RegReadDword(n, v) ? (v != 0) : d; }
static int      RRInt  (const wchar_t* n, int d)   { DWORD v; return RegReadDword(n, v) ? (int)v : d; }
static COLORREF RRColor(const wchar_t* n, COLORREF d){ DWORD v; return RegReadDword(n, v) ? (COLORREF)v : d; }
static void     RWBool (const wchar_t* n, bool v)  { RegWriteDword(n, v ? 1u : 0u); }
static void     RWInt  (const wchar_t* n, int v)   { RegWriteDword(n, (DWORD)v); }
static void     RWColor(const wchar_t* n, COLORREF v){ RegWriteDword(n, (DWORD)v); }

static void ApplyDerivedSettings() {
    g_ballSpeedPct    = (int)ClampF((float)g_ballSpeedPct, 10, 400);
    g_shadowOpacityPct= (int)ClampF((float)g_shadowOpacityPct, 0, 100);
    g_ballSizePct     = (int)ClampF((float)g_ballSizePct, 25, 300);
    if (g_ballCount < 1) g_ballCount = 1;
    if (g_ballCount > 10) g_ballCount = 10;
    if (g_ballRes < 0 || g_ballRes > 2) g_ballRes = 0;
    if (g_bgType < 0 || g_bgType > 2) g_bgType = 0;
    if (g_colorTheme < 0 || g_colorTheme > 3) g_colorTheme = 0;
    if (g_frameRateMode < FR_VSYNC || g_frameRateMode > FR_120) g_frameRateMode = DEF_FRAMERATE;
    if (!(g_msaaSamples==0||g_msaaSamples==2||g_msaaSamples==4||g_msaaSamples==8)) g_msaaSamples = 0;
    g_timeScale = BASE_TIME_SCALE * (g_ballSpeedPct / 100.0f);

    // Color theme -> grid / checker / background base
    switch (g_colorTheme) {
        case 1: g_gridColor = RGB(220, 0, 220); g_ballColA = RGB(220,30,30); g_ballColB = RGB(240,240,240); g_effBg = RGB(24,8,36);   break; // Amiga
        case 2: g_gridColor = RGB(200,200,200); g_ballColA = RGB(40,40,40);  g_ballColB = RGB(240,240,240); g_effBg = RGB(96,96,96);  break; // Mono
        case 3: g_gridColor = RGB(0,200,220);   g_ballColA = RGB(30,90,220); g_ballColB = RGB(235,240,255); g_effBg = RGB(8,20,48);   break; // Ocean
        default: g_gridColor = RGB(77,153,255);  g_ballColA = RGB(220,30,30); g_ballColB = RGB(240,240,240); g_effBg = g_bgColor;     break; // Custom
    }
}

static void LoadSettingsFromRegistry() {
    g_floorShadowEnabled  = RRBool (L"FloorShadow",      DEF_FLOOR_SHADOW);
    g_wallShadowEnabled   = RRBool (L"WallShadow",       DEF_WALL_SHADOW);
    g_gridEnabled         = RRBool (L"Grid",             DEF_GRID);
    g_soundEnabled        = RRBool (L"Sound",            DEF_SOUND);
    g_bgColor             = RRColor(L"BackgroundColor",  DEF_BG_COLOR);
    g_ballLightingEnabled = RRBool (L"BallLighting",     DEF_BALL_LIGHTING);
    g_multiMonitorMode    = RRInt  (L"MultiMonitorMode", DEF_MULTIMON);
    g_exitOnMouseMove     = RRBool (L"ExitOnMouseMove",  DEF_EXIT_MOUSE);
    g_frameRateMode       = RRInt  (L"FrameRateMode",    DEF_FRAMERATE);
    g_ballSpeedPct        = RRInt  (L"BallSpeedPct",     DEF_BALLSPEED);
    g_shadowOpacityPct    = RRInt  (L"ShadowOpacityPct", DEF_SHADOWOPACITY);
    g_ballRes             = RRInt  (L"BallResolution",   DEF_BALLRES);
    g_ballSizePct         = RRInt  (L"BallSizePct",      DEF_BALLSIZE);
    g_authTilt            = RRBool (L"AuthTilt",         DEF_AUTHTILT);
    g_squash              = RRBool (L"Squash",           DEF_SQUASH);
    g_aniso               = RRBool (L"Anisotropic",      DEF_ANISO);
    g_ballCount           = RRInt  (L"BallCount",        DEF_BALLCOUNT);
    g_randomDir           = RRBool (L"RandomDir",        DEF_RANDOMDIR);
    g_bgType              = RRInt  (L"BackgroundType",   DEF_BGTYPE);
    g_colorTheme          = RRInt  (L"ColorTheme",       DEF_COLORTHEME);
    g_backWallGrid        = RRBool (L"BackWallGrid",     DEF_BACKWALLGRID);
    g_gridAllMonitors     = RRBool (L"GridAllMonitors",  DEF_GRIDALLMON);
    g_gridPerMonitor      = RRBool (L"GridPerMonitor",   DEF_GRIDPERMON);
    g_reflection          = RRBool (L"Reflection",       DEF_REFLECTION);
    g_motionTrail         = RRBool (L"MotionTrail",      DEF_MOTIONTRAIL);
    g_scanlines           = RRBool (L"Scanlines",        DEF_SCANLINES);
    g_showClock           = RRBool (L"ShowClock",        DEF_SHOWCLOCK);
    g_msaaSamples         = RRInt  (L"MsaaSamples",      DEF_MSAA);
    ApplyDerivedSettings();
}

static void QuitSaver() {
    g_running = false;
    if (!g_preview && g_cursorHidden) { ShowCursor(TRUE); g_cursorHidden = false; }
    if (g_hWnd) PostMessage(g_hWnd, WM_CLOSE, 0, 0);
}

// ---------------------------------------------------------------------------
// WGL extension bootstrap (for MSAA pixel-format selection)
// ---------------------------------------------------------------------------
static void BootstrapWGL() {
    if (g_wglArbTried) return;
    g_wglArbTried = true;
    WNDCLASSW wc = {};
    wc.lpfnWndProc = DefWindowProcW;
    wc.hInstance = g_hInst;
    wc.lpszClassName = L"BoingWGLBootstrap";
    if (!RegisterClassW(&wc)) return;
    HWND hw = CreateWindowW(wc.lpszClassName, L"", WS_OVERLAPPED, 0, 0, 1, 1, NULL, NULL, g_hInst, NULL);
    if (hw) {
        HDC hdc = GetDC(hw);
        PIXELFORMATDESCRIPTOR pfd = {};
        pfd.nSize = sizeof(pfd); pfd.nVersion = 1;
        pfd.dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER;
        pfd.iPixelType = PFD_TYPE_RGBA; pfd.cColorBits = 24; pfd.cDepthBits = 24;
        int pf = ChoosePixelFormat(hdc, &pfd);
        if (pf && SetPixelFormat(hdc, pf, &pfd)) {
            HGLRC rc = wglCreateContext(hdc);
            if (rc && wglMakeCurrent(hdc, rc)) {
                p_wglChoosePixelFormatARB = (PFN_wglChoosePixelFormatARB)wglGetProcAddress("wglChoosePixelFormatARB");
                wglMakeCurrent(NULL, NULL);
            }
            if (rc) wglDeleteContext(rc);
        }
        ReleaseDC(hw, hdc);
        DestroyWindow(hw);
    }
    UnregisterClassW(wc.lpszClassName, g_hInst);
}

static bool SetWindowPixelFormat(HDC hdc) {
    if (!hdc) return false;
    int pf = 0;
    if (g_msaaSamples > 0 && p_wglChoosePixelFormatARB) {
        const int ia[] = {
            WGL_DRAW_TO_WINDOW_ARB, 1, WGL_SUPPORT_OPENGL_ARB, 1, WGL_DOUBLE_BUFFER_ARB, 1,
            WGL_PIXEL_TYPE_ARB, WGL_TYPE_RGBA_ARB, WGL_COLOR_BITS_ARB, 24,
            WGL_DEPTH_BITS_ARB, 24, WGL_STENCIL_BITS_ARB, 8,
            WGL_SAMPLE_BUFFERS_ARB, 1, WGL_SAMPLES_ARB, g_msaaSamples, 0
        };
        UINT num = 0; int fmt = 0;
        if (p_wglChoosePixelFormatARB(hdc, ia, nullptr, 1, &fmt, &num) && num > 0) pf = fmt;
    }
    PIXELFORMATDESCRIPTOR pfd = {};
    if (pf == 0) {
        pfd.nSize = sizeof(pfd); pfd.nVersion = 1;
        pfd.dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER;
        pfd.iPixelType = PFD_TYPE_RGBA; pfd.cColorBits = 24; pfd.cDepthBits = 24; pfd.cStencilBits = 8;
        pf = ChoosePixelFormat(hdc, &pfd);
        if (pf == 0) return false;
    } else {
        DescribePixelFormat(hdc, pf, sizeof(pfd), &pfd);
    }
    if (!SetPixelFormat(hdc, pf, &pfd)) return GetPixelFormat(hdc) != 0;
    return true;
}

// ---------------------------------------------------------------------------
// Texture / GL setup
// ---------------------------------------------------------------------------
static GLuint MakeCheckerTexture() {
    const int TEX = 256;
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    std::vector<unsigned char> data((size_t)TEX * TEX * 3);
    unsigned char ar = GetRValue(g_ballColA), ag = GetGValue(g_ballColA), ab = GetBValue(g_ballColA);
    unsigned char br = GetRValue(g_ballColB), bg = GetGValue(g_ballColB), bb = GetBValue(g_ballColB);
    for (int y = 0; y < TEX; ++y)
        for (int x = 0; x < TEX; ++x) {
            int cx = x / (TEX / 16), cy = y / (TEX / 8);
            bool a = ((cx + cy) % 2) == 0;
            int i = (y * TEX + x) * 3;
            data[i] = a ? ar : br; data[i+1] = a ? ag : bg; data[i+2] = a ? ab : bb;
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
    if (g_aniso && g_maxAniso > 1.0f)
        glTexParameterf(GL_TEXTURE_2D, GL_TEXTURE_MAX_ANISOTROPY_EXT, g_maxAniso);
    return tex;
}

static void ApplyViewportAndProjection(MonitorWindow& mw, int w, int h) {
    if (w <= 0) w = 1;
    if (h <= 0) h = 1;
    glViewport(0, 0, w, h);
    glMatrixMode(GL_PROJECTION); glLoadIdentity();
    float aspect = (float)w / (float)h;
    float fovY = (g_multiMonitorMode == 3) ? UNIFIED_FOV_Y : DEFAULT_FOV_Y;
    gluPerspective(fovY, aspect, 0.1, 100.0);
    float halfHeight = VISIBLE_HALF_H;
    mw.camDist = halfHeight / tanf((fovY * (PI_F / 180.0f)) / 2.0f);
    float halfWidth = halfHeight * aspect;
    // Depth is bounded by the grid box (z in [-1,1]) so balls never slip behind
    // the back wall grid; width still spans the full (possibly unified) view.
    mw.wallX = halfWidth; mw.wallZ = 1.0f; mw.floorY = -halfHeight;
}

static void ApplySwapInterval() {
    if (!p_wglSwapIntervalEXT) {
        p_wglSwapIntervalEXT = (PFN_wglSwapIntervalEXT)wglGetProcAddress("wglSwapIntervalEXT");
        g_vsyncAvailable = (p_wglSwapIntervalEXT != nullptr);
    }
    if (p_wglSwapIntervalEXT) p_wglSwapIntervalEXT(g_frameRateMode == FR_VSYNC ? 1 : 0);
}

static void SetupGL(MonitorWindow& mw, int w, int h) {
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_TEXTURE_2D);
    glEnable(GL_LIGHTING);
    glEnable(GL_LIGHT0);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    if (g_msaaSamples > 0) glEnable(GL_MULTISAMPLE);

    if (g_aniso && g_maxAniso <= 1.0f) {
        const char* ext = (const char*)glGetString(GL_EXTENSIONS);
        if (ext && strstr(ext, "GL_EXT_texture_filter_anisotropic"))
            glGetFloatv(GL_MAX_TEXTURE_MAX_ANISOTROPY_EXT, &g_maxAniso);
    }

    GLfloat lightDir[] = { -0.5f, 0.8f, 0.6f, 0.0f };
    glLightfv(GL_LIGHT0, GL_POSITION, lightDir);
    GLfloat globalAmbient[] = { 0.3f, 0.3f, 0.3f, 1.0f };
    glLightModelfv(GL_LIGHT_MODEL_AMBIENT, globalAmbient);
    GLfloat ambient[] = { 0.4f, 0.4f, 0.4f, 1.0f };
    glLightfv(GL_LIGHT0, GL_AMBIENT, ambient);

    mw.checkerTex = MakeCheckerTexture();
    mw.quadric = gluNewQuadric();
    gluQuadricTexture(mw.quadric, GL_TRUE);
    gluQuadricNormals(mw.quadric, GLU_SMOOTH);

    // Digital-clock font (bitmap display lists, per context)
    HFONT hFont = CreateFontW(-20, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY,
        FF_DONTCARE | DEFAULT_PITCH, L"Consolas");
    HGDIOBJ oldFont = SelectObject(mw.hDC, hFont);
    mw.fontBase = glGenLists(256);
    wglUseFontBitmapsW(mw.hDC, 0, 256, mw.fontBase);
    SelectObject(mw.hDC, oldFont);
    if (hFont) DeleteObject(hFont);

    ApplyViewportAndProjection(mw, w, h);
    ApplySwapInterval();
}

static bool InitGLWindow(MonitorWindow& mw, HWND hWnd, int w, int h) {
    mw.hWnd = hWnd;
    mw.hDC = GetDC(hWnd);
    if (!mw.hDC || !SetWindowPixelFormat(mw.hDC)) {
        if (mw.hDC) ReleaseDC(hWnd, mw.hDC);
        mw.hDC = nullptr; return false;
    }
    mw.hGL = wglCreateContext(mw.hDC);
    if (!mw.hGL || !wglMakeCurrent(mw.hDC, mw.hGL)) {
        if (mw.hGL) wglDeleteContext(mw.hGL);
        ReleaseDC(hWnd, mw.hDC);
        mw.hGL = nullptr; mw.hDC = nullptr; return false;
    }
    SetupGL(mw, w, h);
    return true;
}

// ---------------------------------------------------------------------------
// Ball seeding
// ---------------------------------------------------------------------------
static inline float Rand01() { return (float)rand() / (float)RAND_MAX; }

static void SeedBalls(std::vector<Ball>& balls, float floorY, bool centered) {
    balls.clear();
    float r = BALL_RADIUS * (g_ballSizePct / 100.0f);
    for (int i = 0; i < g_ballCount; ++i) {
        Ball b;
        float off = (float)i;
        if (g_randomDir) {
            b.x  = Rand01() * 1.4f - 0.7f;
            b.y  = (floorY + r) + Rand01() * fabsf(floorY) * (centered ? 0.9f : 0.4f);
            b.z  = (Rand01() - 0.5f) * 0.6f;
            b.vx = ((rand() & 1) ? 1.0f : -1.0f) * INIT_VX * (0.7f + 0.7f * Rand01());
            b.vz = (Rand01() - 0.5f) * 0.5f;
            b.vy = centered ? 0.0f : REBOUND_VY;
            b.spinDir = (rand() & 1) ? 1 : -1;
        } else {
            if (centered) {
                b.x = -0.3f + 0.25f * off;
                b.y = (floorY + r) + fabsf(floorY) * (0.5f + 0.12f * off);
                b.vy = 0.0f;
            } else {
                b.x = -0.5f + 0.3f * off;
                b.y = floorY + r;
                b.vy = REBOUND_VY;
            }
            b.z = 0.0f;
            b.vx = INIT_VX * (1.0f + 0.15f * off);
            b.spinDir = (i % 2 == 0) ? 1 : -1;
        }
        balls.push_back(b);
    }
}

static void InitStars() {
    g_stars.clear();
    unsigned int seed = 0x1234abcdu;
    for (int i = 0; i < STAR_COUNT; ++i) {
        seed = seed * 1103515245u + 12345u; float rx = ((seed >> 16) & 0x7fff) / 32767.0f;
        seed = seed * 1103515245u + 12345u; float ry = ((seed >> 16) & 0x7fff) / 32767.0f;
        seed = seed * 1103515245u + 12345u; float rs = ((seed >> 16) & 0x7fff) / 32767.0f;
        Star s; s.x = rx; s.y = ry; s.speed = 0.02f + 0.08f * rs; s.size = 1.0f + 2.0f * rs;
        g_stars.push_back(s);
    }
}

// ---------------------------------------------------------------------------
// Timing
// ---------------------------------------------------------------------------
static void InitTimer() { QueryPerformanceFrequency(&g_freq); QueryPerformanceCounter(&g_prev); g_nextFrame.QuadPart = 0; }
static float ComputeDeltaTime() {
    LARGE_INTEGER now; QueryPerformanceCounter(&now);
    float dt = (float)(now.QuadPart - g_prev.QuadPart) / (float)g_freq.QuadPart;
    g_prev = now; if (dt > 0.05f) dt = 0.05f; return dt;
}
static void LimitFrameRate(int fps) {
    if (fps <= 0 || g_freq.QuadPart == 0) return;
    LONGLONG period = g_freq.QuadPart / fps;
    LARGE_INTEGER now; QueryPerformanceCounter(&now);
    if (g_nextFrame.QuadPart == 0) g_nextFrame.QuadPart = now.QuadPart + period;
    LONGLONG remaining = g_nextFrame.QuadPart - now.QuadPart;
    if (remaining > 0) {
        double ms = (double)remaining * 1000.0 / (double)g_freq.QuadPart;
        if (ms > 2.0) Sleep((DWORD)(ms - 1.0));
        do { QueryPerformanceCounter(&now); } while (now.QuadPart < g_nextFrame.QuadPart);
    }
    g_nextFrame.QuadPart += period;
    QueryPerformanceCounter(&now);
    if (g_nextFrame.QuadPart < now.QuadPart) g_nextFrame.QuadPart = now.QuadPart + period;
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

static void UpdateBall(Ball& b, float dt, float wallX, float wallZ, float floorY, float r) {
    b.spin += b.spinDir * SPIN_SPEED * dt;
    if (b.spin > 360.0f) b.spin -= 360.0f;
    if (b.spin < 0.0f)   b.spin += 360.0f;
    b.vy += GRAVITY * dt;
    b.x += b.vx * dt; b.y += b.vy * dt; b.z += b.vz * dt;
    if (b.y < floorY + r) { b.y = floorY + r; b.vy = REBOUND_VY; b.deform = IMPACT_DEFORM; b.deformAxis = 0; PlayBoing(BOINGF); }
    if (b.x > wallX - r)  { b.x = wallX - r; b.vx = -fabsf(b.vx); b.spinDir *= -1; b.deform = IMPACT_DEFORM; b.deformAxis = 1; PlayBoing(BOINGW); }
    else if (b.x < -wallX + r) { b.x = -wallX + r; b.vx = +fabsf(b.vx); b.spinDir *= -1; b.deform = IMPACT_DEFORM; b.deformAxis = 1; PlayBoing(BOINGW); }
    if (b.z > wallZ - r)  { b.z = wallZ - r; b.vz = -fabsf(b.vz); }
    else if (b.z < -wallZ + r) { b.z = -wallZ + r; b.vz = +fabsf(b.vz); }
    if (b.deform > 0.0f) { b.deform *= 0.82f; if (b.deform < 0.01f) b.deform = 0.0f; }
    if (g_motionTrail) {
        b.hx[b.hhead] = b.x; b.hy[b.hhead] = b.y; b.hz[b.hhead] = b.z;
        b.hhead = (b.hhead + 1) % TRAIL_LEN;
        if (b.hcount < TRAIL_LEN) b.hcount++;
    }
}

// Separate overlapping balls and exchange their velocity along the contact normal
// (equal-mass elastic response). Without this, two balls crossing paths visually
// merge/pass through each other.
static void ResolveBallCollisions(std::vector<Ball>& balls, float r) {
    const float minDist = 2.0f * r;
    const float minDist2 = minDist * minDist;
    for (size_t i = 0; i < balls.size(); ++i) {
        for (size_t j = i + 1; j < balls.size(); ++j) {
            Ball& a = balls[i]; Ball& b = balls[j];
            float dx = b.x - a.x, dy = b.y - a.y, dz = b.z - a.z;
            float d2 = dx * dx + dy * dy + dz * dz;
            if (d2 <= 0.0f || d2 >= minDist2) continue;
            float d = sqrtf(d2);
            float nx = dx / d, ny = dy / d, nz = dz / d;
            // push the two apart so they no longer overlap
            float pen = (minDist - d) * 0.5f;
            a.x -= nx * pen; a.y -= ny * pen; a.z -= nz * pen;
            b.x += nx * pen; b.y += ny * pen; b.z += nz * pen;
            // exchange the velocity component along the normal if approaching
            float vrel = (a.vx - b.vx) * nx + (a.vy - b.vy) * ny + (a.vz - b.vz) * nz;
            if (vrel > 0.0f) {
                a.vx -= vrel * nx; a.vy -= vrel * ny; a.vz -= vrel * nz;
                b.vx += vrel * nx; b.vy += vrel * ny; b.vz += vrel * nz;
                float df = IMPACT_DEFORM * 0.6f;
                int axis = (fabsf(nx) > fabsf(ny)) ? 1 : 0;
                a.deform = df; a.deformAxis = axis;
                b.deform = df; b.deformAxis = axis;
            }
        }
    }
}

// ---------------------------------------------------------------------------
// Rendering helpers
// ---------------------------------------------------------------------------
static void DrawSphereGeom(MonitorWindow& mw, float r) {
    int slices = (g_ballRes == 0) ? 16 : (g_ballRes == 1) ? 64 : 128;
    int stacks = (g_ballRes == 0) ? 8  : (g_ballRes == 1) ? 32 : 64;
    gluSphere(mw.quadric, r, slices, stacks);
}

static void BeginOverlay(int w, int h) {
    glMatrixMode(GL_PROJECTION); glPushMatrix(); glLoadIdentity();
    glOrtho(0, w, h, 0, -1, 1);                 // y down
    glMatrixMode(GL_MODELVIEW); glPushMatrix(); glLoadIdentity();
    glDisable(GL_DEPTH_TEST); glDepthMask(GL_FALSE);   // never write depth from overlays
    glDisable(GL_LIGHTING); glDisable(GL_TEXTURE_2D);
}
static void EndOverlay() {
    glMatrixMode(GL_PROJECTION); glPopMatrix();
    glMatrixMode(GL_MODELVIEW); glPopMatrix();
    glEnable(GL_DEPTH_TEST); glDepthMask(GL_TRUE);
    glEnable(GL_LIGHTING); glEnable(GL_TEXTURE_2D);
}

static void DrawBackground(MonitorWindow& mw, int w, int h) {
    float r = GetRValue(g_effBg) / 255.0f, g = GetGValue(g_effBg) / 255.0f, b = GetBValue(g_effBg) / 255.0f;
    glClearColor(r, g, b, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);
    if (g_bgType == 1) { // vertical gradient
        BeginOverlay(w, h);
        glBegin(GL_QUADS);
        glColor3f(r * 0.35f, g * 0.35f, b * 0.45f); glVertex2i(0, 0); glVertex2i(w, 0);
        glColor3f(r, g, b);                         glVertex2i(w, h); glVertex2i(0, h);
        glEnd();
        EndOverlay();
    } else if (g_bgType == 2) { // starfield
        BeginOverlay(w, h);
        glPointSize(2.0f);
        glBegin(GL_POINTS);
        for (size_t i = 0; i < g_stars.size(); ++i) {
            float c = 0.5f + 0.5f * g_stars[i].size / 3.0f;
            glColor3f(c, c, c);
            glVertex2f(g_stars[i].x * w, g_stars[i].y * h);
        }
        glEnd();
        EndOverlay();
    }
}

static void UpdateStars(float dt) {
    if (g_bgType != 2) return;
    for (size_t i = 0; i < g_stars.size(); ++i) {
        g_stars[i].y += g_stars[i].speed * dt;
        if (g_stars[i].y > 1.0f) g_stars[i].y -= 1.0f;
    }
}

// One grid "box": a floor grid (x in [cx-halfW, cx+halfW], z in [-1,1]) and,
// optionally, a back-wall grid, with `cellStep` horizontal spacing.
static void DrawGridBox(MonitorWindow& mw, float cx, float halfW, float cellStep) {
    if (cellStep < 0.02f) cellStep = 0.02f;
    glBegin(GL_LINES);
    for (float x = cx - halfW; x <= cx + halfW + 0.001f; x += cellStep) {
        glVertex3f(x, mw.floorY, -1.0f); glVertex3f(x, mw.floorY, 1.0f);
    }
    for (float z = -1.0f; z <= 1.0001f; z += 0.2f) {
        glVertex3f(cx - halfW, mw.floorY, z); glVertex3f(cx + halfW, mw.floorY, z);
    }
    glEnd();
    if (g_backWallGrid) {
        glBegin(GL_LINES);
        for (float x = cx - halfW; x <= cx + halfW + 0.001f; x += cellStep) {
            glVertex3f(x, mw.floorY, -1.0f); glVertex3f(x, mw.floorY + 2.0f, -1.0f);
        }
        for (float y = mw.floorY; y <= mw.floorY + 2.0f + 0.0001f; y += 0.2f) {
            glVertex3f(cx - halfW, y, -1.0f); glVertex3f(cx + halfW, y, -1.0f);
        }
        glEnd();
    }
}

static void DrawGrid(MonitorWindow& mw) {
    glDisable(GL_LIGHTING); glDisable(GL_TEXTURE_2D);
    glColor3f(GetRValue(g_gridColor)/255.0f, GetGValue(g_gridColor)/255.0f, GetBValue(g_gridColor)/255.0f);
    glLineWidth(2.0f);
    bool unified = (g_multiMonitorMode == 3) && !g_preview;
    if (g_gridPerMonitor && unified && g_monitorRects.size() > 1) {
        // Replicate a centred grid in each monitor's slice of the unified window,
        // so every screen looks like the primary instead of one stretched grid.
        RECT cr; GetClientRect(mw.hWnd, &cr);
        float wpx = (float)(cr.right - cr.left); if (wpx < 1.0f) wpx = 1.0f;
        for (size_t i = 0; i < g_monitorRects.size(); ++i) {
            const RECT& m = g_monitorRects[i];
            float wx0 = -mw.wallX + ((float)(m.left  - mw.winX) / wpx) * 2.0f * mw.wallX;
            float wx1 = -mw.wallX + ((float)(m.right - mw.winX) / wpx) * 2.0f * mw.wallX;
            float cx = (wx0 + wx1) * 0.5f;
            float halfW = (wx1 - wx0) * 0.5f * 0.8f;   // fill ~80% of each monitor
            if (halfW < 0.05f) continue;
            DrawGridBox(mw, cx, halfW, (2.0f * halfW) / 10.0f);
        }
    } else {
        float ext = g_gridAllMonitors ? mw.wallX : 1.0f;
        DrawGridBox(mw, 0.0f, ext, 0.2f);
    }
    glEnable(GL_TEXTURE_2D); glEnable(GL_LIGHTING);
}

static void OrientBall(const Ball& b) {
    glRotatef(90.0f, 1, 0, 0);
    glRotatef(g_authTilt ? -20.0f : -15.0f, 0, 1, 0);
    glRotatef(b.spin, 0, 0, 1);
}

static void DrawOneBall(MonitorWindow& mw, Ball& b, float r) {
    // motion-trail ghosts
    if (g_motionTrail && b.hcount > 0) {
        glDisable(GL_LIGHTING);
        for (int i = 0; i < b.hcount; ++i) {
            int idx = (b.hhead - 1 - i + TRAIL_LEN * 2) % TRAIL_LEN;
            float a = 0.22f * (1.0f - (float)i / (float)b.hcount);
            glColor4f(1.0f, 1.0f, 1.0f, a);
            glPushMatrix();
            glTranslatef(b.hx[idx], b.hy[idx], b.hz[idx]);
            glRotatef(90.0f, 1, 0, 0);
            DrawSphereGeom(mw, r);
            glPopMatrix();
        }
        glEnable(GL_LIGHTING);
    }
    // the ball
    glColor4f(1, 1, 1, 1);
    glPushMatrix();
    glTranslatef(b.x, b.y, b.z);
    if (g_squash && b.deform > 0.0f) {
        float d = b.deform;
        if (b.deformAxis == 0) glScalef(1.0f + d * 0.5f, 1.0f - d, 1.0f + d * 0.5f);
        else                   glScalef(1.0f - d, 1.0f + d * 0.5f, 1.0f + d * 0.5f);
    }
    OrientBall(b);
    if (!g_ballLightingEnabled) { glDisable(GL_LIGHTING); glColor3f(1, 1, 1); }
    DrawSphereGeom(mw, r);
    if (!g_ballLightingEnabled) glEnable(GL_LIGHTING);
    glPopMatrix();
}

static void DrawShadows(MonitorWindow& mw, Ball& b, float r) {
    float a = g_shadowOpacityPct / 100.0f;
    if (g_floorShadowEnabled) {
        glDisable(GL_LIGHTING);
        glColor4f(0, 0, 0, a);
        glPushMatrix();
        glTranslatef(b.x, mw.floorY + 0.001f, b.z);
        glScalef(1.0f, 0.1f, 1.0f);
        DrawSphereGeom(mw, r);
        glPopMatrix();
        glEnable(GL_LIGHTING);
    }
    if (g_wallShadowEnabled) {
        glDisable(GL_LIGHTING);
        glColor4f(0, 0, 0, a * 0.75f);
        glPushMatrix();
        glTranslatef(b.x, b.y, -1.0f);
        glScalef(1.0f, 1.0f, 0.1f);
        DrawSphereGeom(mw, r);
        glPopMatrix();
        glEnable(GL_LIGHTING);
    }
}

static void DrawReflection(MonitorWindow& mw, std::vector<Ball>& balls, float r) {
    if (!g_reflection) return;
    // mirror across the floor plane y = floorY, clipped to below the floor
    double plane[4] = { 0.0, -1.0, 0.0, (double)mw.floorY };   // keep y <= floorY
    glEnable(GL_CLIP_PLANE0);
    glClipPlane(GL_CLIP_PLANE0, plane);
    glPushMatrix();
    glTranslatef(0.0f, mw.floorY, 0.0f);
    glScalef(1.0f, -1.0f, 1.0f);
    glTranslatef(0.0f, -mw.floorY, 0.0f);
    glFrontFace(GL_CW);                         // flipped winding after mirror
    for (size_t i = 0; i < balls.size(); ++i) {
        Ball& b = balls[i];
        glColor4f(1, 1, 1, 0.33f);
        glPushMatrix();
        glTranslatef(b.x, b.y, b.z);
        OrientBall(b);
        DrawSphereGeom(mw, r);
        glPopMatrix();
    }
    glFrontFace(GL_CCW);
    glPopMatrix();
    glDisable(GL_CLIP_PLANE0);
    glColor4f(1, 1, 1, 1);
}

static void DrawScanlines(int w, int h) {
    if (!g_scanlines) return;
    BeginOverlay(w, h);
    glColor4f(0, 0, 0, 0.28f);
    glLineWidth(1.0f);
    glBegin(GL_LINES);
    for (int y = 0; y < h; y += 3) { glVertex2i(0, y); glVertex2i(w, y); }
    glEnd();
    EndOverlay();
}

static void DrawClock(MonitorWindow& mw, int w, int h) {
    if (!g_showClock || mw.fontBase == 0) return;
    // Anchor to the top-right of the PRIMARY monitor, expressed in this window's
    // client coords. Draw only on the window that actually covers that corner,
    // so with several monitors the clock stays on the primary screen.
    int px, py;
    if (g_preview) { px = w; py = 0; }
    else {
        px = g_primaryRect.right - mw.winX;
        py = g_primaryRect.top   - mw.winY;
        if (px < 20 || px > w || py < 0 || py > h - 10) return;
    }
    SYSTEMTIME st; GetLocalTime(&st);
    wchar_t buf[16];
    swprintf(buf, _countof(buf), L"%02d:%02d", st.wHour, st.wMinute);
    int cx = px - 90; if (cx < 6) cx = 6;
    int cy = py + 36;
    BeginOverlay(w, h);
    glColor4f(1.0f, 1.0f, 1.0f, 0.85f);
    glRasterPos2i(cx, cy);
    glListBase(mw.fontBase);
    glCallLists((GLsizei)wcslen(buf), GL_UNSIGNED_SHORT, buf);
    EndOverlay();
}

static void RenderFrameMonitor(MonitorWindow& mw, std::vector<Ball>& balls, float dt, bool advance) {
    if (!wglMakeCurrent(mw.hDC, mw.hGL)) return;

    if (mw.checkerTex == 0 || !glIsTexture(mw.checkerTex)) {
        if (mw.checkerTex) glDeleteTextures(1, &mw.checkerTex);
        mw.checkerTex = MakeCheckerTexture();
    }
    if (mw.quadric == nullptr) {
        mw.quadric = gluNewQuadric();
        gluQuadricTexture(mw.quadric, GL_TRUE);
        gluQuadricNormals(mw.quadric, GLU_SMOOTH);
    }

    RECT rc; GetClientRect(mw.hWnd, &rc);
    int w = rc.right - rc.left, h = rc.bottom - rc.top;
    ApplyViewportAndProjection(mw, w, h);

    float r = BALL_RADIUS * (g_ballSizePct / 100.0f);
    if (advance) {
        for (size_t i = 0; i < balls.size(); ++i) UpdateBall(balls[i], dt * g_timeScale, mw.wallX, mw.wallZ, mw.floorY, r);
        ResolveBallCollisions(balls, r);
    }

    DrawBackground(mw, w, h);

    glMatrixMode(GL_MODELVIEW); glLoadIdentity();
    glTranslatef(0, 0, -mw.camDist);

    if (g_gridEnabled) DrawGrid(mw);

    glBindTexture(GL_TEXTURE_2D, mw.checkerTex);
    DrawReflection(mw, balls, r);

    for (size_t i = 0; i < balls.size(); ++i) DrawShadows(mw, balls[i], r);
    glBindTexture(GL_TEXTURE_2D, mw.checkerTex);
    for (size_t i = 0; i < balls.size(); ++i) DrawOneBall(mw, balls[i], r);

    DrawScanlines(w, h);
    DrawClock(mw, w, h);

    if (!SwapBuffers(mw.hDC)) {
        if (g_preview) return;
        g_deviceLost = true; g_rebuildNeeded = true;
        LogDebug(L"SwapBuffers failed - scheduling rebuild");
        return;
    }
}

// ---------------------------------------------------------------------------
// Config dialog
// ---------------------------------------------------------------------------
static const int kSpeedVals[]  = { 50, 75, 100, 125, 150, 200 };
static const int kSizeVals[]   = { 50, 75, 100, 125, 150 };
static const int kCountVals[]  = { 1, 2, 3, 4, 5, 6, 7, 8, 9, 10 };
static const int kShadowVals[] = { 20, 40, 60, 80 };
static const int kMsaaVals[]   = { 0, 2, 4, 8 };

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
static int GetSel(HWND hDlg, int id, int fallback) {
    int s = (int)SendDlgItemMessage(hDlg, id, CB_GETCURSEL, 0, 0);
    return (s == CB_ERR) ? fallback : s;
}

static void DlgLoadControls(HWND hDlg) {
    static const wchar_t* resItems[]  = { L"Classic 16x8", L"Smooth 64x32", L"High 128x64" };
    static const wchar_t* sizeItems[] = { L"50%", L"75%", L"100%", L"125%", L"150%" };
    static const wchar_t* cntItems[]  = { L"1", L"2", L"3", L"4", L"5", L"6", L"7", L"8", L"9", L"10" };
    static const wchar_t* bgItems[]   = { L"Solid color", L"Gradient", L"Starfield" };
    static const wchar_t* themeItems[]= { L"Custom", L"Classic Amiga", L"Mono", L"Ocean" };
    static const wchar_t* frItems[]   = { L"VSync", L"Unlimited", L"30 FPS", L"60 FPS", L"120 FPS" };
    static const wchar_t* msaaItems[] = { L"Off", L"2x", L"4x", L"8x" };
    static const wchar_t* spItems[]   = { L"50%", L"75%", L"100%", L"125%", L"150%", L"200%" };
    static const wchar_t* shItems[]   = { L"20%", L"40%", L"60%", L"80%" };

    CheckDlgButton(hDlg, IDC_FLOORSHADOW,  g_floorShadowEnabled  ? BST_CHECKED : BST_UNCHECKED);
    CheckDlgButton(hDlg, IDC_WALLSHADOW,   g_wallShadowEnabled   ? BST_CHECKED : BST_UNCHECKED);
    CheckDlgButton(hDlg, IDC_GRID,         g_gridEnabled         ? BST_CHECKED : BST_UNCHECKED);
    CheckDlgButton(hDlg, IDC_SOUND,        g_soundEnabled        ? BST_CHECKED : BST_UNCHECKED);
    CheckDlgButton(hDlg, IDC_BALLLIGHTING, g_ballLightingEnabled ? BST_CHECKED : BST_UNCHECKED);
    CheckDlgButton(hDlg, IDC_EXITMOUSE,    g_exitOnMouseMove     ? BST_CHECKED : BST_UNCHECKED);
    CheckDlgButton(hDlg, IDC_AUTHTILT,     g_authTilt            ? BST_CHECKED : BST_UNCHECKED);
    CheckDlgButton(hDlg, IDC_SQUASH,       g_squash              ? BST_CHECKED : BST_UNCHECKED);
    CheckDlgButton(hDlg, IDC_ANISO,        g_aniso               ? BST_CHECKED : BST_UNCHECKED);
    CheckDlgButton(hDlg, IDC_RANDOMDIR,    g_randomDir           ? BST_CHECKED : BST_UNCHECKED);
    CheckDlgButton(hDlg, IDC_BACKWALLGRID, g_backWallGrid        ? BST_CHECKED : BST_UNCHECKED);
    CheckDlgButton(hDlg, IDC_REFLECTION,   g_reflection          ? BST_CHECKED : BST_UNCHECKED);
    CheckDlgButton(hDlg, IDC_MOTIONTRAIL,  g_motionTrail         ? BST_CHECKED : BST_UNCHECKED);
    CheckDlgButton(hDlg, IDC_SCANLINES,    g_scanlines           ? BST_CHECKED : BST_UNCHECKED);
    CheckDlgButton(hDlg, IDC_SHOWCLOCK,    g_showClock           ? BST_CHECKED : BST_UNCHECKED);
    CheckDlgButton(hDlg, IDC_GRIDALL,      g_gridAllMonitors     ? BST_CHECKED : BST_UNCHECKED);
    CheckDlgButton(hDlg, IDC_GRIDPERMON,   g_gridPerMonitor      ? BST_CHECKED : BST_UNCHECKED);

    CheckDlgButton(hDlg, IDC_MONITOR_SINGLE,     BST_UNCHECKED);
    CheckDlgButton(hDlg, IDC_MONITOR_EXTENDED,   BST_UNCHECKED);
    CheckDlgButton(hDlg, IDC_MONITOR_REPLICATED, BST_UNCHECKED);
    CheckDlgButton(hDlg, IDC_MONITOR_UNIFIED,    BST_UNCHECKED);
    int mId = (g_multiMonitorMode == 1) ? IDC_MONITOR_EXTENDED :
              (g_multiMonitorMode == 2) ? IDC_MONITOR_REPLICATED :
              (g_multiMonitorMode == 3) ? IDC_MONITOR_UNIFIED : IDC_MONITOR_SINGLE;
    CheckDlgButton(hDlg, mId, BST_CHECKED);

    FillCombo(hDlg, IDC_BALLRES,   resItems,  _countof(resItems),  g_ballRes);
    FillCombo(hDlg, IDC_BALLSIZE,  sizeItems, _countof(sizeItems), NearestIndex(kSizeVals, _countof(kSizeVals), g_ballSizePct));
    FillCombo(hDlg, IDC_BALLCOUNT, cntItems,  _countof(cntItems),  NearestIndex(kCountVals, _countof(kCountVals), g_ballCount));
    FillCombo(hDlg, IDC_BGTYPE,    bgItems,   _countof(bgItems),   g_bgType);
    FillCombo(hDlg, IDC_COLORTHEME,themeItems,_countof(themeItems),g_colorTheme);
    FillCombo(hDlg, IDC_FRAMERATE, frItems,   _countof(frItems),   g_frameRateMode);
    FillCombo(hDlg, IDC_MSAA,      msaaItems, _countof(msaaItems), NearestIndex(kMsaaVals, _countof(kMsaaVals), g_msaaSamples));
    FillCombo(hDlg, IDC_BALLSPEED, spItems,   _countof(spItems),   NearestIndex(kSpeedVals, _countof(kSpeedVals), g_ballSpeedPct));
    FillCombo(hDlg, IDC_SHADOWOPACITY, shItems, _countof(shItems), NearestIndex(kShadowVals, _countof(kShadowVals), g_shadowOpacityPct));
}

static void AddTip(HWND hTip, HWND hDlg, int id, const wchar_t* text) {
    HWND ctrl = GetDlgItem(hDlg, id);
    if (!ctrl) return;
    TOOLINFOW ti; memset(&ti, 0, sizeof(ti));
    ti.cbSize = sizeof(ti);
    ti.uFlags = TTF_IDISHWND | TTF_SUBCLASS;
    ti.hwnd = hDlg;
    ti.uId = (UINT_PTR)ctrl;
    ti.lpszText = (LPWSTR)text;
    SendMessageW(hTip, TTM_ADDTOOLW, 0, (LPARAM)&ti);
}

static void SetupTooltips(HWND hDlg) {
    HWND hTip = CreateWindowExW(0, TOOLTIPS_CLASSW, NULL,
        WS_POPUP | TTS_NOPREFIX | TTS_ALWAYSTIP, 0, 0, 0, 0, hDlg, NULL, g_hInst, NULL);
    if (!hTip) return;
    SendMessageW(hTip, TTM_SETMAXTIPWIDTH, 0, 330);         // enable multi-line wrapping
    SendMessageW(hTip, TTM_SETDELAYTIME, TTDT_AUTOPOP, (LPARAM)20000);
    struct Tip { int id; const wchar_t* text; };
    static const Tip tips[] = {
        // Ball
        { IDC_BALLRES,     L"Sphere detail. Higher looks smoother but costs a little more GPU time." },
        { IDC_BALLSIZE,    L"Diameter of the ball(s) relative to the default size." },
        { IDC_BALLCOUNT,   L"How many balls bounce at the same time." },
        { IDC_BALLLIGHTING,L"Shade the ball with a light source. Off gives a flat, retro look." },
        { IDC_AUTHTILT,    L"Lean the ball 20 degrees like the original 1984 Amiga demo (otherwise 15)." },
        { IDC_SQUASH,      L"Briefly squash the ball on impact and let it spring back (squash & stretch)." },
        { IDC_ANISO,       L"Sharper checker texture at shallow viewing angles (anisotropic filtering)." },
        { IDC_RANDOMDIR,   L"Give each ball a random starting direction and spin (otherwise they start uniformly)." },
        // Background
        { IDC_BGTYPE,      L"Background style: a solid color, a vertical gradient, or a moving starfield." },
        { IDC_COLORTHEME,  L"Preset colors for ball, grid and background. 'Custom' uses your background color." },
        { IDC_BGCOLOR,     L"Pick the background color (used by the 'Solid color' background and the 'Custom' theme)." },
        { IDC_BACKWALLGRID,L"Draw a grid on the back wall in addition to the floor grid." },
        // Effects
        { IDC_FLOORSHADOW, L"Cast a flattened shadow of the ball onto the floor." },
        { IDC_WALLSHADOW,  L"Cast a shadow of the ball onto the back wall." },
        { IDC_GRID,        L"Show the grid on the floor." },
        { IDC_GRIDALL,     L"Stretch the floor and back-wall grid across the full width of all monitors (otherwise only the centre)." },
        { IDC_GRIDPERMON,  L"Unified mode: draw a separate centred grid on every monitor so each screen looks like the primary, instead of one stretched grid. Overrides the option above." },
        { IDC_REFLECTION,  L"Show a faint mirrored reflection of the ball below the floor." },
        { IDC_MOTIONTRAIL, L"Leave a short, fading trail behind each ball." },
        { IDC_SCANLINES,   L"Overlay horizontal CRT-style scanlines for a retro look." },
        { IDC_SHOWCLOCK,   L"Show a digital clock in the top-right corner." },
        { IDC_SOUND,       L"Play the 'boing' sound on every bounce." },
        { IDC_EXITMOUSE,   L"Exit the screensaver on mouse movement, not only on clicks or keys." },
        { IDC_SHADOWOPACITY,L"How dark the shadows and reflection appear." },
        // Multi-monitor
        { IDC_MONITOR_SINGLE,    L"Run on the primary monitor only; the other monitors are blacked out." },
        { IDC_MONITOR_EXTENDED,  L"Every monitor shows its own independent ball." },
        { IDC_MONITOR_REPLICATED,L"All monitors show the same ball, in sync." },
        { IDC_MONITOR_UNIFIED,   L"One scene that spans across all monitors." },
        // Performance
        { IDC_FRAMERATE,   L"VSync matches your display; or cap at 30/60/120; or run unlimited (benchmark)." },
        { IDC_MSAA,        L"Edge anti-aliasing. Depends on your GPU and takes effect the next time the saver starts." },
        { IDC_BALLSPEED,   L"Overall animation speed." },
        { IDC_RESTORE,     L"Reset every setting to its default value." },
        { IDC_TEST,        L"Preview the screensaver full-screen with the current settings. Move the mouse to return." },
    };
    for (size_t i = 0; i < _countof(tips); ++i) AddTip(hTip, hDlg, tips[i].id, tips[i].text);
}

// Read the dialog's controls into the globals and persist them to the registry.
static void CommitDialog(HWND hDlg) {
    g_floorShadowEnabled  = IsDlgButtonChecked(hDlg, IDC_FLOORSHADOW)  == BST_CHECKED;
    g_wallShadowEnabled   = IsDlgButtonChecked(hDlg, IDC_WALLSHADOW)   == BST_CHECKED;
    g_gridEnabled         = IsDlgButtonChecked(hDlg, IDC_GRID)         == BST_CHECKED;
    g_soundEnabled        = IsDlgButtonChecked(hDlg, IDC_SOUND)        == BST_CHECKED;
    g_ballLightingEnabled = IsDlgButtonChecked(hDlg, IDC_BALLLIGHTING) == BST_CHECKED;
    g_exitOnMouseMove     = IsDlgButtonChecked(hDlg, IDC_EXITMOUSE)    == BST_CHECKED;
    g_authTilt            = IsDlgButtonChecked(hDlg, IDC_AUTHTILT)     == BST_CHECKED;
    g_squash              = IsDlgButtonChecked(hDlg, IDC_SQUASH)       == BST_CHECKED;
    g_aniso               = IsDlgButtonChecked(hDlg, IDC_ANISO)        == BST_CHECKED;
    g_randomDir           = IsDlgButtonChecked(hDlg, IDC_RANDOMDIR)    == BST_CHECKED;
    g_backWallGrid        = IsDlgButtonChecked(hDlg, IDC_BACKWALLGRID) == BST_CHECKED;
    g_reflection          = IsDlgButtonChecked(hDlg, IDC_REFLECTION)   == BST_CHECKED;
    g_motionTrail         = IsDlgButtonChecked(hDlg, IDC_MOTIONTRAIL)  == BST_CHECKED;
    g_scanlines           = IsDlgButtonChecked(hDlg, IDC_SCANLINES)    == BST_CHECKED;
    g_showClock           = IsDlgButtonChecked(hDlg, IDC_SHOWCLOCK)    == BST_CHECKED;
    g_gridAllMonitors     = IsDlgButtonChecked(hDlg, IDC_GRIDALL)      == BST_CHECKED;
    g_gridPerMonitor      = IsDlgButtonChecked(hDlg, IDC_GRIDPERMON)   == BST_CHECKED;
    if      (IsDlgButtonChecked(hDlg, IDC_MONITOR_EXTENDED)   == BST_CHECKED) g_multiMonitorMode = 1;
    else if (IsDlgButtonChecked(hDlg, IDC_MONITOR_REPLICATED) == BST_CHECKED) g_multiMonitorMode = 2;
    else if (IsDlgButtonChecked(hDlg, IDC_MONITOR_UNIFIED)    == BST_CHECKED) g_multiMonitorMode = 3;
    else g_multiMonitorMode = 0;
    g_ballRes      = GetSel(hDlg, IDC_BALLRES, DEF_BALLRES);
    g_bgType       = GetSel(hDlg, IDC_BGTYPE, DEF_BGTYPE);
    g_colorTheme   = GetSel(hDlg, IDC_COLORTHEME, DEF_COLORTHEME);
    g_frameRateMode= GetSel(hDlg, IDC_FRAMERATE, DEF_FRAMERATE);
    { int s = GetSel(hDlg, IDC_BALLSIZE, -1);  g_ballSizePct = (s>=0)? kSizeVals[s] : DEF_BALLSIZE; }
    { int s = GetSel(hDlg, IDC_BALLCOUNT, -1); g_ballCount   = (s>=0)? kCountVals[s] : DEF_BALLCOUNT; }
    { int s = GetSel(hDlg, IDC_MSAA, -1);      g_msaaSamples = (s>=0)? kMsaaVals[s] : DEF_MSAA; }
    { int s = GetSel(hDlg, IDC_BALLSPEED, -1); g_ballSpeedPct= (s>=0)? kSpeedVals[s] : DEF_BALLSPEED; }
    { int s = GetSel(hDlg, IDC_SHADOWOPACITY, -1); g_shadowOpacityPct = (s>=0)? kShadowVals[s] : DEF_SHADOWOPACITY; }
    ApplyDerivedSettings();

    RWBool (L"FloorShadow",      g_floorShadowEnabled);
    RWBool (L"WallShadow",       g_wallShadowEnabled);
    RWBool (L"Grid",             g_gridEnabled);
    RWBool (L"Sound",            g_soundEnabled);
    RWColor(L"BackgroundColor",  g_bgColor);
    RWBool (L"BallLighting",     g_ballLightingEnabled);
    RWInt  (L"MultiMonitorMode", g_multiMonitorMode);
    RWBool (L"ExitOnMouseMove",  g_exitOnMouseMove);
    RWInt  (L"FrameRateMode",    g_frameRateMode);
    RWInt  (L"BallSpeedPct",     g_ballSpeedPct);
    RWInt  (L"ShadowOpacityPct", g_shadowOpacityPct);
    RWInt  (L"BallResolution",   g_ballRes);
    RWInt  (L"BallSizePct",      g_ballSizePct);
    RWBool (L"AuthTilt",         g_authTilt);
    RWBool (L"Squash",           g_squash);
    RWBool (L"Anisotropic",      g_aniso);
    RWInt  (L"BallCount",        g_ballCount);
    RWBool (L"RandomDir",        g_randomDir);
    RWInt  (L"BackgroundType",   g_bgType);
    RWInt  (L"ColorTheme",       g_colorTheme);
    RWBool (L"BackWallGrid",     g_backWallGrid);
    RWBool (L"GridAllMonitors",  g_gridAllMonitors);
    RWBool (L"GridPerMonitor",   g_gridPerMonitor);
    RWBool (L"Reflection",       g_reflection);
    RWBool (L"MotionTrail",      g_motionTrail);
    RWBool (L"Scanlines",        g_scanlines);
    RWBool (L"ShowClock",        g_showClock);
    RWInt  (L"MsaaSamples",      g_msaaSamples);
}

// Launch a full-screen preview of this screensaver with the current settings.
static void LaunchTest(HWND hDlg) {
    (void)hDlg;
    wchar_t path[MAX_PATH];
    if (!GetModuleFileNameW(NULL, path, MAX_PATH)) return;
    wchar_t cmd[MAX_PATH + 16];
    swprintf(cmd, _countof(cmd), L"\"%s\" /s", path);
    STARTUPINFOW si; memset(&si, 0, sizeof(si)); si.cb = sizeof(si);
    PROCESS_INFORMATION pi; memset(&pi, 0, sizeof(pi));
    if (CreateProcessW(path, cmd, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi)) {
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
    }
}

static INT_PTR CALLBACK ConfigDlgProc(HWND hDlg, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case WM_INITDIALOG: {
        HICON hIc = LoadIconW(GetModuleHandleW(NULL), MAKEINTRESOURCEW(IDI_APPICON));
        if (hIc) {
            SendMessageW(hDlg, WM_SETICON, ICON_SMALL, (LPARAM)hIc);
            SendMessageW(hDlg, WM_SETICON, ICON_BIG,   (LPARAM)hIc);
        }
        LoadSettingsFromRegistry();
        DlgLoadControls(hDlg);
        SetupTooltips(hDlg);
        return TRUE;
    }
    case WM_NOTIFY: {
        LPNMHDR nh = (LPNMHDR)lParam;
        if ((nh->code == NM_CLICK || nh->code == NM_RETURN) &&
            (nh->idFrom == IDC_LINK_ORIG || nh->idFrom == IDC_LINK_FORK)) {
            ShellExecuteW(hDlg, L"open", ((PNMLINK)lParam)->item.szUrl, NULL, NULL, SW_SHOWNORMAL);
            return TRUE;
        }
        break;
    }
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
            g_ballLightingEnabled = DEF_BALL_LIGHTING; g_multiMonitorMode = DEF_MULTIMON;
            g_exitOnMouseMove = DEF_EXIT_MOUSE; g_frameRateMode = DEF_FRAMERATE;
            g_ballSpeedPct = DEF_BALLSPEED; g_shadowOpacityPct = DEF_SHADOWOPACITY;
            g_ballRes = DEF_BALLRES; g_ballSizePct = DEF_BALLSIZE; g_authTilt = DEF_AUTHTILT;
            g_squash = DEF_SQUASH; g_aniso = DEF_ANISO; g_ballCount = DEF_BALLCOUNT; g_randomDir = DEF_RANDOMDIR;
            g_bgType = DEF_BGTYPE; g_colorTheme = DEF_COLORTHEME; g_backWallGrid = DEF_BACKWALLGRID;
            g_gridAllMonitors = DEF_GRIDALLMON;
            g_gridPerMonitor  = DEF_GRIDPERMON;
            g_reflection = DEF_REFLECTION; g_motionTrail = DEF_MOTIONTRAIL; g_scanlines = DEF_SCANLINES;
            g_showClock = DEF_SHOWCLOCK; g_msaaSamples = DEF_MSAA;
            DlgLoadControls(hDlg);
            return TRUE;
        case IDOK:
            CommitDialog(hDlg);
            EndDialog(hDlg, IDOK);
            return TRUE;
        case IDC_TEST:
            CommitDialog(hDlg);
            LaunchTest(hDlg);
            return TRUE;
        case IDCANCEL:
            EndDialog(hDlg, IDCANCEL);
            return TRUE;
        }
        break;
    }
    return FALSE;
}

// ---------------------------------------------------------------------------
// Window procedures
// ---------------------------------------------------------------------------
static void HandleMouseMove() {
    if (g_preview || !g_exitOnMouseMove) return;
    POINT p; GetCursorPos(&p);
    if (!g_mouseInit) { g_lastMouse = p; g_mouseInit = true; return; }
    if (IAbs(p.x - g_lastMouse.x) > MOUSE_THRESHOLD || IAbs(p.y - g_lastMouse.y) > MOUSE_THRESHOLD) QuitSaver();
}

static LRESULT CALLBACK WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case WM_CREATE: g_running = true; return 0;
    case WM_PAINT: { PAINTSTRUCT ps; BeginPaint(hWnd, &ps); EndPaint(hWnd, &ps); return 0; }
    case WM_DISPLAYCHANGE:
        if (g_preview) return 0;
        g_deviceLost = true; g_rebuildNeeded = true; return 0;
    case WM_POWERBROADCAST:
        if (wParam == PBT_APMQUERYSUSPEND || wParam == PBT_APMSUSPEND) { g_suspended = true; return TRUE; }
        if (wParam == PBT_APMRESUMESUSPEND || wParam == PBT_APMRESUMEAUTOMATIC) {
            g_suspended = false; g_deviceLost = true; if (!g_preview) g_rebuildNeeded = true; return TRUE;
        }
        return DefWindowProc(hWnd, msg, wParam, lParam);
    case WM_MOUSEMOVE: HandleMouseMove(); return 0;
    case WM_LBUTTONDOWN: case WM_RBUTTONDOWN: case WM_MBUTTONDOWN:
    case WM_MOUSEWHEEL:  case WM_KEYDOWN:     case WM_SYSKEYDOWN:
        if (!g_preview) QuitSaver();
        return 0;
    case WM_DESTROY: if (!g_rebuilding) PostQuitMessage(0); return 0;
    default: return DefWindowProc(hWnd, msg, wParam, lParam);
    }
}

static LRESULT CALLBACK BlankWndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case WM_MOUSEMOVE: HandleMouseMove(); return 0;
    case WM_LBUTTONDOWN: case WM_RBUTTONDOWN: case WM_MBUTTONDOWN:
    case WM_MOUSEWHEEL:  case WM_KEYDOWN:     case WM_SYSKEYDOWN:
        if (!g_preview) QuitSaver();
        return 0;
    default: return DefWindowProc(hWnd, msg, wParam, lParam);
    }
}

static void EnsureRegisteredClass(HINSTANCE hInst, const wchar_t* name, WNDPROC proc, HBRUSH bg) {
    WNDCLASSEX existing = { sizeof(WNDCLASSEX) };
    if (GetClassInfoEx(hInst, name, &existing)) return;
    WNDCLASSEX wcx = { sizeof(WNDCLASSEX) };
    wcx.style = CS_OWNDC; wcx.lpfnWndProc = proc; wcx.hInstance = hInst;
    wcx.hCursor = LoadCursor(NULL, IDC_ARROW); wcx.lpszClassName = name; wcx.hbrBackground = bg;
    RegisterClassEx(&wcx);
}

// ---------------------------------------------------------------------------
// Monitor enumeration
// ---------------------------------------------------------------------------
static BOOL CALLBACK EnumGLProc(HMONITOR, HDC, LPRECT r, LPARAM lParam) {
    HINSTANCE hInst = (HINSTANCE)lParam;
    const int w = r->right - r->left, h = r->bottom - r->top;
    HWND hWnd = CreateWindowEx(WS_EX_TOPMOST, kSaverClassName, L"", WS_POPUP, r->left, r->top, w, h, NULL, NULL, hInst, NULL);
    if (!hWnd) return TRUE;
    SetWindowPos(hWnd, HWND_TOPMOST, r->left, r->top, w, h, SWP_SHOWWINDOW | SWP_NOACTIVATE);
    ShowWindow(hWnd, SW_SHOW); UpdateWindow(hWnd);
    MonitorWindow mw{};
    if (!InitGLWindow(mw, hWnd, w, h)) { DestroyWindow(hWnd); return TRUE; }
    mw.winX = r->left; mw.winY = r->top;
    SeedBalls(mw.balls, mw.floorY, false);
    if (g_multiMonitorMode == 1) {
        int idx = (int)g_monitorWindows.size();
        for (size_t i = 0; i < mw.balls.size(); ++i) { mw.balls[i].x += 0.4f * idx; mw.balls[i].vx += 0.1f * idx; }
    }
    g_monitorWindows.push_back(mw);
    if (!g_hWnd) g_hWnd = hWnd;
    return TRUE;
}

static BOOL CALLBACK EnumSingleProc(HMONITOR hMon, HDC, LPRECT r, LPARAM lParam) {
    HINSTANCE hInst = (HINSTANCE)lParam;
    const int w = r->right - r->left, h = r->bottom - r->top;
    MONITORINFO mi = { sizeof(mi) };
    GetMonitorInfo(hMon, &mi);
    bool primary = (mi.dwFlags & MONITORINFOF_PRIMARY) != 0;
    if (primary) {
        HWND hWnd = CreateWindowEx(WS_EX_TOPMOST, kSaverClassName, L"", WS_POPUP, r->left, r->top, w, h, NULL, NULL, hInst, NULL);
        if (!hWnd) return TRUE;
        SetWindowPos(hWnd, HWND_TOPMOST, r->left, r->top, w, h, SWP_SHOWWINDOW | SWP_NOACTIVATE);
        ShowWindow(hWnd, SW_SHOW); UpdateWindow(hWnd);
        MonitorWindow mw{};
        if (!InitGLWindow(mw, hWnd, w, h)) { DestroyWindow(hWnd); return TRUE; }
        mw.winX = r->left; mw.winY = r->top;
        SeedBalls(g_balls, mw.floorY, true);
        g_monitorWindows.push_back(mw);
        g_hWnd = hWnd;
    } else {
        HWND hb = CreateWindowEx(WS_EX_TOPMOST, kBlankClassName, L"", WS_POPUP, r->left, r->top, w, h, NULL, NULL, hInst, NULL);
        if (hb) {
            SetWindowPos(hb, HWND_TOPMOST, r->left, r->top, w, h, SWP_SHOWWINDOW | SWP_NOACTIVATE);
            ShowWindow(hb, SW_SHOW); UpdateWindow(hb);
            g_blankWindows.push_back(hb);
        }
    }
    return TRUE;
}

static void DestroyBlankWindows() {
    for (size_t i = 0; i < g_blankWindows.size(); ++i) if (g_blankWindows[i]) DestroyWindow(g_blankWindows[i]);
    g_blankWindows.clear();
}

static BOOL CALLBACK EnumRectProc(HMONITOR, HDC, LPRECT r, LPARAM) {
    g_monitorRects.push_back(*r);
    return TRUE;
}

// ---------------------------------------------------------------------------
// Window creation
// ---------------------------------------------------------------------------
static HWND CreateSaverWindow(HINSTANCE hInst, HWND hParent, bool preview) {
    EnsureRegisteredClass(hInst, kSaverClassName, WndProc, NULL);
    EnsureRegisteredClass(hInst, kBlankClassName, BlankWndProc, (HBRUSH)GetStockObject(BLACK_BRUSH));
    InitStars();
    { POINT pt = { 0, 0 }; MONITORINFO mip = { sizeof(mip) };
      if (GetMonitorInfo(MonitorFromPoint(pt, MONITOR_DEFAULTTOPRIMARY), &mip)) g_primaryRect = mip.rcMonitor; }
    g_monitorRects.clear();
    EnumDisplayMonitors(NULL, NULL, EnumRectProc, 0);

    if (preview && hParent) {
        g_preview = true;
        RECT rc; GetClientRect(hParent, &rc);
        HWND hWnd = CreateWindowEx(0, kSaverClassName, L"", WS_CHILD | WS_VISIBLE, rc.left, rc.top, rc.right - rc.left, rc.bottom - rc.top, hParent, NULL, hInst, NULL);
        if (!hWnd) return nullptr;
        ShowWindow(hWnd, SW_SHOW); UpdateWindow(hWnd);
        MonitorWindow mw{};
        if (!InitGLWindow(mw, hWnd, rc.right - rc.left, rc.bottom - rc.top)) { DestroyWindow(hWnd); return nullptr; }
        SeedBalls(mw.balls, mw.floorY, true);   // preview advances its own ball set
        g_monitorWindows.push_back(mw);
        g_hWnd = hWnd;
        return hWnd;
    }

    g_monitorWindows.clear();
    g_blankWindows.clear();

    switch (g_multiMonitorMode) {
    case 1: case 2:
        EnumDisplayMonitors(NULL, NULL, EnumGLProc, (LPARAM)hInst);
        SeedBalls(g_balls, g_monitorWindows.empty() ? -1.0f : g_monitorWindows[0].floorY, false);
        return g_hWnd;
    case 3: {
        int x = GetSystemMetrics(SM_XVIRTUALSCREEN), y = GetSystemMetrics(SM_YVIRTUALSCREEN);
        int w = GetSystemMetrics(SM_CXVIRTUALSCREEN), h = GetSystemMetrics(SM_CYVIRTUALSCREEN);
        HWND hWnd = CreateWindowEx(WS_EX_TOPMOST, kSaverClassName, L"", WS_POPUP, x, y, w, h, NULL, NULL, hInst, NULL);
        if (!hWnd) return nullptr;
        SetWindowPos(hWnd, HWND_TOPMOST, x, y, w, h, SWP_SHOWWINDOW | SWP_NOACTIVATE);
        ShowWindow(hWnd, SW_SHOW); UpdateWindow(hWnd);
        MonitorWindow mw{};
        if (!InitGLWindow(mw, hWnd, w, h)) { DestroyWindow(hWnd); return nullptr; }
        mw.winX = x; mw.winY = y;
        SeedBalls(mw.balls, mw.floorY, false);
        g_monitorWindows.push_back(mw);
        g_hWnd = hWnd;
        return g_hWnd;
    }
    default:
        EnumDisplayMonitors(NULL, NULL, EnumSingleProc, (LPARAM)hInst);
        return g_hWnd;
    }
}

static void TeardownWindows() {
    for (size_t k = 0; k < g_monitorWindows.size(); ++k) {
        MonitorWindow& mw = g_monitorWindows[k];
        if (mw.hDC && mw.hGL && !g_deviceLost) {
            if (wglMakeCurrent(mw.hDC, mw.hGL)) {
                if (mw.checkerTex) { glDeleteTextures(1, &mw.checkerTex); mw.checkerTex = 0; }
                if (mw.fontBase)   { glDeleteLists(mw.fontBase, 256); mw.fontBase = 0; }
                wglMakeCurrent(NULL, NULL);
            }
        }
        if (mw.quadric) { gluDeleteQuadric(mw.quadric); mw.quadric = nullptr; }
        if (mw.hGL) { wglDeleteContext(mw.hGL); mw.hGL = nullptr; }
        if (mw.hDC) { ReleaseDC(mw.hWnd, mw.hDC); mw.hDC = nullptr; }
        if (mw.hWnd) { DestroyWindow(mw.hWnd); mw.hWnd = nullptr; }
    }
    g_monitorWindows.clear();
    DestroyBlankWindows();
    g_hWnd = nullptr;
}

static void CleanupGL() {
    TeardownWindows();
    if (!g_preview && g_cursorHidden) { ShowCursor(TRUE); g_cursorHidden = false; }
}

static void RebuildWindows() {
    g_rebuilding = true;
    TeardownWindows();
    g_deviceLost = false;
    CreateSaverWindow(g_hInst, nullptr, false);
    g_rebuilding = false;
    InitTimer();
    if (g_monitorWindows.empty()) QuitSaver();
    else if (g_hWnd) { SetForegroundWindow(g_hWnd); SetFocus(g_hWnd); }
}

// ---------------------------------------------------------------------------
// Command line (KB 182383: only /s runs; /p previews; else settings)
// ---------------------------------------------------------------------------
static wchar_t ParseCmdLine(const wchar_t* cmd, HWND& parent) {
    parent = nullptr;
    if (!cmd) return L'c';
    const wchar_t* p = cmd;
    while (*p == L' ' || *p == L'\t') ++p;
    if (*p == 0) return L'c';
    if (*p == L'/' || *p == L'-') ++p;
    wchar_t c = (wchar_t)towlower(*p);
    if (c == L's') return L's';
    const wchar_t* q = p + 1;
    if (*q == L':') ++q;
    while (*q == L' ' || *q == L'\t') ++q;
    if (*q) parent = (HWND)(uintptr_t)_wtoi(q);
    if (c == L'p') return L'p';
    return L'c';
}

static void EnablePerMonitorDpi() {
    typedef BOOL(WINAPI* PFN_SetCtx)(HANDLE);
    HMODULE u = GetModuleHandleW(L"user32.dll");
    if (!u) return;
    PFN_SetCtx fn = (PFN_SetCtx)GetProcAddress(u, "SetProcessDpiAwarenessContext");
    if (fn) fn((HANDLE)-4);
}

// ---------------------------------------------------------------------------
// Entry point
// ---------------------------------------------------------------------------
int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE, LPWSTR lpCmdLine, int) {
    g_hInst = hInstance;
    srand((unsigned)GetTickCount());
    EnablePerMonitorDpi();
    INITCOMMONCONTROLSEX icc = { sizeof(icc), ICC_STANDARD_CLASSES | ICC_BAR_CLASSES | ICC_WIN95_CLASSES };
    InitCommonControlsEx(&icc);

    HWND parent = nullptr;
    wchar_t mode = ParseCmdLine(lpCmdLine, parent);
    if (mode == L'c') {
        if (!parent) parent = GetForegroundWindow();
        DialogBoxParamW(hInstance, MAKEINTRESOURCE(IDD_CONFIG), parent, ConfigDlgProc, 0);
        return 0;
    }

    LoadSettingsFromRegistry();
    if (g_msaaSamples > 0) BootstrapWGL();

    bool preview = (mode == L'p' && parent != nullptr);
    g_hWnd = CreateSaverWindow(hInstance, parent, preview);
    if (!g_hWnd) { MessageBox(nullptr, L"Failed to create window!", L"BoingBallSaver", MB_OK | MB_ICONERROR); return 1; }

    ShowWindow(g_hWnd, SW_SHOW); UpdateWindow(g_hWnd);
    if (!g_preview) {
        if (!g_cursorHidden) { ShowCursor(FALSE); g_cursorHidden = true; }
        SetForegroundWindow(g_hWnd); SetFocus(g_hWnd);
    }

    timeBeginPeriod(1);
    InitTimer();

    MSG msg;
    while (g_running) {
        while (PeekMessage(&msg, nullptr, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) g_running = false;
            TranslateMessage(&msg); DispatchMessage(&msg);
        }
        if (!g_running) break;
        if (g_suspended) { Sleep(10); continue; }
        if (g_rebuildNeeded) { g_rebuildNeeded = false; RebuildWindows(); if (!g_running) break; }

        g_soundPlayedThisFrame = false;
        float dt = ComputeDeltaTime();
        UpdateStars(dt);

        bool global = !g_preview && (g_multiMonitorMode == 0 || g_multiMonitorMode == 2);

        if (global) {
            // advance shared balls once, using the first window's bounds
            if (!g_monitorWindows.empty()) {
                MonitorWindow& first = g_monitorWindows[0];
                RECT rc; GetClientRect(first.hWnd, &rc);
                if (wglMakeCurrent(first.hDC, first.hGL))
                    ApplyViewportAndProjection(first, rc.right - rc.left, rc.bottom - rc.top);
                float r = BALL_RADIUS * (g_ballSizePct / 100.0f);
                for (size_t i = 0; i < g_balls.size(); ++i)
                    UpdateBall(g_balls[i], dt * g_timeScale, first.wallX, first.wallZ, first.floorY, r);
                ResolveBallCollisions(g_balls, r);
            }
            for (size_t k = 0; k < g_monitorWindows.size(); ++k)
                RenderFrameMonitor(g_monitorWindows[k], g_balls, dt, false);
        } else {
            for (size_t k = 0; k < g_monitorWindows.size(); ++k)
                RenderFrameMonitor(g_monitorWindows[k], g_monitorWindows[k].balls, dt, true);
        }

        int fps = 0;
        if (g_frameRateMode == FR_VSYNC) fps = g_vsyncAvailable ? 0 : 60;
        else if (g_frameRateMode == FR_UNLIMITED) fps = 0;
        else if (g_frameRateMode == FR_30) fps = 30;
        else if (g_frameRateMode == FR_60) fps = 60;
        else if (g_frameRateMode == FR_120) fps = 120;
        if (fps > 0) LimitFrameRate(fps); else Sleep(0);
    }

    timeEndPeriod(1);
    CleanupGL();
    return 0;
}
