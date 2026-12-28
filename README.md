<div align="center">
  <img src="docs/logo.svg" alt="SM2 Vita logo" width="260">

  # SM2 Vita

  **Play Spider-Man 2 (PS2, 2004) on your PS Vita, with your own copy of the game.**

  English · [Français](README.fr.md)
</div>

Hi! The goal of this project is simple: play Spider-Man 2, the PS2 version, on the PS Vita, with a game as close as possible to the original and
as smooth as possible. I own the DVD and I wanted to play it on my Vita OLED, so that's how it started.

It's not an emulator. It's a new engine, made for this project, that reads the city, the characters, the missions, the sounds and the movies
directly from the files of your disc.

> **To be very clear: the game is not in here, and there is no vpk either.**
> You come with your own copy of the game, you launch the program, and it does all the rest on your computer (Mac, Windows or Linux).

## How it works

1. [Get your Vita and your computer ready](#1-what-you-need)
2. [Copy your disc to your computer](#2-copy-your-disc)
3. [Launch the program](#3-launch-the-program)
4. [Copy the result to your Vita](#4-copy-everything-to-your-vita)

The first time takes 15 to 40 minutes, and most of it is just waiting.

## 1. What you need

**The game**
- Your PS2 disc of Spider-Man 2. I only tested the European version, **SLES-52372** (the number is on the spine of the box). With another one I
  can't promise anything.

**On the Vita**
- HENkaku or h-encore
- [VitaShell](https://github.com/TheOfficialFloW/VitaShell)
- `libshacccg.suprx`, which [ShaRKBR33D](https://github.com/Rinnegatamante/ShaRKBR33D) installs for you
- 1.5 GB of free space

**On the computer**
- A DVD drive
- An Internet connection (the first time only)
- 4 GB of free space, on top of the copy of your disc
- Python and ffmpeg:

| | Python 3.8 or later | ffmpeg (only for the movies) |
|---|---|---|
| **Mac** | `xcode-select --install` | `brew install ffmpeg` |
| **Windows** | `winget install Python.Python.3.12` | `winget install Gyan.FFmpeg` |
| **Linux** | usually already there | `sudo apt install ffmpeg` |

Without ffmpeg you can still play, you just won't have the movies.

**And of course, this project:** green **Code** button at the top of the page, then **Download ZIP**, and unzip it. On Windows, put it in a folder
with a short name and no spaces, like `C:\sm2vita`.

## 2. Copy your disc

You need a full copy of the DVD in one file (3 to 4 GB). In the project folder, create a folder named `Jeu` and put the file in it. The name of
the file doesn't matter.

**Mac:** open Disk Utility, click on the disc on the left, then File → New Image. Choose the **DVD/CD Master** format. You get a `.cdr` file.

**Windows:** with [ImgBurn](https://www.imgburn.com), choose *Create image file from disc*. You get an `.iso` file.

**Linux:** from the project folder:

```sh
mkdir -p Jeu && dd if=/dev/sr0 of=Jeu/disc.iso bs=2M status=progress
```

## 3. Launch the program

| | The easy way | In a terminal, from the project folder |
|---|---|---|
| **Mac** | double-click `construire.command` | `python3 construire.py` |
| **Windows** | double-click `construire.bat` | `py construire.py` |
| **Linux** | | `python3 construire.py` |

If your Mac refuses the double-click, use the terminal command, it does exactly the same thing.

Then you let it run. It checks your disc, prepares the sounds and the movies, downloads what it needs and builds the game for the Vita. If
something is missing, it tells you what and how to get it. You can stop and launch it again whenever you want, it doesn't redo what is already done.

The names are in French because the project was made in French, so here is what they mean: `construire` = build, `Jeu` = game, `pour_la_vita` = for the Vita.

<details>
<summary><b>Options</b> (choose the language, skip the movies...)</summary>

Add them at the end of the terminal command, for example `python3 construire.py --langue EN`.

| Option | What it does |
|---|---|
| `--langue EN` | language of the game texts: EN, FR, DE, ES or IT. Without it, the one of your computer |
| `--voix DE` | language of the voices, if it is on your disc |
| `--verifier` | only tells you what is ready and what is missing |
| `--sans-films` | no movies |
| `--sans-sons` | no sound at all |
| `--refaire` | does the disc files again from the start |
| `--english` | messages of the program in English |
| `PATH/disc.iso` | uses a disc copy that is not in `Jeu` |

The menus I added are only in French for now, whatever language you choose.

</details>

## 4. Copy everything to your Vita

When it's done, everything is in the `pour_la_vita` folder:

1. Connect your Vita: in VitaShell, press **Select** to open the USB or FTP connection.
2. Copy the **`sm2vita` folder** into `ux0:data/`. Check that you have `ux0:data/sm2vita/AMALGA.PAK`, exactly there.
3. Copy **`sm2vita.vpk`** wherever you want on the Vita, then open it with VitaShell to install it.
4. Launch **SM2 Vita**. The first start is longer than the next ones, that's normal.

**These files come from your disc, so keep them for yourself**, the vpk too. If a friend wants to play, send them the link of this page and they
can do the same thing with their own disc.

**To update:** download the project again, copy your `Jeu`, `build` and `pour_la_vita` folders into it, launch the program and install the new vpk
over the old one. Your saves stay on the Vita.

## Controls

| Button | What it does |
|---|---|
| Left stick / right stick | move / look around |
| Cross | jump (hold it to jump higher) |
| R | swing on a web |
| L | sprint, and more speed at the end of a swing |
| Circle, held while going towards a wall | stick to the wall. Let go of the stick and press Circle to drop, Cross to jump off |
| Square | hit. Also talk, start a race or buy something when you are next to it |
| Circle | dodge |
| Triangle | web an enemy. Hold it, then push the left stick to throw them |
| Up | spider reflexes, as long as the blue gauge is not empty |
| Down | list of what you have to do in the chapter |
| Select | zoom on the mini-map |
| Start | pause: map, options, costumes, saves... Also skips a scene or a movie |
| Rear touch pad, double tap on the left | show or hide the button help |
| Rear touch pad, double tap on the right | show or hide the frame rate |

There are two ways to swing, and you choose in the options. **Easy:** hold R, then let go or jump. **Normal:** press R to shoot the web, Cross to
let go.

## Where the project is at

**What is there:** the whole city, web swinging, climbing, fights, the story missions, helping people, pizzas, races, arenas, arcade, shops,
hideouts, costumes, saves, movies, voices and music.

**What is not finished or not fully tested:**
- The story goes from the first mission to the last one with an automatic player on a computer, but not every mission has been finished by hand on
  the Vita yet. If you get stuck somewhere, tell me.
- In fights, the health and the damage come from your disc, but part of the enemies' behaviour is our own.
- The last time I measured, my Vita was around 50 frames per second. It has been made lighter since, but it can still drop in some places.
- The full process with a real disc has only been done on Linux. The build itself also works on Windows. If you try on Mac or Windows, tell me how
  it went.

## A problem?

| What happens | What to do |
|---|---|
| The game closes or stays black at the start | check that `ux0:data/sm2vita/AMALGA.PAK` is in the right place and that `libshacccg.suprx` is installed |
| No voices and no music | `SONS.PAK` is missing in `ux0:data/sm2vita/` |
| No movies | the `films` folder is missing in `ux0:data/sm2vita/`, or ffmpeg was not installed |
| The program stops on the computer | launch it again, it starts from where it was. `--verifier` tells you what is missing |
| The game crashes | copy `ux0:data/sm2vita/journal.txt` before launching again, because it is erased at each start |

If it still doesn't work, open an **issue** with your system, the version, where you were in the game and the last lines of `journal.txt`. But
never post a file of the game, a vpk or a crash dump (`.psp2dmp`), because they contain parts of the game.

## For developers

<details>
<summary><b>Build, tests and folders</b></summary>

To build the program only, without a disc:

```sh
python3 construire.py --programme
```

The tests don't need any file of the game:

```sh
python3 tests/test_outils.py                    # expected: 57 vérifications, 0 erreur
g++ -std=c++17 -O1 engine/core/*.cpp engine/tests/tests.cpp -o tests_sm2 -lpthread
./tests_sm2                                     # expected: 357 vérifications, 0 erreur
python3 tools/verifier_depot.py                 # checks that nothing from the game is in the repository
```

| Folder | What is inside |
|---|---|
| `engine/core/` | the engine: city, characters, collisions, fights, script machine, sounds |
| `engine/plateformes/` | display and the Vita program |
| `tools/` | reading the disc, converting sounds and movies |
| `tests/`, `engine/tests/` | tests, with data made for them |
| `notes/registre.md` | everything we found about the game and how sure we are (in French) |
| `Jeu/`, `extract/`, `build/`, `pour_la_vita/` | your disc and what comes from it: ignored by git, never add them |

The missions are not rewritten: the engine runs the scripts of your disc, and that's what keeps the original order.

Contributions are welcome. I only ask for three things: nothing from the game and no vpk, no decompiled code or code from a project without a
licence, and tests that pass.

</details>

## Who made this

- [aripoum92](https://github.com/aripoum92): the idea, the direction and the tests on the console
- [Claude Code](https://claude.com/claude-code) (Anthropic): a large part of the code, the tools and the documentation

A big thank you to Rinnegatamante (vitaGL, vitaShaRK, math-neon), bythos14, yifanlu and the VitaSDK team. Without them, none of this would run.

This is a free fan project, with no link to Marvel, Sony, Activision or Treyarch. The code is under the [MIT licence](LICENSE), and the legal details
are in [MENTIONS.md](MENTIONS.md) (in French).
