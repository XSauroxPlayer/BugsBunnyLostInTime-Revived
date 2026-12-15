#pragma once
#include <windows.h>
#include "log.h"

/* BugsBunnyRevived.ini, read once when the DLL loads */
typedef struct {
    BOOL borderless;        /* [display] mode=borderless (default) or window */
    int win_w, win_h;       /* the window's client area: the monitor (borderless) or [display] width x height */
    BOOL stretch;           /* [display] aspect=stretch: the picture fills the window; else 4:3 in its middle */
    int width, height;      /* the game's resolution, the picture's size in the window */
    int ox, oy;             /* where the picture starts in the window (black bars around it) */
    BOOL vsync;             /* [display] vsync */
    int language;           /* [game] language: 0 en, 1 fr, 2 de, 3 es, 4 it, 5 nl (the game's own numbering) */
} Settings;

extern Settings g_set;
extern char g_root[MAX_PATH];   /* the game folder (bin\, bze\, speeches\, track\, data\) */
extern char g_bin[MAX_PATH];    /* bin\, where bugs.exe and our ddraw.dll are */
extern HWND g_hwnd;             /* the game's window, once made */
extern BOOL g_known_build;      /* bugs.exe is the build we know the addresses of */

/* tests (tools/run_test.ps1) */
extern BOOL g_background_input; /* BB_BACKGROUND_INPUT=1: the game plays without focus and reads only scripted keys */

void hook_iat(HMODULE mod, const char *dll, const char *fn, void *repl, void **orig);
void hooks_install(HMODULE exe);        /* hooks.c: registry, CD, window, timing, keyboard */
void gl_install(HMODULE exe);           /* gl.c: SwapBuffers (vsync, test screenshots) */
void audio_install(HMODULE exe);        /* audio.c: BB_MUTE for tests */
void monitor_rect(RECT *r);             /* the monitor the game shows on */
void screen_settings(void);             /* main.c: window and picture sizes, once the screen can be read */
