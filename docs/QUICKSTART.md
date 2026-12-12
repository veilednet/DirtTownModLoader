# Quick start: your first mod

Three short steps, each a working mod: a picture swap, then a site edit, then a zip to share. No
programming and no 3D modelling. Takes about 15 minutes.

You need:

- Dirt Town with the Mod Loader installed (`version.dll` next to `dirttown.exe`). Both parts work on every build
- [Python 3](https://www.python.org/downloads/) for the tools (on Windows tick "Add python.exe to PATH" when you
  install it)
- A text editor (Notepad works; [Notepad++](https://notepad-plus-plus.org/) or VS Code are nicer) and a picture
  editor

## 0. Get the tools and the game's files

1. Download this repository (green **Code** button > **Download ZIP**) and unzip it anywhere. You only need its
   `tools` folder.
2. Copy `tools\dt_files.py` into your Dirt Town folder (where `dirttown.exe` is). In Steam: right click Dirt Town >
   Manage > Browse local files.
3. In that folder, click the address bar, type `cmd`, press Enter. A command window opens there.
4. See what the game has:

   ```
   python dt_files.py list machines/
   ```

   This lists every machine file, for example `machines/hooklift.toml` (the hook truck) and `machines/dozer.toml`.

`dt_files.py` only reads `data.pack`. It never changes it. More in [GAME_FILES.md](GAME_FILES.md).

## 1. Replace a picture

1. Make your mod's folder: `Dirt Town\mods\my_first_mod\`. The folder name is your mod's id: lower case, no
   spaces.
2. In it, make a text file `mod.toml`:

   ```toml
   name = "My first mod"
   version = "1.0"
   loader = "3.0"
   ```

3. Get the hook truck's picture out of the game:

   ```
   python dt_files.py get ui/machines/hooklift.jpg --out mods\my_first_mod
   ```

   That gives `mods\my_first_mod\ui\machines\hooklift.jpg`, at the same path as in the game.
4. Open it in your picture editor, draw on it, save it (keep it 640 x 480, a baseline JPG: most editors write
   that unless you pick "progressive").
5. Start the game and look at the hook truck's picture at the forward station: it is yours.
6. Open `Dirt Town\mods\modloader.log`. You should see:

   ```
   mod folder ...\mods\my_first_mod
   kit mod My first mod 1.0: 1 file(s), 0 site edit(s)
   override ui/machines/hooklift.jpg -> ...\mods\my_first_mod\ui\machines\hooklift.jpg (ok)
   ```

That is how every file mod works: **your file at the game's path replaces the game's file.** Pictures, sounds,
settings files, machine files. Change your files and restart the game to see the change.

## 2. Change a game file with a site edit

Replacing a whole file is fine for a picture. For a big text file it is better to change only the lines you need:
your mod keeps working when the game changes the rest of the file, and two mods can edit the same file. This makes
every hook truck stronger.

1. Copy the hook truck's file out to look at, into a folder of its own (not your mod: a file there would replace the
   game's):

   ```
   python dt_files.py get machines/hooklift.toml --out work
   ```

2. Open `work\machines\hooklift.toml` and find the lines to change. In `[drive]` there are `engine_torque = 2000`
   and `max_speed = 22`.
3. Add two edits to the bottom of your `mod.toml`:

   ```toml
   [[site_edit]]
   file = "machines/hooklift.toml"   # the data path
   find = "engine_torque = 2000"     # must occur exactly once in the file
   replace = "engine_torque = 2800"

   [[site_edit]]
   file = "machines/hooklift.toml"
   find = "max_speed = 22"
   replace = "max_speed = 26"
   ```

   Copy the `find` text exactly from the file: a game update may change these numbers.
4. Start the game, load a site and drive a hook truck. The log says
   `kit mod My first mod 1.0: 1 file(s), 2 site edit(s)`. If a `find` text is not there exactly once, that edit is
   skipped and the log says so. See [TROUBLESHOOTING.md](TROUBLESHOOTING.md).

A new machine (a truck, a tracked machine, a trailer with a seat) is not a site edit: it is made in the game's own
mod format and goes in your mod's `official\` folder. See [OFFICIAL_MODS.md](OFFICIAL_MODS.md) and
[MAKING_MODS.md](MAKING_MODS.md#5-machines).

## 3. Pack it to share

1. Make a folder `MyFirstMod_1.0`, and in it `mods\my_first_mod\` with your files. So the zip holds
   `mods/my_first_mod/mod.toml` and so on.
2. Add a `README.txt` in `mods\my_first_mod\`: what it does, that it needs the Dirt Town Mod Loader (the version
   in your `loader` line or newer), and the game build you tested on (line 2 of `mods\modloader.log`).
3. Zip it: open `MyFirstMod_1.0`, right click its `mods` folder > Send to > Compressed (zipped) folder, and rename
   the zip to `MyFirstMod_1.0.zip`. Open the zip to check: the first thing in it must be the `mods` folder.
4. Test the zip: move your folder out of `mods`, drop the zip into `mods`, start the game.

Players install it by dropping the zip into `mods`, or by dragging its `mods` folder into the game folder. Never
put `version.dll` or anything from `mod_configs` in your zip.

## What next

- [MAKING_MODS.md](MAKING_MODS.md): everything a data mod can do, step by step
- [GAME_FILES.md](GAME_FILES.md): which game file does what
- [MODELS.md](MODELS.md): your own 3D models
- [CODE_MODS.md](CODE_MODS.md): code for keys, windows and new behaviour
