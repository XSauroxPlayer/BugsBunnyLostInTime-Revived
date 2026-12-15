/* ddraw.dll of Bugs Bunny Revived. bugs.exe imports DirectDrawCreate from ddraw.dll, so Windows loads ours from bin\
   with the game. The port runs the game's OpenGL renderer, which asks DirectDraw only for the display mode (and to
   change it, in exclusive full screen, which we never use): our DirectDraw object answers that much itself, so the
   system ddraw.dll is never loaded (it would record the game in the registry, and on a 16-bit mode request even
   mark it for a compatibility layer). Our work is in the hooks put into bugs.exe's import table when the DLL loads,
   and in config.pc and bugs.ini, written just before the game reads them. */
#define CINTERFACE
#include "bb.h"
#include <ddraw.h>
#include <psapi.h>
#include <stdio.h>
#include <stdlib.h>

Settings g_set;
char g_root[MAX_PATH], g_bin[MAX_PATH];
BOOL g_known_build, g_background_input;

#define BUGS_TIMESTAMP 0x3803ae97   /* bugs.exe of the PC disc (BBLIT), 1999-10-12 */

/* ---- exports: DirectDrawCreate and DirectDrawEnumerateA are ours; the others (never called by the game) go to
   the system ddraw.dll ---- */

static HMODULE g_real;
static const char *const fwd_names[] = {
    "AcquireDDThreadLock", "CompleteCreateSysmemSurface", "D3DParseUnknownCommand", "DDGetAttachedSurfaceLcl",
    "DDInternalLock", "DDInternalUnlock", "DSoundHelp", "DirectDrawCreate", "DirectDrawCreateClipper",
    "DirectDrawCreateEx", "DirectDrawEnumerateA", "DirectDrawEnumerateExA", "DirectDrawEnumerateExW",
    "DirectDrawEnumerateW", "DllCanUnloadNow", "DllGetClassObject", "GetDDSurfaceLocal", "GetOLEThunkData",
    "GetSurfaceFromDC", "RegisterSpecialCase", "ReleaseDDThreadLock", "SetAppCompatData",
};
static FARPROC fwd_procs[ARRAYSIZE(fwd_names)];

FARPROC __cdecl fwd_resolve(int i)
{
    if (!fwd_procs[i]) {
        if (!g_real) {
            char path[MAX_PATH];
            GetSystemDirectoryA(path, MAX_PATH);
            lstrcatA(path, "\\ddraw.dll");
            g_real = LoadLibraryA(path);
            if (!g_real) {
                log_line("cannot load %s", path);
                ExitProcess(2);
            }
        }
        fwd_procs[i] = GetProcAddress(g_real, fwd_names[i]);
        log_debug("ddraw: %s goes to the system ddraw.dll", fwd_names[i]);
    }
    return fwd_procs[i];
}

#define FWD(i, name) __declspec(naked) void fwd_##name(void) \
    { __asm push i __asm call fwd_resolve __asm add esp, 4 __asm jmp eax }
FWD(0, AcquireDDThreadLock)
FWD(1, CompleteCreateSysmemSurface)
FWD(2, D3DParseUnknownCommand)
FWD(3, DDGetAttachedSurfaceLcl)
FWD(4, DDInternalLock)
FWD(5, DDInternalUnlock)
FWD(6, DSoundHelp)
FWD(8, DirectDrawCreateClipper)
FWD(9, DirectDrawCreateEx)
FWD(11, DirectDrawEnumerateExA)
FWD(12, DirectDrawEnumerateExW)
FWD(13, DirectDrawEnumerateW)
FWD(14, DllCanUnloadNow)
FWD(15, DllGetClassObject)
FWD(16, GetDDSurfaceLocal)
FWD(17, GetOLEThunkData)
FWD(18, GetSurfaceFromDC)
FWD(19, RegisterSpecialCase)
FWD(20, ReleaseDDThreadLock)
FWD(21, SetAppCompatData)

void screen_settings(void);

/* ---- our DirectDraw object: what the OpenGL renderer asks of it ---- */

typedef struct { IDirectDrawVtbl *vtbl; LONG refs; } FakeDD;

/* At start the game lists, per display device, the display modes and the Direct3D devices (FUN_00409750, which
   does not check that it gets an IDirect3D): an IDirect3D that has no devices. */
typedef struct { void **vtbl; LONG refs; } FakeD3D;
static const GUID IID_D3D1 = { 0x3bba0080, 0x2421, 0x11cf, { 0xa3, 0x1a, 0x00, 0xaa, 0x00, 0xb9, 0x33, 0x56 } };

static ULONG WINAPI d3d_AddRef(FakeD3D *d) { return InterlockedIncrement(&d->refs); }

static ULONG WINAPI d3d_Release(FakeD3D *d)
{
    LONG n = InterlockedDecrement(&d->refs);
    if (!n) free(d);
    return n;
}

static HRESULT WINAPI d3d_QueryInterface(FakeD3D *d, REFIID iid, void **out)
{
    *out = NULL;
    return E_NOINTERFACE;
}

static HRESULT WINAPI d3d_EnumDevices(FakeD3D *d, void *cb, void *ctx) { return DD_OK; }

static HRESULT WINAPI d3d_unsupported(FakeD3D *d)
{
    log_line("Direct3D: a method we do not have was called");
    return DDERR_UNSUPPORTED;
}

static IUnknown *fake_d3d(void)
{
    static void *vtbl[16];
    if (!vtbl[0]) {
        for (int i = 0; i < ARRAYSIZE(vtbl); i++) vtbl[i] = (void *)d3d_unsupported;
        vtbl[0] = (void *)d3d_QueryInterface;
        vtbl[1] = (void *)d3d_AddRef;
        vtbl[2] = (void *)d3d_Release;
        vtbl[4] = (void *)d3d_EnumDevices;
    }
    FakeD3D *d = calloc(1, sizeof *d);
    if (!d) return NULL;
    d->vtbl = vtbl;
    d->refs = 1;
    return (IUnknown *)d;
}

static HRESULT WINAPI dd_QueryInterface(IDirectDraw *dd, REFIID iid, void **out)
{
    *out = NULL;
    if (IsEqualIID(iid, &IID_D3D1)) {
        *out = fake_d3d();
        return *out ? DD_OK : E_OUTOFMEMORY;
    }
    log_line("DirectDraw: QueryInterface %08lx, not supported", iid->Data1);
    return E_NOINTERFACE;
}

static HRESULT WINAPI dd_GetCaps(IDirectDraw *dd, DDCAPS *hw, DDCAPS *hel)
{
    if (hw) memset((BYTE *)hw + 4, 0, hw->dwSize - 4);
    if (hel) memset((BYTE *)hel + 4, 0, hel->dwSize - 4);
    return DD_OK;
}

/* the modes the game may choose from: ours, at 16 and 32 bits */
static HRESULT WINAPI dd_EnumDisplayModes(IDirectDraw *dd, DWORD flags, DDSURFACEDESC *filter, void *ctx,
                                          LPDDENUMMODESCALLBACK cb)
{
    static const DWORD bpps[] = { 16, 32 };
    for (int i = 0; i < ARRAYSIZE(bpps); i++) {
        DDSURFACEDESC sd = { sizeof sd, DDSD_WIDTH | DDSD_HEIGHT | DDSD_PIXELFORMAT | DDSD_PITCH };
        sd.dwWidth = g_set.width;
        sd.dwHeight = g_set.height;
        sd.lPitch = g_set.width * bpps[i] / 8;
        sd.ddpfPixelFormat.dwSize = sizeof sd.ddpfPixelFormat;
        sd.ddpfPixelFormat.dwFlags = DDPF_RGB;
        sd.ddpfPixelFormat.dwRGBBitCount = bpps[i];
        if (cb(&sd, ctx) == DDENUMRET_CANCEL) break;
    }
    return DD_OK;
}

static ULONG WINAPI dd_AddRef(IDirectDraw *dd) { return InterlockedIncrement(&((FakeDD *)dd)->refs); }

static ULONG WINAPI dd_Release(IDirectDraw *dd)
{
    LONG n = InterlockedDecrement(&((FakeDD *)dd)->refs);
    if (!n) free(dd);
    return n;
}

static HRESULT WINAPI dd_GetDisplayMode(IDirectDraw *dd, DDSURFACEDESC *sd)
{
    DEVMODEA dm = { .dmSize = sizeof dm };
    EnumDisplaySettingsA(NULL, ENUM_CURRENT_SETTINGS, &dm);
    memset(sd, 0, sizeof *sd);
    sd->dwSize = sizeof *sd;
    sd->dwFlags = DDSD_WIDTH | DDSD_HEIGHT | DDSD_PITCH | DDSD_PIXELFORMAT | DDSD_REFRESHRATE;
    sd->dwWidth = dm.dmPelsWidth;
    sd->dwHeight = dm.dmPelsHeight;
    sd->lPitch = dm.dmPelsWidth * 4;
    sd->dwRefreshRate = dm.dmDisplayFrequency;
    sd->ddpfPixelFormat.dwSize = sizeof sd->ddpfPixelFormat;
    sd->ddpfPixelFormat.dwFlags = DDPF_RGB;
    sd->ddpfPixelFormat.dwRGBBitCount = 32;
    sd->ddpfPixelFormat.dwRBitMask = 0xff0000;
    sd->ddpfPixelFormat.dwGBitMask = 0xff00;
    sd->ddpfPixelFormat.dwBBitMask = 0xff;
    return DD_OK;
}

/* exclusive mode and display modes: the game never gets the screen, its window is enough */
static HRESULT WINAPI dd_SetCooperativeLevel(IDirectDraw *dd, HWND hwnd, DWORD flags)
{
    log_debug("DirectDraw: SetCooperativeLevel %lx (ignored)", flags);
    return DD_OK;
}

static HRESULT WINAPI dd_SetDisplayMode(IDirectDraw *dd, DWORD w, DWORD h, DWORD bpp)
{
    log_line("DirectDraw: SetDisplayMode %lux%lu %lu bpp (ignored)", w, h, bpp);
    return DD_OK;
}

static HRESULT WINAPI dd_unsupported(IDirectDraw *dd)
{
    log_line("DirectDraw: a method we do not have was called");
    return DDERR_UNSUPPORTED;
}

HRESULT WINAPI px_DirectDrawCreate(GUID *guid, IDirectDraw **out, IUnknown *outer)
{
    static IDirectDrawVtbl vtbl;
    if (!vtbl.QueryInterface) {
        void **slots = (void **)&vtbl;
        for (int i = 0; i < sizeof vtbl / sizeof(void *); i++) slots[i] = (void *)dd_unsupported;
        vtbl.QueryInterface = dd_QueryInterface;
        vtbl.AddRef = dd_AddRef;
        vtbl.Release = dd_Release;
        vtbl.GetDisplayMode = dd_GetDisplayMode;
        vtbl.GetCaps = dd_GetCaps;
        vtbl.EnumDisplayModes = (void *)dd_EnumDisplayModes;
        vtbl.SetCooperativeLevel = dd_SetCooperativeLevel;
        vtbl.SetDisplayMode = (void *)dd_SetDisplayMode;
    }
    FakeDD *dd = calloc(1, sizeof *dd);
    if (!dd) return DDERR_OUTOFMEMORY;
    dd->vtbl = &vtbl;
    dd->refs = 1;
    *out = (IDirectDraw *)dd;
    log_debug("DirectDraw: created (ours)");
    return DD_OK;
}

/* the game lists the display devices (3dfx cards had their own): one, the primary display */
HRESULT WINAPI px_DirectDrawEnumerateA(LPDDENUMCALLBACKA cb, void *ctx)
{
    screen_settings();
    cb(NULL, "Primary Display Driver", "display", ctx);
    return DD_OK;
}

/* ---- settings ---- */

static const char *const lang_codes[] = { "en", "fr", "de", "es", "it", "nl" };

static int lang_from_system(void)
{
    switch (PRIMARYLANGID(GetUserDefaultUILanguage())) {
    case LANG_FRENCH: return 1;
    case LANG_GERMAN: return 2;
    case LANG_SPANISH: return 3;
    case LANG_ITALIAN: return 4;
    case LANG_DUTCH: return 5;
    default: return 0;
    }
}

static void read_settings(void)
{
    char ini[MAX_PATH], buf[64];
    snprintf(ini, sizeof ini, "%sBugsBunnyRevived.ini", g_root);
    GetPrivateProfileStringA("display", "mode", "borderless", buf, sizeof buf, ini);
    g_set.borderless = lstrcmpiA(buf, "window") != 0;
    g_set.win_w = GetPrivateProfileIntA("display", "width", 0, ini);
    g_set.win_h = GetPrivateProfileIntA("display", "height", 0, ini);
    GetPrivateProfileStringA("display", "aspect", "4:3", buf, sizeof buf, ini);
    g_set.stretch = !lstrcmpiA(buf, "stretch");
    g_set.vsync = GetPrivateProfileIntA("display", "vsync", 1, ini);
    GetPrivateProfileStringA("game", "language", "", buf, sizeof buf, ini);
    g_set.language = -1;
    for (int i = 0; i < ARRAYSIZE(lang_codes); i++)
        if (!lstrcmpiA(buf, lang_codes[i])) g_set.language = i;
    if (g_set.language < 0) g_set.language = lang_from_system();

    log_line("settings: %s, width %d, height %d, aspect %s, vsync %d, language %s",
             g_set.borderless ? "borderless" : "window", g_set.win_w, g_set.win_h, g_set.stretch ? "stretch" : "4:3",
             g_set.vsync, lang_codes[g_set.language]);
}

/* The sizes that depend on the monitor, read as late as possible: the game asks for the display devices
   (DirectDrawEnumerateA) after it has read config.pc and just before it makes its window; the sizes go then into its
   copy of config.pc in memory. (While a monitor sleeps Windows may show a stand-in 800x600 screen: a game started
   then gets that.) */
void screen_settings(void)
{
    static BOOL done;
    if (done) return;
    done = TRUE;
    RECT r;
    monitor_rect(&r);
    int mw = r.right - r.left, mh = r.bottom - r.top;
    if (g_set.borderless) {
        g_set.win_w = mw;
        g_set.win_h = mh;
    } else if (g_set.win_w <= 0 || g_set.win_h <= 0) {
        /* the largest 4:3 window that fits the monitor with room for the title bar and the taskbar */
        g_set.win_h = mh * 85 / 100;
        g_set.win_w = g_set.win_h * 4 / 3;
    }
    g_set.win_w = max(320, min(g_set.win_w, 7680));
    g_set.win_h = max(240, min(g_set.win_h, 4320));
    /* the game draws for the size it is given, stretching its 4:3 picture to it: 4:3 inside the window */
    g_set.width = g_set.win_w;
    g_set.height = g_set.win_h;
    if (!g_set.stretch) {
        if (g_set.width * 3 > g_set.height * 4) g_set.width = g_set.height * 4 / 3;
        else g_set.height = g_set.width * 3 / 4;
    }
    /* the game keeps its size in 16 bits and halves it: even numbers */
    g_set.width &= ~1;
    g_set.height &= ~1;
    g_set.ox = (g_set.win_w - g_set.width) / 2;
    g_set.oy = (g_set.win_h - g_set.height) / 2;
    if (g_known_build) {
        *(int *)0x9ca830 = g_set.width;     /* config.pc + 0x10, + 0x14 */
        *(int *)0x9ca834 = g_set.height;
    }
    log_line("screen %dx%d: window %dx%d, picture %dx%d at %d,%d", mw, mh, g_set.win_w, g_set.win_h, g_set.width,
             g_set.height, g_set.ox, g_set.oy);
}

/* ---- config.pc: the game's settings file (128 bytes, bin\config.pc) ----
   0x00 version (0x10)   0x04 renderer: 0 software 8-bit, 1 software RGB, 2 OpenGL   0x08 language
   0x10 width   0x14 height   0x18 fullscreen   the rest: sound volumes, controls... (the game's options screen).
   The OpenGL renderer draws at any size: we give it ours, in a window (made borderless by hooks.c). */
static const BYTE disc_config[128] = {
    0x10,0,0,0, 0,0,0,0, 0,0,0,0, 0,0,0,0, 0x00,0x02,0,0, 0x80,0x01,0,0, 0x01,0,0,0, 0x02,0,0,0,
    0,0,0,0, 0,0,0xf0,0x3f, 0,0,0,0, 0,0,0xf0,0x3f, 0x64,0,0,0, 0x64,0,0,0, 0,0,0,0, 0x00,0x01,0x02,0x03,
    0x04,0x05,0x06,0x07, 0x08,0x09,0xc8,0xd0, 0xcd,0xcb,0x10,0x11, 0x12,0x13,0x1e,0x1f,
    0x20,0x21,0x0f,0x1c, 0x0f,0x1c,0x10,0x01, 0,0,0,0, 0,0,0,0,
    0,0,0,0, 0,0,0xf0,0x3f, 0,0,0,0, 0,0,0xf0,0x3f, 0,0,0,0, 0,0,0xf0,0x3f, 0,0,0,0, 0,0,0,0,
};

static void write_config(void)
{
    char path[MAX_PATH];
    BYTE cfg[128];
    snprintf(path, sizeof path, "%sconfig.pc", g_bin);
    FILE *f = fopen(path, "rb");
    size_t n = f ? fread(cfg, 1, sizeof cfg + 1, f) : 0;
    if (f) fclose(f);
    if (n != sizeof cfg || cfg[0] != 0x10) {
        log_line("config.pc missing or not valid (%u bytes): starting from the disc's", (unsigned)n);
        memcpy(cfg, disc_config, sizeof cfg);
    }
    *(int *)(cfg + 0x04) = 2;
    *(int *)(cfg + 0x08) = g_set.language;
    if (!g_known_build) {
        /* no address to set the size at when the game asks for it (screen_settings): the file then */
        screen_settings();
        *(int *)(cfg + 0x10) = g_set.width;
        *(int *)(cfg + 0x14) = g_set.height;
    }
    *(int *)(cfg + 0x18) = 0;
    f = fopen(path, "wb");
    if (!f || fwrite(cfg, 1, sizeof cfg, f) != sizeof cfg) log_line("cannot write %s", path);
    if (f) fclose(f);
}

/* ---- bugs.ini: written by the installer (one per language in its cabinet), read by the game at start:
   "Language=<n>\r\nFirstTime=1\r\nDLL=0\r\nCheckGDI=1\r\n". The game rewrites FirstTime; we set the language. */
static void write_bugs_ini(void)
{
    char path[MAX_PATH], text[512] = "", out[600];
    snprintf(path, sizeof path, "%sbugs.ini", g_bin);
    FILE *f = fopen(path, "rb");
    if (f) {
        text[fread(text, 1, sizeof text - 1, f)] = 0;
        fclose(f);
    }
    int first_time = 1;
    const char *ft = strstr(text, "FirstTime=");
    if (ft) first_time = atoi(ft + 10);
    snprintf(out, sizeof out, "Language=%d\r\nFirstTime=%d\r\nDLL=0\r\nCheckGDI=1\r\n", g_set.language, first_time);
    if (!strcmp(out, text)) return;
    f = fopen(path, "wb");
    if (!f || fwrite(out, 1, strlen(out), f) != strlen(out)) log_line("cannot write %s", path);
    if (f) fclose(f);
}

/* ---- code patches (known build only) ---- */

static BOOL patch_code(DWORD addr, const char *expect_hex, const char *new_hex, const char *what)
{
    BYTE expect[32], repl[32];
    int n = 0, m = 0;
    for (const char *p = expect_hex; p[0] && p[1]; p += 2) sscanf(p, "%2hhx", &expect[n++]);
    for (const char *p = new_hex; p[0] && p[1]; p += 2) sscanf(p, "%2hhx", &repl[m++]);
    BYTE *at = (BYTE *)addr;
    if (memcmp(at, expect, n)) {
        log_line("patch %s: unexpected bytes at %08lx, skipped", what, addr);
        return FALSE;
    }
    DWORD old;
    VirtualProtect(at, m, PAGE_EXECUTE_READWRITE, &old);
    memcpy(at, repl, m);
    VirtualProtect(at, m, old, &old);
    FlushInstructionCache(GetCurrentProcess(), at, m);
    log_debug("patch %s at %08lx", what, addr);
    return TRUE;
}

static void patch_game(void)
{
    /* FUN_0040d740, run each time the game makes its window: takes the screen in exclusive mode and switches the
       display to the game's resolution at 16 bits, only to see that it can, then gives it back; its result is not
       used. On today's monitors that is a needless (and failing, at 16 bits) mode switch: return 0 at once, as the
       function does when the switch works. */
    patch_code(0x40d740, "81ec94000000", "33c0c3909090", "no display-mode probe");
}

/* ---- tests: where the game's main thread is, every few seconds (BB_LOG_LEVEL >= 2) ---- */

static HANDLE g_main_thread;

static DWORD WINAPI watchdog(LPVOID unused)
{
    for (;;) {
        Sleep(5000);
        if (SuspendThread(g_main_thread) == (DWORD)-1) return 0;
        CONTEXT c = { .ContextFlags = CONTEXT_CONTROL | CONTEXT_INTEGER };
        char line[512];
        int n = 0;
        if (GetThreadContext(g_main_thread, &c)) {
            n = snprintf(line, sizeof line, "main thread at %08lx, stack:", c.Eip);
            DWORD *sp = (DWORD *)c.Esp;
            for (int i = 0; i < 512 && n < (int)sizeof line - 12 && !IsBadReadPtr(sp + i, 4); i++)
                if (sp[i] >= 0x401000 && sp[i] < 0x45c000) n += snprintf(line + n, sizeof line - n, " %08lx", sp[i]);
        }
        ResumeThread(g_main_thread);
        if (n) log_line("%s", line);
    }
}

/* ---- start ---- */

static LONG WINAPI crash_filter(EXCEPTION_POINTERS *ep)
{
    EXCEPTION_RECORD *er = ep->ExceptionRecord;
    CONTEXT *c = ep->ContextRecord;
    /* first chance: drivers raise and handle exceptions of their own; only faults in the game's code are news */
    DWORD at = (DWORD)er->ExceptionAddress;
    if (at < 0x401000 || at >= 0x460000 || er->ExceptionCode == 0x406D1388 /* thread name */)
        return EXCEPTION_CONTINUE_SEARCH;
    log_line("CRASH: exception %08lx at %p (eax %08lx ebx %08lx ecx %08lx edx %08lx esi %08lx edi %08lx ebp %08lx "
             "esp %08lx)", er->ExceptionCode, er->ExceptionAddress, c->Eax, c->Ebx, c->Ecx, c->Edx, c->Esi, c->Edi,
             c->Ebp, c->Esp);
    DWORD *sp = (DWORD *)c->Esp;
    for (int i = 0; i < 24 && !IsBadReadPtr(sp + i, 4); i++)
        if (sp[i] >= 0x401000 && sp[i] < 0x460000) log_line("  stack +%02x: %08lx", i * 4, sp[i]);
    return EXCEPTION_CONTINUE_SEARCH;
}

static void start(void)
{
    char buf[16];
    if (GetEnvironmentVariableA("BB_LOG_LEVEL", buf, sizeof buf)) g_log_level = atoi(buf);
    else g_log_level = 1;
    g_background_input = GetEnvironmentVariableA("BB_BACKGROUND_INPUT", buf, sizeof buf) && buf[0] == '1';

    GetModuleFileNameA(NULL, g_bin, MAX_PATH);
    *(strrchr(g_bin, '\\') + 1) = 0;
    lstrcpyA(g_root, g_bin);
    g_root[lstrlenA(g_root) - 1] = 0;
    *(strrchr(g_root, '\\') + 1) = 0;
    if (g_log_level > 0) log_open();
    log_line("Bugs Bunny Revived, game folder %s", g_root);

    HMODULE exe = GetModuleHandleA(NULL);
    IMAGE_NT_HEADERS *nt = (IMAGE_NT_HEADERS *)((BYTE *)exe + ((IMAGE_DOS_HEADER *)exe)->e_lfanew);
    g_known_build = nt->FileHeader.TimeDateStamp == BUGS_TIMESTAMP;
    if (!g_known_build) log_line("unknown bugs.exe (timestamp %08lx): no code patches", nt->FileHeader.TimeDateStamp);

    AddVectoredExceptionHandler(0, crash_filter);
    char layer[256] = "";
    GetEnvironmentVariableA("__COMPAT_LAYER", layer, sizeof layer);
    DEVMODEA dm = { .dmSize = sizeof dm };
    EnumDisplaySettingsA(NULL, ENUM_CURRENT_SETTINGS, &dm);
    HDC sdc = GetDC(NULL);
    log_line("screen %dx%d, mode %lux%lu %lu bpp, desktop %dx%d, compatibility layer \"%s\"", GetSystemMetrics(SM_CXSCREEN),
             GetSystemMetrics(SM_CYSCREEN), dm.dmPelsWidth, dm.dmPelsHeight, dm.dmBitsPerPel,
             GetDeviceCaps(sdc, DESKTOPHORZRES), GetDeviceCaps(sdc, DESKTOPVERTRES), layer);
    ReleaseDC(NULL, sdc);
    if (g_log_level >= 2) {
        HMODULE mods[256];
        DWORD need;
        char list[2048] = "", name[64];
        if (K32EnumProcessModules(GetCurrentProcess(), mods, sizeof mods, &need))
            for (DWORD i = 0; i < need / sizeof(HMODULE) && i < 256; i++) {
                K32GetModuleBaseNameA(GetCurrentProcess(), mods[i], name, sizeof name);
                if (strlen(list) + strlen(name) + 2 < sizeof list) strcat(strcat(list, " "), name);
            }
        log_line("modules:%s", list);
    }
    read_settings();
    write_config();
    write_bugs_ini();
    if (g_known_build) patch_game();
    if (g_log_level >= 2) {
        DuplicateHandle(GetCurrentProcess(), GetCurrentThread(), GetCurrentProcess(), &g_main_thread, 0, FALSE,
                        DUPLICATE_SAME_ACCESS);
        CloseHandle(CreateThread(NULL, 0, watchdog, NULL, 0, NULL));
    }
    hooks_install(exe);
    gl_install(exe);
    audio_install(exe);
}

BOOL WINAPI DllMain(HINSTANCE inst, DWORD reason, LPVOID reserved)
{
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(inst);
        start();
    } else if (reason == DLL_PROCESS_DETACH) {
        log_line("end");
        log_close();
    }
    return TRUE;
}
