Bugs Bunny: Lost in Time - Revived
==================================

ENGLISH

Bugs Bunny: Lost in Time (1999, Behaviour Interactive / Infogrames) for PC, ready to play on Windows 10 and 11
from this folder: no installation, no CD, no registry keys, nothing written outside the folder.

Play
  Run BugsBunny.exe and pick the language: English, Francais, Deutsch, Espanol, Italiano or Nederlands (texts and
  voices). "Remember my choice" skips this window next time (to see it again: BugsBunny.exe --ask, or set
  [launcher] language=ask in BugsBunnyRevived.ini). "Play in a window" plays in a window instead of full screen.
  The game runs in a borderless full-screen window at the resolution of your monitor; on a wide monitor the 4:3
  picture sits in the middle with black bars at the sides.

Controls
  Arrow keys: move. Enter: confirm. The keys can be seen and changed in the game's options.
  A gamepad works too (DirectInput).

Settings: BugsBunnyRevived.ini
  [display] mode       borderless (default) or window
            width/height  window size for mode=window (0 = the largest 4:3 window that fits)
            aspect     4:3 (default, black bars on wide screens) or stretch (fills the screen)
            vsync      1 (default) or 0
  [game]    language   en, fr, de, es, it, nl (the launcher writes it)

What was fixed
  - The game needed its installer's registry key and the CD: both are answered inside the game's process.
  - It ran in exclusive full screen at low resolutions (512x384 by default): its OpenGL renderer now draws at your
    monitor's resolution in a borderless window, keeping the 4:3 picture.
  - At every start it switched the screen to a 16-bit mode only to test it: skipped (on Windows 10/11 it also made
    Windows record a compatibility fix for it).
  - It started at the PlayStation's language screen, missing on the PC disc, unless the old configurator was used.
  - It kept one CPU core at 100% between frames and when in the background: it now waits properly.

Saves and the game's settings stay in the bin folder (Savegame0-5.dat, Savedata.dat, config.pc).

Bugs Bunny: Lost in Time and its data belong to their rights holders. This project adds only a compatibility
layer (ddraw.dll), a launcher and settings. Source: https://github.com/XSauroxPlayer/BugsBunnyLostInTime-Revived

Support: https://ko-fi.com/xsauroxplayer


ITALIANO

Bugs Bunny: Lost in Time (1999, Behaviour Interactive / Infogrames) per PC, pronto da giocare su Windows 10 e 11
da questa cartella: niente installazione, niente CD, nessuna chiave di registro, nulla scritto fuori dalla
cartella.

Giocare
  Avvia BugsBunny.exe e scegli la lingua: English, Francais, Deutsch, Espanol, Italiano o Nederlands (testi e
  voci). "Ricorda la scelta" salta questa finestra le volte successive (per rivederla: BugsBunny.exe --ask, oppure
  [launcher] language=ask in BugsBunnyRevived.ini). "Gioca in una finestra" gioca in una finestra invece che a
  schermo intero. Il gioco gira a schermo intero in una finestra senza bordi alla risoluzione del monitor; su un
  monitor largo l'immagine 4:3 sta al centro con bande nere ai lati.

Comandi
  Frecce: movimento. Invio: conferma. I tasti si vedono e si cambiano nelle opzioni del gioco.
  Funziona anche un gamepad (DirectInput).

Impostazioni: BugsBunnyRevived.ini
  [display] mode       borderless (predefinito) oppure window
            width/height  dimensioni della finestra con mode=window (0 = la piu' grande finestra 4:3 che entra)
            aspect     4:3 (predefinito, bande nere sugli schermi larghi) oppure stretch (riempie lo schermo)
            vsync      1 (predefinito) oppure 0
  [game]    language   en, fr, de, es, it, nl (lo scrive il launcher)

Cosa e' stato sistemato
  - Il gioco voleva la chiave di registro del suo installer e il CD: a entrambi risponde la DLL, dentro il processo
    del gioco.
  - Girava a schermo intero esclusivo a basse risoluzioni (512x384 di base): ora il suo renderer OpenGL disegna
    alla risoluzione del monitor in una finestra senza bordi, mantenendo l'immagine 4:3.
  - A ogni avvio portava lo schermo a 16 bit solo per provarlo: saltato (su Windows 10/11 faceva anche registrare a
    Windows una correzione di compatibilita' per il gioco).
  - Partiva dalla schermata delle lingue della versione PlayStation, che sul disco PC non c'e', se non si usava il
    vecchio configuratore.
  - Teneva un core della CPU al 100% tra un fotogramma e l'altro e in secondo piano: ora attende come si deve.

I salvataggi e le impostazioni del gioco restano nella cartella bin (Savegame0-5.dat, Savedata.dat, config.pc).

Bugs Bunny: Lost in Time e i suoi dati appartengono ai rispettivi titolari dei diritti. Questo progetto aggiunge
solo uno strato di compatibilita' (ddraw.dll), un launcher e le impostazioni.
Sorgenti: https://github.com/XSauroxPlayer/BugsBunnyLostInTime-Revived

Supporto: https://ko-fi.com/xsauroxplayer
