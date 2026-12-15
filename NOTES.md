# Bugs Bunny: Lost in Time (PC, 1999): notes

Behaviour Interactive / Infogrames. PC disc, volume label `BBLIT` (our image: `iso/bblit_2001.iso`, a 2001 reprint,
MD5 958ac9cfd64a2c5385e44a93def04746). One disc for six languages. The other image we have
(`bugs_bunny_1999.mdf`) is the PlayStation version (SLES-01726): no use here.

## The disc

- `Datas/` holds the game ready to run: `bin/` (bugs.exe, hv3dfx.dll, config.pc, Savedata.dat, Savegame0-5.dat),
  `bze/` (levels, textures and texts of all languages; `*_0..5.bze` are per-language variants of some levels),
  `speeches/Speech00-05.xa` (voices, one file per language), `track/Track*.xa` (music), `data/default.bmp`.
- The installer (InstallShield 5, `Datas/data1.hdr/.cab`, readable with `tools/is5cab.py`) copied only `bin/` plus
  one of six `bugs.ini` (`Language=<n>\r\nFirstTime=1\r\nDLL=0\r\nCheckGDI=1\r\n`) and left the rest on the CD.
- `BugsBunny.exe` (root of Datas, MFC) is the autorun/configurator: it writes the registry, edits `bin\config.pc`
  and starts `bin\bugs.exe /b00` plus `/opengl`, `/soft8`, `/soft24`, `/DLL:hv3dfx.dll`, `/x`, `/y`, `/win`, `/full`.

## bugs.exe (PE timestamp 0x3803ae97, 1999-10-12)

Decompiled in `decomp/bugs/` (Ghidra headless, `tools/ghidra/ExportDecomp.java`).

- **Renderers**: software 8-bit DirectDraw (`pcrsoft8.c`), software RGB, OpenGL (`Pcrogl.c`), 3dfx Glide
  (`hv3dfx.dll`). config.pc +0x04 picks one (0 soft8, 1 soft RGB, 2 OpenGL); command line `/OPENGL`, `/OGL`, `/SOFT*`.
  The OpenGL renderer loads opengl32.dll itself and takes 360 functions with GetProcAddress (table at 0x468750,
  pointers at 0x7c6xxx..0x7c9xxx). It transforms vertices itself (base 512x240, scale factors in FUN_0040d200) and
  draws with glOrtho(-w/2, w/2, -h/2, h/2); glViewport(0, 0, w, h) is called once, in the GL set-up (FUN_0040db50).
  Frames are presented in WM_PAINT (window procedure 0x40e2d0): the render function, then `wglSwapBuffers`
  (pointer 0x7c9490), GDI32 SwapBuffers only if that fails.
- **Resolution**: any. config.pc +0x10/+0x14 (in memory 0x9ca830/0x9ca834), or `/X<w> /Y<h>`. The picture is
  stretched to that size (x and y scaled separately): a 16:9 size squashes it.
- **config.pc** (128 bytes, loaded to 0x9ca820, must start with 0x10): +0x04 renderer, +0x08 language, +0x10 width,
  +0x14 height, +0x18 fullscreen; then volumes, key map (DirectInput scan codes at +0x3c..), joystick.
- **Language**: config.pc +0x08: 0 en, 1 fr, 2 de, 3 es, 4 it, 5 nl (string tables 0x45f2b8.., voices
  `Speech%02d.xa`). Checked on the title menu in all six.
- **Start level**: `/B<nn>` (2 digits). Without it the game starts at level 2, the PlayStation's language screen,
  `LANGUAGE.BZE`, which the PC disc does not have ("File non trovato: ..\BZE\LANGUAGE.BZE"). The configurator always
  passed `/b00` (title).
- **Registry**: HKCU `Software\Infogrames\Bugs Bunny Lost In Time`, value `installation path` (the game does
  `chdir(<path>\bin)`; without the key it quits). `Language` is written by the configurator but not read by bugs.exe.
- **CD check**: at start it looks for a CD-ROM drive (GetDriveTypeA == 5) labelled BBLIT; without it, "insert the
  CD" with Retry/Cancel. Files are opened relative to bin (`..\bze\...`); when one is missing it tries
  `<cd>:\Datas\...` (FUN_004056c0/FUN_00405760).
- **Display-mode probe** (FUN_0040d740, each time the window is made): takes the screen in exclusive mode and sets
  the game's resolution at 16 bits, then gives it back; the result is not used. Through the system ddraw.dll this
  makes Windows record the game for the `DWM8And16BitMitigation` compatibility layer (HKCU and HKLM
  `AppCompatFlags\Layers`). Patched out (`xor eax,eax; ret`).
- **DirectDraw use with OpenGL**: DirectDrawEnumerateA; per device DirectDrawCreate, GetCaps, EnumDisplayModes
  (up to 128 modes stored), QueryInterface(IID_IDirect3D) and EnumDevices without checking the result; the probe
  above; FUN_0040d8b0 (exclusive full screen: SetCooperativeLevel, SetDisplayMode) only with fullscreen=1.
- **Timing**: fixed 30 frames per second (QueryPerformanceFrequency / 30), frame skipping; waits for the next frame
  by spinning on QueryPerformanceCounter (FUN_00406f00, due time at 0x7c95e8). Out of focus the main loop only
  pumps messages (GetForegroundWindow check), also spinning.
- **Input**: keyboard with GetKeyboardState, mapped to a DIK-indexed array at 0x9ca8c0 (Enter = state[VK_RETURN]);
  joystick with DirectInput (CoCreateInstance, non-exclusive background). No mouse.
- **Sound**: DirectSound (DirectSoundCreate), XA streams for voices and music.
- Window class `BBLIT Game`; WS_POPUP|WS_CAPTION window sized for a client area of the resolution, then moved to 0,0.

## The port

Our `ddraw.dll` in `bin\` (bugs.exe imports DDRAW.dll), no change to bugs.exe on disk:

- our DirectDraw object (main.c): answers the calls above, so the system ddraw.dll is never loaded (no registry
  entries for DirectDraw/Direct3D, no compatibility layer);
- registry (installation path) and CD (the game folder's drive passes for BBLIT) answered in-process (hooks.c);
- `/b00` added to the command line when no `/B` is given;
- config.pc: renderer 2, language, fullscreen 0; the size is set in memory when the game enumerates the displays;
  bugs.ini written as the installer did;
- window: borderless on the monitor, or a centred window; 4:3 picture in the middle (glViewport moved, bars cleared
  before wglSwapBuffers) or stretched;
- the frame wait sleeps (Sleep(1) while more than 2 ms are left, timer at 1 ms): ~5% of one core instead of 100%;
- out of focus the loop waits on messages (20 ms) instead of spinning;
- tests: BB_SHOTS (frames read back with glReadPixels before wglSwapBuffers), BB_TEST_KEYS, BB_BACKGROUND_INPUT,
  BB_MUTE, BB_LOG_LEVEL; watchdog sampling the main thread every 5 s at log level 2.

What Windows still records by itself (any program does): DirectInput's `MostRecentApplication` (HKCU, from the
joystick code), the audio policy store entry for the executable, the Compatibility Assistant's list of run programs.

## Testing

`tools/run_test.ps1` runs the game on a hidden desktop (`tools/deskrun.c`): no window on screen, muted, scripted
keys. OpenGL renders there (NVIDIA). Note: while the monitor sleeps, Windows reports an 800x600 screen to everybody;
a borderless test then runs at 800x600.
