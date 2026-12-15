/* Tests: BB_MUTE=1 silences the game, for runs in the background while the user works on the PC. Sound effects,
   voices and music all go through DirectSound: every secondary buffer gets volume control and stays at the minimum,
   whatever the game sets. */
#define CINTERFACE
#include "bb.h"
#include <mmsystem.h>
#include <dsound.h>

static HRESULT (WINAPI *real_DirectSoundCreate)(LPCGUID, IDirectSound **, IUnknown *);
static HRESULT (WINAPI *real_CreateSoundBuffer)(IDirectSound *, LPCDSBUFFERDESC, IDirectSoundBuffer **, IUnknown *);
static HRESULT (WINAPI *real_SetVolume)(IDirectSoundBuffer *, LONG);

static void patch_slot(void **vtbl, int slot, void *repl, void **orig)
{
    if (vtbl[slot] == repl) return;
    DWORD old;
    VirtualProtect(&vtbl[slot], sizeof(void *), PAGE_READWRITE, &old);
    *orig = vtbl[slot];
    vtbl[slot] = repl;
    VirtualProtect(&vtbl[slot], sizeof(void *), old, &old);
}

static HRESULT WINAPI my_SetVolume(IDirectSoundBuffer *buf, LONG volume)
{
    return real_SetVolume(buf, DSBVOLUME_MIN);
}

static HRESULT WINAPI my_CreateSoundBuffer(IDirectSound *ds, LPCDSBUFFERDESC desc, IDirectSoundBuffer **out, IUnknown *outer)
{
    DSBUFFERDESC d = *desc;
    BOOL primary = (d.dwFlags & DSBCAPS_PRIMARYBUFFER) != 0;
    if (!primary) d.dwFlags |= DSBCAPS_CTRLVOLUME;
    HRESULT hr = real_CreateSoundBuffer(ds, &d, out, outer);
    if (SUCCEEDED(hr) && !primary && *out) {
        patch_slot((void **)(*out)->lpVtbl, 15, my_SetVolume, (void **)&real_SetVolume);
        real_SetVolume(*out, DSBVOLUME_MIN);
    }
    return hr;
}

static HRESULT WINAPI my_DirectSoundCreate(LPCGUID guid, IDirectSound **out, IUnknown *outer)
{
    HRESULT hr = real_DirectSoundCreate(guid, out, outer);
    if (SUCCEEDED(hr) && *out) patch_slot((void **)(*out)->lpVtbl, 3, my_CreateSoundBuffer, (void **)&real_CreateSoundBuffer);
    return hr;
}

void audio_install(HMODULE exe)
{
    char buf[8];
    if (!GetEnvironmentVariableA("BB_MUTE", buf, sizeof buf) || buf[0] != '1') return;
    log_line("tests: sound off (BB_MUTE)");
    hook_iat(exe, "DSOUND.dll", "DirectSoundCreate", my_DirectSoundCreate, (void **)&real_DirectSoundCreate);
}
