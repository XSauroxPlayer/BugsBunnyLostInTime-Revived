/* The game's OpenGL renderer loads opengl32.dll itself and takes its 360 functions with GetProcAddress (table at
   0x468750); it presents each frame in WM_PAINT with wglSwapBuffers (GDI32 SwapBuffers only if that fails).
   Our GetProcAddress hands it our versions of the few we need. Here:
   - 4:3 in a wider window: the game draws for the size it is given (config.pc) and sets its viewport once
     (glViewport(0, 0, w, h)); it transforms its vertices itself, so moving that viewport to the window's middle is
     all it takes; the bars around it are cleared to black before each frame is shown;
   - vsync (wglSwapIntervalEXT);
   - tests, BB_SHOTS=<seconds>: the frame is saved to shots\ in the game folder every so many seconds (read back
     from the back buffer, so it works on a hidden desktop too). */
#include "bb.h"
#include <stdio.h>
#include <stdlib.h>

#define GL_PACK_ALIGNMENT 0x0D05
#define GL_BGR_EXT 0x80E0
#define GL_UNSIGNED_BYTE 0x1401
#define GL_RENDERER 0x1F01
#define GL_VERSION 0x1F02
#define GL_SCISSOR_TEST 0x0C11
#define GL_SCISSOR_BOX 0x0C10
#define GL_COLOR_CLEAR_VALUE 0x0C22
#define GL_COLOR_BUFFER_BIT 0x4000

static BOOL (WINAPI *real_SwapBuffers)(HDC);
static BOOL (WINAPI *real_wglSwapBuffers)(HDC);
static void (WINAPI *real_glViewport)(int, int, int, int);
static FARPROC (WINAPI *real_GetProcAddress)(HMODULE, LPCSTR);
static DWORD g_shot_every, g_next_shot;
static unsigned g_frames;

static FARPROC gl_proc(const char *name)
{
    HMODULE gl = GetModuleHandleA("opengl32.dll");
    FARPROC p = gl ? GetProcAddress(gl, name) : NULL;
    if (!p && gl) {
        PROC (WINAPI *get)(LPCSTR) = (void *)GetProcAddress(gl, "wglGetProcAddress");
        if (get) p = (FARPROC)get(name);
    }
    return p;
}

static void save_shot(HDC dc)
{
    void (WINAPI *ReadPixels)(int, int, int, int, unsigned, unsigned, void *) = (void *)gl_proc("glReadPixels");
    void (WINAPI *PixelStorei)(unsigned, int) = (void *)gl_proc("glPixelStorei");
    RECT r;
    HWND hwnd = WindowFromDC(dc);
    if (!ReadPixels || !PixelStorei || !hwnd || !GetClientRect(hwnd, &r)) return;
    int w = r.right, h = r.bottom, stride = (w * 3 + 3) & ~3;
    BYTE *bits = malloc((size_t)stride * h);
    if (!bits) return;
    PixelStorei(GL_PACK_ALIGNMENT, 4);
    ReadPixels(0, 0, w, h, GL_BGR_EXT, GL_UNSIGNED_BYTE, bits);   /* bottom-up rows, as a BMP keeps them */
    char path[MAX_PATH];
    snprintf(path, sizeof path, "%sshots", g_root);
    CreateDirectoryA(path, NULL);
    snprintf(path, sizeof path, "%sshots\\shot_%06lu.bmp", g_root, (unsigned long)log_ms());
    FILE *f = fopen(path, "wb");
    if (f) {
        BITMAPINFOHEADER bi = { sizeof bi, w, h, 1, 24, BI_RGB };
        BITMAPFILEHEADER fh = { 0x4D42, sizeof fh + sizeof bi + stride * h, 0, 0, sizeof fh + sizeof bi };
        fwrite(&fh, sizeof fh, 1, f);
        fwrite(&bi, sizeof bi, 1, f);
        fwrite(bits, 1, (size_t)stride * h, f);
        fclose(f);
        log_debug("shot %s (frame %u)", path, g_frames);
    }
    free(bits);
}

static void WINAPI my_glViewport(int x, int y, int w, int h)
{
    real_glViewport(x + g_set.ox, y + g_set.oy, w, h);
}

/* black bars around the 4:3 picture (the game clears the whole window, in its own colour) */
static void clear_bars(void)
{
    static void (WINAPI *Scissor)(int, int, int, int), (WINAPI *Enable)(unsigned), (WINAPI *Disable)(unsigned),
        (WINAPI *ClearColor)(float, float, float, float), (WINAPI *Clear)(unsigned),
        (WINAPI *GetIntegerv)(unsigned, int *), (WINAPI *GetFloatv)(unsigned, float *);
    static unsigned char (WINAPI *IsEnabled)(unsigned);
    if (!Scissor) {
        Scissor = (void *)gl_proc("glScissor");
        Enable = (void *)gl_proc("glEnable");
        Disable = (void *)gl_proc("glDisable");
        ClearColor = (void *)gl_proc("glClearColor");
        Clear = (void *)gl_proc("glClear");
        GetIntegerv = (void *)gl_proc("glGetIntegerv");
        GetFloatv = (void *)gl_proc("glGetFloatv");
        IsEnabled = (void *)gl_proc("glIsEnabled");
        if (!Scissor || !Enable || !Disable || !ClearColor || !Clear || !GetIntegerv || !GetFloatv || !IsEnabled) {
            Scissor = NULL;
            return;
        }
    }
    int box[4];
    float color[4];
    unsigned char on = IsEnabled(GL_SCISSOR_TEST);
    GetIntegerv(GL_SCISSOR_BOX, box);
    GetFloatv(GL_COLOR_CLEAR_VALUE, color);
    Enable(GL_SCISSOR_TEST);
    ClearColor(0, 0, 0, 1);
    int w = g_set.win_w, h = g_set.win_h, x0 = g_set.ox, y0 = g_set.oy, x1 = x0 + g_set.width, y1 = y0 + g_set.height;
    if (x0 > 0) {
        Scissor(0, 0, x0, h);
        Clear(GL_COLOR_BUFFER_BIT);
        Scissor(x1, 0, w - x1, h);
        Clear(GL_COLOR_BUFFER_BIT);
    }
    if (y0 > 0) {
        Scissor(0, 0, w, y0);
        Clear(GL_COLOR_BUFFER_BIT);
        Scissor(0, y1, w, h - y1);
        Clear(GL_COLOR_BUFFER_BIT);
    }
    ClearColor(color[0], color[1], color[2], color[3]);
    Scissor(box[0], box[1], box[2], box[3]);
    if (!on) Disable(GL_SCISSOR_TEST);
}

static void before_present(HDC dc)
{
    if (g_set.ox > 0 || g_set.oy > 0) clear_bars();
    if (g_frames++ == 0) {
        const char *(WINAPI *GetString)(unsigned) = (void *)gl_proc("glGetString");
        if (GetString) log_line("OpenGL: %s, %s", GetString(GL_RENDERER), GetString(GL_VERSION));
        BOOL (WINAPI *SwapInterval)(int) = (void *)gl_proc("wglSwapIntervalEXT");
        if (SwapInterval) SwapInterval(g_set.vsync ? 1 : 0);
        else log_line("no wglSwapIntervalEXT: vsync as the driver sets it");
    }
    if (g_shot_every && GetTickCount() >= g_next_shot) {
        g_next_shot = GetTickCount() + g_shot_every;
        save_shot(dc);
    }
}

static BOOL WINAPI my_wglSwapBuffers(HDC dc)
{
    before_present(dc);
    return real_wglSwapBuffers(dc);
}

static BOOL WINAPI my_SwapBuffers(HDC dc)
{
    before_present(dc);
    return real_SwapBuffers(dc);
}

static FARPROC WINAPI my_GetProcAddress(HMODULE mod, LPCSTR name)
{
    FARPROC p = real_GetProcAddress(mod, name);
    if (!p || !HIWORD(name)) return p;
    if (!strcmp(name, "wglSwapBuffers")) {
        real_wglSwapBuffers = (void *)p;
        return (FARPROC)my_wglSwapBuffers;
    }
    if (!strcmp(name, "glViewport")) {
        real_glViewport = (void *)p;
        return (FARPROC)my_glViewport;
    }
    return p;
}

void gl_install(HMODULE exe)
{
    char buf[16];
    if (GetEnvironmentVariableA("BB_SHOTS", buf, sizeof buf)) g_shot_every = (DWORD)(atof(buf) * 1000);
    hook_iat(exe, "GDI32.dll", "SwapBuffers", my_SwapBuffers, (void **)&real_SwapBuffers);
    hook_iat(exe, "KERNEL32.dll", "GetProcAddress", my_GetProcAddress, (void **)&real_GetProcAddress);
}
