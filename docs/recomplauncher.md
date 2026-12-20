# RecompLauncher support

[RecompLauncher](https://recomplauncher.com) installs, sets up and updates recomps from their GitHub
releases. This project follows its guide ([DEVELOPERS.md](https://github.com/elripalda/RecompLauncher/blob/main/docs/DEVELOPERS.md))
and checklist ([ADD-SUPPORT.md](https://github.com/elripalda/RecompLauncher/blob/main/docs/ADD-SUPPORT.md)).
Nothing here changes how `Build Arabian Fight.bat` works: that way of building the game is still there.

## What players see

1. They install the game and pick their own `arabfgt.zip`.
2. The launcher runs the setup step, which builds the game from that ROM on their PC (several minutes
   the first time). It needs Python 3 and Visual Studio's C++ tools, the same as building by hand. If
   either is missing, the last line of the setup log says which and where to get it.
3. Play starts the game. After an update the setup step runs again, finishes straight away with
   "Already built" when the game's code is unchanged, and otherwise builds again from the data files it
   kept, so the player is not asked for the ROM again.

## How it fits together

| File | What it does |
|---|---|
| `recomplauncher.json` | Tells the launcher what to ask for, what to run, and what to back up. It sits at the top of the release zip. |
| `launcher\ArabianFight.c` (`ArabianFight.exe`) | The one program the launcher starts. `ArabianFight.exe --prepare --game=<zip> --data=<folder>` is the setup step; `ArabianFight.exe --data=<folder>` plays. It finds Python, runs the setup, starts the built game (if you double-click it before the game is set up, it asks for your `arabfgt.zip` and sets the game up in its window), and when the game restarts itself to learn new code it translates and builds again, as `build_and_run.bat` does. |
| `launcher\prepare.py` | The setup step. Checks the ROM, makes the data files, translates the code to C, builds the game with Visual Studio, and prints `progress` lines. A wrong ROM prints `wrong-input game <reason>`. |

Everything is made in `<data>\game` (RecompLauncher's `{data}` is `recompdata` inside the game's folder):
the data files made from the ROM, the translated C, the built `arabfgt.exe` and the game's own settings and saves.
The built game is never part of a release. The scripts honour an optional `ARABFGT_WORKDIR` setting to build
there; without it they work in their own folder, exactly as before.

`ArabianFight.exe` with no `--data` uses `RECOMPLAUNCHER_DATA`, then a `recompdata` folder next to itself.
Any other option you add goes on to the game. Run by hand without setup it says so and exits with code 3.

## Making a release

1. Commit and push your changes.
2. Run `tools\make_release.bat 0.2.0` (your version number). It builds `ArabianFight.exe`, fetches SDL2 so
   players download nothing, gathers the project files and writes
   `release\ArabianFight-v0.2.0-Windows-x64.zip`. It stops if anything made from a ROM is in the way.
3. On GitHub create a release tagged `v0.2.0` and attach that zip. Leave "pre-release" un-ticked.

Name the zip with the system and processor (`Windows-x64`) so the launcher can pick it. Don't tag a release for
changes players don't get, such as documents: every release is a download and a new run of the setup step.

## Trying it

In RecompLauncher open Settings, then Developers, turn on Developer tools, and use "Add a build" on the
unzipped release folder. Its Developer tab checks `recomplauncher.json` and lets you set the game up with your
own ROM like a player would.

## Not covered yet

- **Settings in the launcher.** The game's options are changed in the game (F5 to F11, Alt + Enter) and kept in
  `controls.txt`, `picture.txt` and `fullscreen.txt`. They are not described in `recomplauncher.json` yet.
- **A verified-copy badge.** The launcher can only check an arcade zip by its contents, so there is no `check` or
  `dumps` entry. The setup step checks the ROM itself, against MAME's checksums.
- **Linux and Mac.** The release is Windows only: the game is built with Visual Studio.
