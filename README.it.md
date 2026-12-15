# Bugs Bunny: Lost in Time Revived

*[Read in English](README.md)*

[![Support me on Ko-fi](https://ko-fi.com/img/githubbutton_sm.svg)](https://ko-fi.com/xsauroxplayer)

![La schermata del titolo a 1920x1440](docs/screenshot.png)

**Bugs Bunny: Lost in Time** (1999, Behaviour Interactive / Infogrames) per PC, funzionante su Windows 10 e 11 da
una cartella, in tutte le sei lingue del suo disco: inglese, francese, tedesco, spagnolo, italiano e olandese. Il
gioco voleva la chiave di registro del suo installer e il CD, partiva da una schermata delle lingue che esiste solo
nella versione PlayStation se non lo avviava il suo configuratore, e girava a schermo intero esclusivo a basse
risoluzioni. Questo progetto gli affianca una piccola `ddraw.dll` che sistema tutto dall'interno del processo del
gioco: il gioco disegna con il suo renderer OpenGL alla risoluzione del monitor.

L'eseguibile originale (`bugs.exe`, 12-10-1999) non è modificato: la correzione è una DLL accanto a lui, un launcher
per la lingua e un file di impostazioni.

## Giocare

1. Scarica `BugsBunnyLostInTime-Revived.zip` dalla pagina [Releases](../../releases) ed estrailo.
2. Avvia `Bugs Bunny Lost in Time\BugsBunny.exe` e scegli la lingua.

Non serve installare nulla: il gioco non ha bisogno di chiavi di registro e non scrive nulla fuori dalla sua cartella. Il gioco gira in una
finestra senza bordi a schermo intero, alla dimensione del monitor; su un monitor largo l'immagine 4:3 sta al
centro. I salvataggi e le opzioni del gioco restano nella cartella `bin`, come prima.

Il launcher può ricordare la lingua (allora avvia subito il gioco: `BugsBunny.exe --ask` lo mostra di nuovo) e può
avviare il gioco in una finestra.

## Cosa sistema

- **Niente installazione, niente CD.** Il gioco leggeva la sua cartella dalla chiave di registro dell'installer e a
  ogni avvio cercava un CD-ROM con etichetta BBLIT. La nostra DLL risponde a entrambi dentro il processo del gioco;
  tutti i dati (livelli, voci delle sei lingue, musica) sono nella cartella. Il `bugs.ini` dell'installer viene
  scritto come faceva lui.
- **Lingua.** La sceglie il launcher; testi e voci la seguono. Senza il vecchio configuratore il gioco partiva dalla
  schermata delle lingue della versione PlayStation, che sul disco PC non c'è ("File non trovato:
  ..\BZE\LANGUAGE.BZE"): ora parte dal titolo, come gli faceva fare il configuratore.
- **Alta risoluzione.** Il renderer OpenGL disegna a qualunque dimensione: riceve quella del monitor, in una
  finestra senza bordi. L'immagine è 4:3 (il gioco la stira a qualunque dimensione riceva): sugli schermi più larghi
  è disegnata al centro con bande nere, oppure stirata se preferisci (`aspect=stretch`).
- **Nessun cambio di risoluzione.** A ogni avvio il gioco prendeva lo schermo in modo esclusivo e lo portava a 16
  bit, solo per provarlo; su Windows 10 e 11 questo faceva anche registrare a Windows una correzione di
  compatibilità per il gioco nel registro. La prova è saltata e il gioco non parla mai col DirectDraw di sistema: la
  nostra DLL risponde alle poche chiamate DirectDraw del renderer OpenGL.
- **CPU.** Il gioco aspettava il fotogramma successivo (va a 30 al secondo) e restava in pausa in secondo piano
  girando a vuoto sull'orologio: un core al 100%. Ora dorme: circa il 5% di un core.

## Impostazioni

`BugsBunnyRevived.ini`, nella cartella del gioco. Le opzioni del gioco (comandi, audio) restano nei suoi menu.

| Sezione | Chiave | Valori (predefinito per primo) | Effetto |
| --- | --- | --- | --- |
| `[display]` | `mode` | `borderless`, `window` | finestra senza bordi a schermo intero, oppure una finestra |
| | `width`, `height` | `0`, una dimensione | dimensione della finestra con `mode=window` (0: la più grande finestra 4:3 che entra) |
| | `aspect` | `4:3`, `stretch` | immagine 4:3 con bande nere sugli schermi larghi, oppure stirata a riempire |
| | `vsync` | `1`, `0` | attende il refresh del monitor |
| `[game]` | `language` | `en`, `fr`, `de`, `es`, `it`, `nl` | lo scrive il launcher; vuoto: la lingua del sistema |
| `[launcher]` | `language` | `ask`, una lingua | una lingua qui salta la finestra del launcher |

## Compilazione

Servono il disco PC originale (etichetta `BBLIT`) come immagine ISO, Python 3, Visual Studio 2022 con gli strumenti
C++ per desktop e, per lo zip della release, 7-Zip.

```
python tools\build.py --iso <immagine del disco>   :: crea game\ dalla cartella Datas del disco
build.bat                                          :: compila ddraw.dll, BugsBunny.exe, deskrun.exe e li copia in game\
powershell -ExecutionPolicy Bypass -File tools\make_dist.ps1 -Iso <immagine del disco>   :: lo zip della release
```

`tools/is5cab.py` legge il cabinet InstallShield 5 dell'installer (dove sono i `bugs.ini` delle varie lingue);
`tools/raw2iso.py` trasforma un'immagine grezza `.mdf`/`.bin` in ISO.

## Test

`tools/run_test.ps1` avvia il gioco su un desktop nascosto tutto suo (`tools/deskrun.c`): sullo schermo non appare
nulla, l'audio è spento e la tastiera vera non viene letta; lo guidano tasti programmati
(`-Keys "20:Enter 23:Right 52+3:Up"`). La DLL salva i fotogrammi che mostra in `game\shots` (riletti da OpenGL) e
scrive il log in `game\bin\ddraw_log.txt`; variabili d'ambiente `BB_LOG_LEVEL`, `BB_SHOTS`, `BB_TEST_KEYS`,
`BB_BACKGROUND_INPUT`, `BB_MUTE`. In [NOTES.md](NOTES.md) quello che si è scoperto sul gioco (in inglese).

## Licenza

MIT, vedi [LICENSE](LICENSE). Bugs Bunny: Lost in Time e i suoi dati appartengono ai rispettivi titolari dei diritti.

## Supporto

Se ti piace questo progetto, puoi sostenere il mio lavoro su [Ko-fi](https://ko-fi.com/xsauroxplayer).
