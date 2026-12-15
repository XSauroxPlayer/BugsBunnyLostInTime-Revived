/* What bugs.exe asks of Windows, answered for a game that lives in a folder:
   - registry: the installer's key (HKCU\Software\Infogrames\Bugs Bunny Lost In Time, "installation path") is answered
     here; nothing is read from or written to the real registry for it;
   - CD check: the game looks for a CD-ROM drive labelled BBLIT at start; the game folder's drive passes for it (all the
     data is in the folder, the CD path is only a fallback for files missing there);
   - window: borderless on the whole monitor, or a centred window;
   - timing: the game waits for its next frame (30 per second) by reading the clock in a loop; it sleeps instead;
     out of focus it pauses, by the same kind of loop: it sleeps there too;
   - keyboard (tests): scripted keys from BB_TEST_KEYS. */
#include "bb.h"
#include <intrin.h>
#include <mmsystem.h>
#include <stdio.h>
#include <stdlib.h>

HWND g_hwnd;

/* ---- registry ---- */

#define GAME_KEY ((HKEY)(LONG_PTR)0x7BB00001)

static LSTATUS (WINAPI *real_RegOpenKeyExA)(HKEY, LPCSTR, DWORD, REGSAM, PHKEY);
static LSTATUS (WINAPI *real_RegQueryValueExA)(HKEY, LPCSTR, LPDWORD, LPDWORD, LPBYTE, LPDWORD);
static LSTATUS (WINAPI *real_RegCloseKey)(HKEY);

static LSTATUS WINAPI my_RegOpenKeyExA(HKEY root, LPCSTR sub, DWORD opt, REGSAM sam, PHKEY out)
{
    if (root == HKEY_CURRENT_USER && sub && !lstrcmpiA(sub, "Software\\Infogrames\\Bugs Bunny Lost In Time")) {
        *out = GAME_KEY;
        return ERROR_SUCCESS;
    }
    return real_RegOpenKeyExA(root, sub, opt, sam, out);
}

static LSTATUS reply(const void *value, DWORD size, DWORD type, LPDWORD out_type, LPBYTE data, LPDWORD data_size)
{
    if (out_type) *out_type = type;
    if (!data_size) return data ? ERROR_INVALID_PARAMETER : ERROR_SUCCESS;
    DWORD room = *data_size;
    *data_size = size;
    if (!data) return ERROR_SUCCESS;
    if (room < size) return ERROR_MORE_DATA;
    memcpy(data, value, size);
    return ERROR_SUCCESS;
}

static LSTATUS WINAPI my_RegQueryValueExA(HKEY key, LPCSTR name, LPDWORD reserved, LPDWORD type, LPBYTE data,
                                          LPDWORD size)
{
    if (key != GAME_KEY) return real_RegQueryValueExA(key, name, reserved, type, data, size);
    log_debug("registry: %s", name ? name : "(default)");
    if (name && !lstrcmpiA(name, "installation path"))
        return reply(g_root, lstrlenA(g_root) + 1, REG_SZ, type, data, size);
    if (name && !lstrcmpiA(name, "Language")) {
        DWORD lang = g_set.language;
        return reply(&lang, sizeof lang, REG_DWORD, type, data, size);
    }
    return ERROR_FILE_NOT_FOUND;
}

static LSTATUS WINAPI my_RegCloseKey(HKEY key)
{
    return key == GAME_KEY ? ERROR_SUCCESS : real_RegCloseKey(key);
}

/* ---- CD ---- */

static UINT (WINAPI *real_GetDriveTypeA)(LPCSTR);
static BOOL (WINAPI *real_GetVolumeInformationA)(LPCSTR, LPSTR, DWORD, LPDWORD, LPDWORD, LPDWORD, LPSTR, DWORD);

static char cd_letter(void)
{
    char c = (char)CharUpperA((LPSTR)(ULONG_PTR)(BYTE)g_root[0]);
    return g_root[1] == ':' && c >= 'A' && c <= 'Z' ? c : 'Z';
}

static BOOL is_cd(LPCSTR root)
{
    return root && (char)CharUpperA((LPSTR)(ULONG_PTR)(BYTE)root[0]) == cd_letter() && root[1] == ':';
}

static UINT WINAPI my_GetDriveTypeA(LPCSTR root)
{
    return is_cd(root) ? DRIVE_CDROM : real_GetDriveTypeA(root);
}

static BOOL WINAPI my_GetVolumeInformationA(LPCSTR root, LPSTR name, DWORD name_size, LPDWORD serial, LPDWORD max_len,
                                            LPDWORD flags, LPSTR fs, DWORD fs_size)
{
    if (!is_cd(root)) return real_GetVolumeInformationA(root, name, name_size, serial, max_len, flags, fs, fs_size);
    log_debug("CD check: %s passes for the disc", root);
    if (name) lstrcpynA(name, "BBLIT", name_size);
    if (serial) *serial = 0x0B0B0B0B;
    if (max_len) *max_len = 110;
    if (flags) *flags = FILE_READ_ONLY_VOLUME | FILE_CASE_PRESERVED_NAMES | FILE_UNICODE_ON_DISK;
    if (fs) lstrcpynA(fs, "CDFS", fs_size);
    return TRUE;
}

/* ---- window ---- */

static HWND (WINAPI *real_CreateWindowExA)(DWORD, LPCSTR, LPCSTR, DWORD, int, int, int, int, HWND, HMENU, HINSTANCE, LPVOID);
static BOOL (WINAPI *real_SetWindowPos)(HWND, HWND, int, int, int, int, UINT);

void monitor_rect(RECT *r)
{
    MONITORINFO mi = { sizeof mi };
    HMONITOR mon = g_hwnd ? MonitorFromWindow(g_hwnd, MONITOR_DEFAULTTOPRIMARY)
                          : MonitorFromPoint((POINT){ 0, 0 }, MONITOR_DEFAULTTOPRIMARY);
    GetMonitorInfoA(mon, &mi);
    *r = mi.rcMonitor;
}

/* where the window goes: the monitor (borderless) or the window centred on it, sized for its client area */
static void window_rect(DWORD style, DWORD ex, RECT *out)
{
    RECT m;
    monitor_rect(&m);
    if (g_set.borderless) {
        *out = m;
        return;
    }
    RECT r = { 0, 0, g_set.win_w, g_set.win_h };
    AdjustWindowRectEx(&r, style, FALSE, ex);
    int w = r.right - r.left, h = r.bottom - r.top;
    out->left = m.left + max(0, (m.right - m.left - w) / 2);
    out->top = m.top + max(0, (m.bottom - m.top - h) / 2);
    out->right = out->left + w;
    out->bottom = out->top + h;
}

static HWND WINAPI my_CreateWindowExA(DWORD ex, LPCSTR cls, LPCSTR title, DWORD style, int x, int y, int w, int h,
                                      HWND parent, HMENU menu, HINSTANCE inst, LPVOID param)
{
    if (HIWORD(cls) == 0 || lstrcmpA(cls, "BBLIT Game"))
        return real_CreateWindowExA(ex, cls, title, style, x, y, w, h, parent, menu, inst, param);
    screen_settings();
    if (g_set.borderless) {
        style = WS_POPUP | WS_VISIBLE | WS_CLIPSIBLINGS | WS_CLIPCHILDREN;
        ex = WS_EX_APPWINDOW;
    } else {
        style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_VISIBLE | WS_CLIPSIBLINGS | WS_CLIPCHILDREN;
        ex = WS_EX_APPWINDOW;
    }
    RECT r;
    window_rect(style, ex, &r);
    g_hwnd = real_CreateWindowExA(ex, cls, title, style, r.left, r.top, r.right - r.left, r.bottom - r.top, parent,
                                  menu, inst, param);
    log_line("window %p: %s %s, game resolution %dx%d", (void *)g_hwnd, g_set.borderless ? "borderless" : "window",
             fmt_rect(&r), g_set.width, g_set.height);
    if (g_set.borderless) ShowCursor(FALSE);
    return g_hwnd;
}

/* the game sizes its window for a client area of its resolution, at 0,0: we keep ours */
static BOOL WINAPI my_SetWindowPos(HWND hwnd, HWND after, int x, int y, int w, int h, UINT flags)
{
    if (hwnd && hwnd == g_hwnd && !(flags & SWP_NOSIZE)) {
        RECT r;
        window_rect(GetWindowLongA(hwnd, GWL_STYLE), GetWindowLongA(hwnd, GWL_EXSTYLE), &r);
        x = r.left, y = r.top, w = r.right - r.left, h = r.bottom - r.top;
        flags &= ~SWP_NOMOVE;
    }
    return real_SetWindowPos(hwnd, after, x, y, w, h, flags);
}

/* ---- renderer guard ----
   FUN_0040e820 makes the window and the renderer, at start and again after the game's options change (FUN_0040dda0);
   its first call is LoadStringA (returning to 0x40e84a). Whatever the options say, it gets ours: OpenGL (2), no
   exclusive full screen, our size (config.pc in memory: +0x04, +0x18, +0x10, +0x14). The software renderers would
   need a DirectDraw we do not provide. */

static int (WINAPI *real_LoadStringA)(HINSTANCE, UINT, LPSTR, int);

static int WINAPI my_LoadStringA(HINSTANCE inst, UINT id, LPSTR buf, int size)
{
    if ((DWORD)_ReturnAddress() == 0x40e84a) {
        screen_settings();
        int *cfg = (int *)0x9ca820;
        if (cfg[1] != 2 || cfg[6] != 0 || cfg[4] != g_set.width || cfg[5] != g_set.height)
            log_line("renderer %d, fullscreen %d, %dx%d asked: OpenGL in our window at %dx%d", cfg[1], cfg[6], cfg[4],
                     cfg[5], g_set.width, g_set.height);
        cfg[1] = 2;
        cfg[6] = 0;
        cfg[4] = g_set.width;
        cfg[5] = g_set.height;
    }
    return real_LoadStringA(inst, id, buf, size);
}

/* ---- timing ---- */

static BOOL (WINAPI *real_QueryPerformanceCounter)(LARGE_INTEGER *);
static LONGLONG g_qpf;

/* FUN_00406f00 waits for the next frame: loops on QueryPerformanceCounter(&now @7c95d8) until the frame's time
   (@7c95e8, 64-bit) */
#define WAIT_FN_LO 0x406f00
#define WAIT_FN_HI 0x407240
#define NOW_VAR ((LARGE_INTEGER *)0x7c95d8)
#define DUE_VAR ((LONGLONG *)0x7c95e8)

static BOOL WINAPI my_QueryPerformanceCounter(LARGE_INTEGER *t)
{
    BOOL ok = real_QueryPerformanceCounter(t);
    DWORD ret = (DWORD)_ReturnAddress();
    if (t == NOW_VAR && ret >= WAIT_FN_LO && ret < WAIT_FN_HI) {
        LONGLONG left = *DUE_VAR - t->QuadPart;
        /* Sleep(1) lasts 1 to 2 ms (timer at 1 ms): sleep while more than 2 ms are left, then let the loop spin */
        if (left > g_qpf / 500) {
            Sleep(1);
            ok = real_QueryPerformanceCounter(t);
        }
    }
    return ok;
}

/* ---- command line ----
   Without /B<level> the game starts at level 2, the PlayStation's language screen, which the PC disc does not have
   (LANGUAGE.BZE): the original configurator (BugsBunny.exe) always added " /b00", the title screen. */

static LPSTR (WINAPI *real_GetCommandLineA)(void);

static LPSTR WINAPI my_GetCommandLineA(void)
{
    static char line[4096];
    if (!line[0]) {
        const char *real = real_GetCommandLineA();
        if (strstr(real, "/B") || strstr(real, "/b")) lstrcpynA(line, real, sizeof line - 8);
        else snprintf(line, sizeof line, "%s /b00", real);
        log_line("command line: %s", line);
    }
    return line;
}

/* ---- focus ---- */

static HWND (WINAPI *real_GetForegroundWindow)(void);

/* the main loop runs the game only while its window is in front; otherwise it loops on the message queue */
static HWND WINAPI my_GetForegroundWindow(void)
{
    if (g_background_input) return g_hwnd;
    HWND fg = real_GetForegroundWindow();
    if (g_hwnd && fg != g_hwnd) MsgWaitForMultipleObjects(0, NULL, FALSE, 20, QS_ALLINPUT);
    return fg;
}

/* ---- keyboard (tests) ---- */

typedef struct { DWORD from, to; BYTE vk; BOOL down; } TestKey;
static TestKey g_keys[256];
static int g_nkeys;
static DWORD g_t0;

static BYTE vk_from_name(const char *n)
{
    static const struct { const char *name; BYTE vk; } names[] = {
        { "Enter", VK_RETURN }, { "Esc", VK_ESCAPE }, { "Space", VK_SPACE }, { "Tab", VK_TAB },
        { "Up", VK_UP }, { "Down", VK_DOWN }, { "Left", VK_LEFT }, { "Right", VK_RIGHT },
        { "Ctrl", VK_CONTROL }, { "Shift", VK_SHIFT }, { "Alt", VK_MENU }, { "Back", VK_BACK },
    };
    for (int i = 0; i < ARRAYSIZE(names); i++)
        if (!lstrcmpiA(n, names[i].name)) return names[i].vk;
    if ((n[0] == 'F' || n[0] == 'f') && n[1] >= '1' && n[1] <= '9') return (BYTE)(VK_F1 + atoi(n + 1) - 1);
    if (n[0] && !n[1]) return (BYTE)(ULONG_PTR)CharUpperA((LPSTR)(ULONG_PTR)(BYTE)n[0]);
    return 0;
}

/* BB_TEST_KEYS="8:Enter 12+3:Right ...": at 8 s press Enter (150 ms), at 12 s hold Right for 3 s */
static void parse_test_keys(void)
{
    char spec[4096];
    if (!GetEnvironmentVariableA("BB_TEST_KEYS", spec, sizeof spec)) return;
    for (char *tok = strtok(spec, " ;"); tok && g_nkeys < ARRAYSIZE(g_keys); tok = strtok(NULL, " ;")) {
        char *colon = strchr(tok, ':');
        if (!colon) continue;
        *colon = 0;
        double at = atof(tok), hold = 0.15;
        char *plus = strchr(tok, '+');
        if (plus) hold = atof(plus + 1);
        BYTE vk = vk_from_name(colon + 1);
        if (!vk) {
            log_line("BB_TEST_KEYS: unknown key %s", colon + 1);
            continue;
        }
        g_keys[g_nkeys++] = (TestKey){ (DWORD)(at * 1000), (DWORD)((at + hold) * 1000), vk, FALSE };
    }
    log_line("tests: %d scripted keys", g_nkeys);
}

static BOOL (WINAPI *real_GetKeyboardState)(PBYTE);

static BOOL WINAPI my_GetKeyboardState(PBYTE state)
{
    static unsigned calls;
    if (calls++ == 0) log_debug("keyboard: first read");
    BOOL ok = real_GetKeyboardState(state);
    if (g_background_input) memset(state, 0, 256);
    DWORD now = GetTickCount() - g_t0;
    for (int i = 0; i < g_nkeys; i++) {
        TestKey *k = &g_keys[i];
        BOOL down = now >= k->from && now < k->to;
        if (down) state[k->vk] |= 0x80;
        if (down != k->down && g_hwnd) {
            /* the window procedure may want the key too (menus, Esc) */
            UINT sc = MapVirtualKeyA(k->vk, MAPVK_VK_TO_VSC);
            PostMessageA(g_hwnd, down ? WM_KEYDOWN : WM_KEYUP, k->vk, 1 | sc << 16 | (down ? 0 : 0xC0000000));
            log_debug("test key %u %s", k->vk, down ? "down" : "up");
        }
        k->down = down;
    }
    return ok || g_background_input;
}

void hooks_install(HMODULE exe)
{
    g_t0 = GetTickCount();
    hook_iat(exe, "ADVAPI32.dll", "RegOpenKeyExA", my_RegOpenKeyExA, (void **)&real_RegOpenKeyExA);
    hook_iat(exe, "ADVAPI32.dll", "RegQueryValueExA", my_RegQueryValueExA, (void **)&real_RegQueryValueExA);
    hook_iat(exe, "ADVAPI32.dll", "RegCloseKey", my_RegCloseKey, (void **)&real_RegCloseKey);
    hook_iat(exe, "KERNEL32.dll", "GetDriveTypeA", my_GetDriveTypeA, (void **)&real_GetDriveTypeA);
    hook_iat(exe, "KERNEL32.dll", "GetVolumeInformationA", my_GetVolumeInformationA, (void **)&real_GetVolumeInformationA);
    hook_iat(exe, "KERNEL32.dll", "GetCommandLineA", my_GetCommandLineA, (void **)&real_GetCommandLineA);
    hook_iat(exe, "USER32.dll", "CreateWindowExA", my_CreateWindowExA, (void **)&real_CreateWindowExA);
    hook_iat(exe, "USER32.dll", "SetWindowPos", my_SetWindowPos, (void **)&real_SetWindowPos);
    hook_iat(exe, "USER32.dll", "GetForegroundWindow", my_GetForegroundWindow, (void **)&real_GetForegroundWindow);
    hook_iat(exe, "USER32.dll", "GetKeyboardState", my_GetKeyboardState, (void **)&real_GetKeyboardState);
    if (g_known_build) {
        hook_iat(exe, "USER32.dll", "LoadStringA", my_LoadStringA, (void **)&real_LoadStringA);
        LARGE_INTEGER f;
        QueryPerformanceFrequency(&f);
        g_qpf = f.QuadPart;
        timeBeginPeriod(1);
        hook_iat(exe, "KERNEL32.dll", "QueryPerformanceCounter", my_QueryPerformanceCounter,
                 (void **)&real_QueryPerformanceCounter);
    }
    parse_test_keys();
}
