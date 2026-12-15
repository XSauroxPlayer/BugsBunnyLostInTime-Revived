/* BugsBunny.exe, in the game folder: picks the language (the disc has six: the texts are all in the game's files and
   the voices in speeches\Speech0n.xa) and starts bin\bugs.exe. The choice goes to BugsBunnyRevived.ini ([game]
   language), where our ddraw.dll reads it; "remember" skips this window next time ([launcher] language).

   BugsBunny.exe [--lang en|fr|de|es|it|nl] [--ask] [game arguments...]
   --ask shows the window even when a language is remembered. Arguments it does not know go to the game. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shellapi.h>
#include <commctrl.h>

#define ID_LANG 100            /* ID_LANG + 0..5, in the game's order */
#define ID_REMEMBER 110
#define ID_WINDOW 111

static const char *const codes[] = { "en", "fr", "de", "es", "it", "nl" };
static const char *const names[] = { "English", "Français", "Deutsch", "Español", "Italiano", "Nederlands" };
/* the launcher's own words, in the system's language when it is one of the six */
static const char *const remember_text[] = {
    "Remember my choice", "Mémoriser mon choix", "Auswahl merken", "Recordar mi elección", "Ricorda la scelta",
    "Mijn keuze onthouden" };
static const char *const window_text[] = {
    "Play in a window", "Jouer dans une fenêtre", "Im Fenster spielen", "Jugar en una ventana", "Gioca in una finestra",
    "In een venster spelen" };

static char g_dir[MAX_PATH], g_ini[MAX_PATH];
static int g_choice = -1;
static BOOL g_remember, g_window;
static HFONT g_font, g_big;

static int lang_index(const char *code)
{
    for (int i = 0; i < ARRAYSIZE(codes); i++)
        if (!lstrcmpiA(code, codes[i])) return i;
    return -1;
}

static int system_lang(void)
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

static LRESULT CALLBACK wnd_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_COMMAND:
        if (LOWORD(wp) >= ID_LANG && LOWORD(wp) < ID_LANG + ARRAYSIZE(codes)) {
            g_choice = LOWORD(wp) - ID_LANG;
            g_remember = IsDlgButtonChecked(hwnd, ID_REMEMBER) == BST_CHECKED;
            g_window = IsDlgButtonChecked(hwnd, ID_WINDOW) == BST_CHECKED;
            DestroyWindow(hwnd);
        }
        return 0;
    case WM_CTLCOLORSTATIC:
        SetBkMode((HDC)wp, TRANSPARENT);
        return (LRESULT)GetSysColorBrush(COLOR_WINDOW);
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

/* the texts are UTF-8 (the source is compiled with /utf-8): made through the wide functions */
static HWND child(HWND parent, const WCHAR *cls, const char *text, DWORD style, int x, int y, int w, int h, int id,
                  HFONT font, UINT dpi)
{
    WCHAR wtext[128];
    MultiByteToWideChar(CP_UTF8, 0, text, -1, wtext, 128);
    HWND c = CreateWindowExW(0, cls, wtext, WS_CHILD | WS_VISIBLE | style, MulDiv(x, dpi, 96), MulDiv(y, dpi, 96),
                             MulDiv(w, dpi, 96), MulDiv(h, dpi, 96), parent, (HMENU)(INT_PTR)id, NULL, NULL);
    SendMessageW(c, WM_SETFONT, (WPARAM)font, FALSE);
    return c;
}

/* The window: six language buttons, "remember" and "window" boxes. Returns the language's index or -1. */
static int ask(HINSTANCE inst)
{
    INITCOMMONCONTROLSEX icc = { sizeof icc, ICC_STANDARD_CLASSES };
    InitCommonControlsEx(&icc);
    UINT dpi = GetDpiForSystem();
    NONCLIENTMETRICSW ncm = { sizeof ncm };
    SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, sizeof ncm, &ncm, 0);
    ncm.lfMessageFont.lfHeight = -MulDiv(10, dpi, 72);
    g_font = CreateFontIndirectW(&ncm.lfMessageFont);
    ncm.lfMessageFont.lfHeight = -MulDiv(12, dpi, 72);
    ncm.lfMessageFont.lfWeight = FW_SEMIBOLD;
    g_big = CreateFontIndirectW(&ncm.lfMessageFont);

    char exe[MAX_PATH];
    wsprintfA(exe, "%s\\bin\\bugs.exe", g_dir);
    HICON icon = ExtractIconA(inst, exe, 0);
    WNDCLASSEXW wc = { sizeof wc, 0, wnd_proc, 0, 0, inst, icon, LoadCursor(NULL, IDC_ARROW),
                       GetSysColorBrush(COLOR_WINDOW), NULL, L"BugsBunnyLauncher", icon };
    RegisterClassExW(&wc);
    DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
    RECT r = { 0, 0, MulDiv(480, dpi, 96), MulDiv(250, dpi, 96) };
    AdjustWindowRectExForDpi(&r, style, FALSE, 0, dpi);
    int w = r.right - r.left, h = r.bottom - r.top;
    HWND hwnd = CreateWindowExW(0, wc.lpszClassName, L"Bugs Bunny: Lost in Time", style,
                                (GetSystemMetrics(SM_CXSCREEN) - w) / 2, (GetSystemMetrics(SM_CYSCREEN) - h) / 2, w, h,
                                NULL, NULL, inst, NULL);
    int ui = system_lang();
    child(hwnd, L"STATIC", "Language · Langue · Sprache · Idioma · Lingua · Taal", SS_CENTER, 20, 16, 440, 24, 0,
          g_font, dpi);
    char last[8];
    GetPrivateProfileStringA("launcher", "last", codes[ui], last, sizeof last, g_ini);
    int focus = lang_index(last) < 0 ? ui : lang_index(last);
    HWND buttons[ARRAYSIZE(codes)];
    for (int i = 0; i < ARRAYSIZE(codes); i++)
        buttons[i] = child(hwnd, L"BUTTON", names[i], (i == focus ? BS_DEFPUSHBUTTON : BS_PUSHBUTTON) | WS_TABSTOP,
                           30 + (i % 3) * 145, 50 + (i / 3) * 56, 130, 44, ID_LANG + i, g_big, dpi);
    child(hwnd, L"BUTTON", remember_text[ui], BS_AUTOCHECKBOX | WS_TABSTOP, 40, 170, 400, 24, ID_REMEMBER, g_font, dpi);
    HWND win = child(hwnd, L"BUTTON", window_text[ui], BS_AUTOCHECKBOX | WS_TABSTOP, 40, 200, 400, 24, ID_WINDOW,
                     g_font, dpi);
    char mode[16];
    GetPrivateProfileStringA("display", "mode", "borderless", mode, sizeof mode, g_ini);
    SendMessageW(win, BM_SETCHECK, !lstrcmpiA(mode, "window") ? BST_CHECKED : BST_UNCHECKED, 0);
    SetFocus(buttons[focus]);
    ShowWindow(hwnd, SW_SHOWNORMAL);
    SetForegroundWindow(hwnd);

    MSG m;
    while (GetMessageW(&m, NULL, 0, 0) > 0) {
        if (IsDialogMessageW(hwnd, &m)) continue;
        TranslateMessage(&m);
        DispatchMessageW(&m);
    }
    if (g_choice >= 0) WritePrivateProfileStringA("display", "mode", g_window ? "window" : "borderless", g_ini);
    return g_choice;
}

int WINAPI WinMain(HINSTANCE inst, HINSTANCE prev, LPSTR cmd, int show)
{
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    GetModuleFileNameA(NULL, g_dir, MAX_PATH);
    char *slash = strrchr(g_dir, '\\');
    if (slash) *slash = 0;
    wsprintfA(g_ini, "%s\\BugsBunnyRevived.ini", g_dir);

    /* our options; the rest goes to the game */
    int lang = -1;
    BOOL force_ask = FALSE;
    char game_args[1024] = "";
    int argc;
    LPWSTR *argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    for (int i = 1; i < argc; i++) {
        char a[256];
        WideCharToMultiByte(CP_ACP, 0, argv[i], -1, a, sizeof a, NULL, NULL);
        if (!lstrcmpiA(a, "--lang") && i + 1 < argc) {
            WideCharToMultiByte(CP_ACP, 0, argv[++i], -1, a, sizeof a, NULL, NULL);
            lang = lang_index(a);
        } else if (!lstrcmpiA(a, "--ask")) {
            force_ask = TRUE;
        } else if (lstrlenA(game_args) + lstrlenA(a) + 2 < (int)sizeof game_args) {
            lstrcatA(game_args, " ");
            lstrcatA(game_args, a);
        }
    }
    LocalFree(argv);

    if (lang < 0 && !force_ask) {
        char saved[8];
        GetPrivateProfileStringA("launcher", "language", "ask", saved, sizeof saved, g_ini);
        lang = lang_index(saved);
    }
    if (lang < 0) {
        lang = ask(inst);
        if (lang < 0) return 0;
        WritePrivateProfileStringA("launcher", "last", codes[lang], g_ini);
        if (g_remember) WritePrivateProfileStringA("launcher", "language", codes[lang], g_ini);
    }
    WritePrivateProfileStringA("game", "language", codes[lang], g_ini);

    char exe[MAX_PATH], bin[MAX_PATH], line[MAX_PATH + 1100];
    wsprintfA(bin, "%s\\bin", g_dir);
    wsprintfA(exe, "%s\\bugs.exe", bin);
    wsprintfA(line, "\"%s\"%s", exe, game_args);
    STARTUPINFOA si = { sizeof si };
    PROCESS_INFORMATION pi;
    AllowSetForegroundWindow(ASFW_ANY);       /* the game window may take the front */
    if (!CreateProcessA(exe, line, NULL, NULL, FALSE, 0, NULL, bin, &si, &pi)) {
        char msg[MAX_PATH + 128];
        wsprintfA(msg, "Cannot start %s (error %lu).", exe, GetLastError());
        MessageBoxA(NULL, msg, "Bugs Bunny", MB_ICONERROR);
        return 1;
    }
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return 0;
}
