# Bugs Bunny: Lost in Time Revived

*[Leggi in italiano](README.it.md)*

[![Support me on Ko-fi](https://ko-fi.com/img/githubbutton_sm.svg)](https://ko-fi.com/xsauroxplayer)

![The title screen at 1920x1440](docs/screenshot.png)

**Bugs Bunny: Lost in Time** (1999, Behaviour Interactive / Infogrames) for PC, running on Windows 10 and 11 from
a folder, in all six languages of its disc: English, French, German, Spanish, Italian and Dutch. The game wanted its
installer's registry key and the CD, started at a language screen that only the PlayStation version has unless its
configurator launched it, and ran in exclusive full screen at low resolutions. This project gives it a small
`ddraw.dll` that fixes all that from inside the game's process: the game draws with its own OpenGL renderer at the
resolution of your monitor.

The original executable (`bugs.exe`, 1999-10-12) is unchanged: the fix is one DLL next to it, a language launcher
and a settings file.

## Play

1. Download `BugsBunnyLostInTime-Revived.zip` from the [Releases](../../releases) page and unzip it.
2. Run `Bugs Bunny Lost in Time\BugsBunny.exe` and pick the language.

You don't need to install anything: the game needs no registry keys and writes nothing outside its folder. The game runs in
a borderless full-screen window at the size of your monitor; on a wide monitor the 4:3 picture sits in the middle.
Saved games and the game's own options stay in the `bin` folder, as before.

The launcher can remember the language (then it starts the game straight away: `BugsBunny.exe --ask` shows it
again) and can start the game in a window.

## What it fixes

- **No installation, no CD.** The game read its folder from its installer's registry key and looked for a CD-ROM
  labelled BBLIT at every start. Our DLL answers both inside the game's process; all the data (levels, voices of
  the six languages, music) is in the folder. The installer's `bugs.ini` is written as it did.
- **Language.** The game is picked by the launcher; the texts and the voices follow it. Without the old configurator
  the game started at the PlayStation's language screen, missing on the PC disc ("File not found:
  ..\BZE\LANGUAGE.BZE"): it now starts at the title, as the configurator made it do.
- **High resolution.** The OpenGL renderer draws at any size: it gets the monitor's, in a borderless window. The
  picture is 4:3 (the game stretches it to whatever size it gets): on wider screens it is drawn in the middle with
  black bars, or stretched if you prefer (`aspect=stretch`).
- **No display-mode switch.** At every start the game put the screen in exclusive mode and switched it to 16 bits,
  only to test it; on Windows 10 and 11 that also made Windows record a compatibility fix for the game in the
  registry. The test is skipped and the game never talks to the system's DirectDraw: our DLL answers the few
  DirectDraw calls the OpenGL renderer makes.
- **CPU.** The game waited for its next frame (it runs at 30 per second) and paused in the background by spinning
  on the clock: a core at 100%. It now sleeps: about 5% of a core.

## Settings

`BugsBunnyRevived.ini`, in the game folder. The game's own options (controls, sound) stay in its menus.

| Section | Key | Values (default first) | Effect |
| --- | --- | --- | --- |
| `[display]` | `mode` | `borderless`, `window` | full-screen borderless window, or a window |
| | `width`, `height` | `0`, a size | window size for `mode=window` (0: the largest 4:3 window that fits) |
| | `aspect` | `4:3`, `stretch` | 4:3 picture with black bars on wide screens, or stretched to fill |
| | `vsync` | `1`, `0` | wait for the monitor's refresh |
| `[game]` | `language` | `en`, `fr`, `de`, `es`, `it`, `nl` | written by the launcher; empty: the system's language |
| `[launcher]` | `language` | `ask`, a language | a language here skips the launcher's window |

## Building

You need the original PC disc (volume label `BBLIT`) as an ISO image, Python 3, Visual Studio 2022 with the C++
desktop tools and, for the release zip, 7-Zip.

```
python tools\build.py --iso <disc image>   :: makes game\ from the disc's Datas folder
build.bat                                  :: builds ddraw.dll, BugsBunny.exe, deskrun.exe and copies them to game\
powershell -ExecutionPolicy Bypass -File tools\make_dist.ps1 -Iso <disc image>   :: the release zip
```

`tools/is5cab.py` reads the installer's InstallShield 5 cabinet (where the per-language `bugs.ini` files are);
`tools/raw2iso.py` turns a raw `.mdf`/`.bin` image into an ISO.

## Testing

`tools/run_test.ps1` runs the game on a hidden desktop of its own (`tools/deskrun.c`): nothing shows on screen, the
sound is off and the real keyboard is not read; scripted keys (`-Keys "20:Enter 23:Right 52+3:Up"`) drive it. The
DLL saves the frames it shows to `game\shots` (read back from OpenGL) and logs to `game\bin\ddraw_log.txt`;
environment variables `BB_LOG_LEVEL`, `BB_SHOTS`, `BB_TEST_KEYS`, `BB_BACKGROUND_INPUT`, `BB_MUTE`. See
[NOTES.md](NOTES.md) for what was found in the game.

## License

MIT, see [LICENSE](LICENSE). Bugs Bunny: Lost in Time and its data belong to their rights holders.

## Support

If you enjoy this project, you can support my work on [Ko-fi](https://ko-fi.com/xsauroxplayer).
