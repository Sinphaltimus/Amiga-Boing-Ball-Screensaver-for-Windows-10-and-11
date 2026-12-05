#pragma once

// Sound resource IDs
#define BOINGF            101
#define BOINGW            102

// Icon
#define IDI_APPICON       301

// Generic static (non-interactive) control id
#ifndef IDC_STATIC
#define IDC_STATIC        (-1)
#endif

// Dialog resource ID
#define IDD_CONFIG        201

// --- Controls carried over from v2.4 ---
#define IDC_FLOORSHADOW        1001
#define IDC_RESTORE            1002
#define IDC_WALLSHADOW         1003
#define IDC_GRID               1004
#define IDC_SOUND              1005
#define IDC_BGCOLOR            1006
#define IDC_BALLRES            1007   // combobox (was the geometry checkbox)
#define IDC_BALLLIGHTING       1008
#define IDC_MONITOR_EXTENDED   1009
#define IDC_MONITOR_REPLICATED 1010
#define IDC_MONITOR_UNIFIED    1011
#define IDC_MONITOR_SINGLE     1012
#define IDC_EXITMOUSE          1013
#define IDC_FRAMERATE          1014
#define IDC_BALLSPEED          1015
#define IDC_SHADOWOPACITY      1016
#define IDC_LBL_FRAMERATE      1017
#define IDC_LBL_BALLSPEED      1018
#define IDC_LBL_SHADOW         1019

// --- New in v2.5 ---
#define IDC_BALLSIZE           1020   // combobox
#define IDC_AUTHTILT           1021   // checkbox (authentic 20 deg tilt)
#define IDC_SQUASH             1022   // checkbox (squash & stretch)
#define IDC_ANISO              1023   // checkbox (anisotropic filtering)
#define IDC_BALLCOUNT          1024   // combobox (number of balls)
#define IDC_BGTYPE             1025   // combobox (solid / gradient / starfield)
#define IDC_COLORTHEME         1026   // combobox (custom / amiga / ...)
#define IDC_BACKWALLGRID       1027   // checkbox (back wall grid)
#define IDC_REFLECTION         1028   // checkbox (floor reflection)
#define IDC_MOTIONTRAIL        1029   // checkbox (motion trail)
#define IDC_SCANLINES          1030   // checkbox (CRT scanlines)
#define IDC_SHOWCLOCK          1031   // checkbox (digital clock)
#define IDC_MSAA               1032   // combobox (anti-aliasing)

#define IDC_LBL_BALLRES        1040
#define IDC_LBL_BALLSIZE       1041
#define IDC_LBL_BALLCOUNT      1042
#define IDC_LBL_BGTYPE         1043
#define IDC_LBL_COLORTHEME     1044
#define IDC_LBL_MSAA           1045
#define IDC_TEST               1046   // button: full-screen preview
#define IDC_RANDOMDIR          1047   // checkbox: random ball directions
#define IDC_GRIDALL            1048   // checkbox: extend grid across all monitors
#define IDC_GRIDPERMON         1049   // checkbox: separate grid per monitor (unified)
#define IDC_LINK_ORIG          1050   // SysLink: original author + repo
#define IDC_LINK_FORK          1051   // SysLink: fork author + repo
