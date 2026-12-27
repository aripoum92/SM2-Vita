# SM2 Vita

Play **your own PS2 disc** of *Spider-Man 2* (Treyarch, 2004) on **PS Vita**. — [Français](README.md)

SM2 Vita is an engine written from scratch in C++17. It reads the files of your disc while you play: city, characters, missions, sounds and movies
all come from there.

**There is no game here, and no ready-made package either.** This repository holds the code and one build program. You bring your disc, run one
command on your computer (Mac, Windows or Linux), and it makes the files to copy to your console, on your own machine.

A free hobby project, not affiliated with Marvel, Activision, Treyarch or Sony.

## 1. What you need

| | |
|---|---|
| **The game** | your PS2 disc of Spider-Man 2. Only **SLES-52372** (Europe, PAL) has been tested |
| **The console** | a PS Vita with HENkaku or h-encore, [VitaShell](https://github.com/TheOfficialFloW/VitaShell), and `libshacccg.suprx`, installed by [ShaRKBR33D](https://github.com/Rinnegatamante/ShaRKBR33D). 1.5 GB free |
| **The computer** | a DVD drive, an Internet connection the first time, 4 GB free besides the disc image |
| **Python 3.8 or later** | Mac: `xcode-select --install` · Windows: `winget install Python.Python.3.12` · Linux: usually there already |
| **ffmpeg** (for the movies) | Mac: `brew install ffmpeg` · Windows: `winget install Gyan.FFmpeg` · Linux: `sudo apt install ffmpeg` |

Without ffmpeg everything else is still made, and the game plays without its movies. The compiler and libraries are downloaded, checked and kept in
`build/`; nothing else on your computer is changed.

Get this repository with the green "Code" button, "Download ZIP", or with `git clone`. On Windows, use a short folder name without spaces or
accents, such as `C:\sm2vita`.

## 2. Dump your disc

Put a complete image of the DVD (3 to 4 GB) in the `Jeu/` folder. Any file name will do.

- **Mac:** Disk Utility, select the disc, File → New Image, format **DVD/CD Master**; put the `.cdr` file in `Jeu/`.
- **Windows:** [ImgBurn](https://www.imgburn.com), *Create image file from disc*, to `Jeu\disc.iso`.
- **Linux:** `mkdir -p Jeu && dd if=/dev/sr0 of=Jeu/disc.iso bs=2M status=progress`

## 3. Build

| System | Easiest | Or in a terminal, from the project folder |
|---|---|---|
| **Mac** | double-click `construire.command` (if refused: right click, Open) | `python3 construire.py` |
| **Windows** | double-click `construire.bat` | `py construire.py` |
| **Linux** | | `python3 construire.py` |

It checks the disc, copies the game files, prepares sounds and movies, fetches a pinned VitaSDK and five libraries from their authors, and compiles
the program. Count 15 to 40 minutes the first time. Stop and run again whenever you like: finished steps are not redone.

Useful options: `--verifier` (only report what is missing), `--langue EN` (game text: FR, EN, DE, ES, IT), `--voix DE` (voices, among those on the
disc), `--sans-films` (no movies), `--sans-sons` (no sound), `--programme` (program only, no disc needed), `--english` (messages in English).
Menus and hints added by this project are in French only for now.

## 4. Copy to the Vita

Everything is in `pour_la_vita/`:

1. Copy the **`sm2vita` folder** into `ux0:data/`. You must end up with `ux0:data/sm2vita/AMALGA.PAK`.
2. Copy **`sm2vita.vpk`** anywhere on the console and install it with VitaShell.

**These files come from your disc: keep them to yourself.** Even the `vpk` carries pictures from it. If a friend wants to play, send them the address
of this repository.

## Controls

| Control | Action |
|---|---|
| Left stick, right stick | move, look |
| Cross | jump; hold to charge the jump |
| R | web. Easy swinging: hold, then release or jump. Normal: press to shoot the line, Cross to let go |
| L | sprint, and more push at the end of a swing |
| Hold Circle while moving into a wall | stick to it; Circle again with the stick at rest to let go; Cross to jump off |
| Square, Circle, Triangle | hit, dodge, web an opponent |
| Square near someone, a marker or a counter | talk, read the hint, start the race, buy |
| Up | spider reflexes, while the blue gauge lasts |
| Down | the chapter's task list |
| Select | zoom the mini-map |
| Start | pause: map, goals, options, costumes, save, retry; also skips a scene or a movie |
| Rear pad, double tap on the left / right | show or hide the button help / the frame counter |

## State of the port

| Part | State |
|---|---|
| City, swinging, walls, combat, weapons, story missions, helping people, pizzas, races, arenas, arcade, shops, hideouts, costumes, saves, movies, voices, music | done |
| Story missions, first to last | played to the end by an automatic hero on a PC; not all finished by hand on the console yet |
| Combat | health, damage of every move, weapons and group rules are read from your disc; hit chances, bursts and the big opponents' decisions are ours |
| Effects | the disc's own 145 particle systems, thinned out when they would cover too much of the screen |
| `construire.py` | run on Linux (x86-64 and ARM) and under Wine; not yet on a real Mac or Windows machine |

The menus we added are in French; the game's own texts follow the language you build with.

## Contributors

- [aripoum92](https://github.com/aripoum92): the project, its direction, testing on the console
- [Claude Code](https://claude.com/claude-code) (Anthropic): much of the code, tools and documentation

## More

The [French README](README.md) has more details, the checks to run before contributing and a troubleshooting list.
What may and may not be shared: [MENTIONS.md](MENTIONS.md). Code licence: [MIT](LICENSE).
