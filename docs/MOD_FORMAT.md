# Dirt Town mod format (Mod Loader 3.0)

A plain, open format for Dirt Town mods: a folder or a zip with a `mod.toml`, read by one small `version.dll`.
No launcher, no installer, no changes to `dirttown.exe` or `data.pack` on disk.

This is the field-by-field reference. For a step-by-step guide see `MAKING_MODS.md` (or `QUICKSTART.md` for a
first mod in 15 minutes); for code mods, `CODE_MODS.md`; for models, `MODELS.md`; when something does not work,
`TROUBLESHOOTING.md`. All in the docs folder on GitHub: https://github.com/veilednet/DirtTownModLoader/tree/main/docs

## For players

1. **Once:** put the loader's `version.dll` next to `dirttown.exe`.
2. **Each mod:** drop its zip (or its unzipped folder) into `Dirt Town\mods\`. Start the game.

- To **turn a mod off**, put `_` in front of its name (`_MyTruck.zip`) or delete it.
- To **update a mod**, replace its zip. Nothing else changes.
- Settings that can be changed are written to `Dirt Town\mod_configs\<mod>.ini` the first time the mod loads.
- If something is wrong (a game build the loader or a mod is not made for, a mod needs a newer loader, a zip is damaged, a mod was made for
  another loader), a message box says so **once**. `mods\modloader.log` has the details.

The loader does not add machines. Machines are made in the game's own format and go in the mod's `official\`
folder ([OFFICIAL_MODS.md](OFFICIAL_MODS.md)). The F10 spawner and code mods' events work on every build the loader
knows. File-only mods (maps, textures, data tweaks) work on any build. See [GAME_VERSIONS.md](GAME_VERSIONS.md).

## For modders

### Where a mod is

```
mods\<name>\              a folder
mods\<name>.zip           the same, zipped (unpacked once to mods\.unpacked\, again only when the zip changes)
mods\_<name>  .<name>     parked: not loaded
```

Inside a zip, the loader looks for the mod's folder, so all of these work:

```
MyTruck.zip
  mod.toml, machines\...                     the mod itself (its folder name is the zip's: "MyTruck")
  my_truck\mod.toml, ...                     one folder (named after the folder: "my_truck")
  mods\my_truck\mod.toml, ...                a zip made to unzip into the game folder ("my_truck")
```

The last layout is the recommended one: players can either drop the zip into `mods` or drag its `mods` folder into
the game folder, and the mod's folder name (which names its settings file) is the same both ways.

A mod's folder is one that holds a `mod.toml`, an `override\`, `sites\` or `loader\` folder, or a `.dll` (other
than `version.dll`). A zip can hold several. A folder in `mods\` beats a zip with a mod of the same name. Zips must
be normal zips (stored or Deflate, zip64 is fine); no passwords. A damaged file, or a path that leaves its folder
(`..\`), makes the whole zip refused. A zip with no mod folder in it is refused too.

### What a mod contains

```
mod.toml                          name, the loader it needs, site edits, settings (below)
machines\, ui\, sounds\, ...      game data files, by the same path as in the game's data (an overlay:
                                  the same path replaces the game's file, a new path adds one)
override\<data path>              the same, as a folder of its own (see below)
sites\<site>\<site>.toml          a site, copied into every player profile (removed again with the mod)
official\<folder>\                the mod's machines in the game's own format, copied to the game's mods folder
                                  (OFFICIAL_MODS.md); the mod is then handed to the game whole
*.dll                             code, loaded at start (only the mod's top folder); see "Code mods" below
README.txt, README.md, docs\      never served as game files
```

Two layouts for the data files:

- **Next to `mod.toml`** (needs a `mod.toml`): every file in the mod folder is served by its path, except
  `mod.toml`, a top-level `README.txt` / `README.md`, the `docs\` and `loader\` folders and top-level `.dll` / `.zip`
  files. Other extra files (a preview picture, a licence text) are served too; that is harmless.
- **In `override\`** (with or without a `mod.toml`): only the files in `override\` are served. When a mod has an
  `override\` folder, files next to `mod.toml` are not served.

A folder with game files but neither a `mod.toml` nor an `override\` folder is not read: add a `mod.toml` with a
`name` line.

When two mods give the same data file, the mod whose folder name sorts last wins, and the log says `CONFLICT`.
(Files next to a `mod.toml` are added after all `override\` folders, so they win over another mod's `override\`.)

### mod.toml

```toml
name = "My site tweaks"         # shown in the spawner and the log (default: the folder name)
version = "1.0"                 # yours, for players
author = "you"
description = "More props on the quarry site."
loader = "3.0"                  # the oldest loader this mod works with (an older one skips it and says so)
enabled = true                  # false = not loaded
# game = ["5c25db8fe242"]       # only for mods with their own addresses: the game builds they are for (2.0.4)
needs = ["props.toml"]          # skipped (and logged) when one is missing
events = ["tick"]               # code mods only: the loader events its DLL uses (below)

[[setting]]                     # a line in mod_configs\<mod folder>.ini for players to edit
name = "raise bed"
default = "Up"                  # text, a number or true/false
help = "Hold to raise the bed."

[[site_edit]]                   # a text edit of a game data file, applied in memory
file = "props.toml"             # the data path
find = "old text"               # must occur exactly once, else the edit is skipped (logged)
replace = "new text"
# append = "text"               # or: added at the end of the file
```

Top-level keys:

| key | meaning |
|---|---|
| `name` | the mod's name in the spawner's tags, the log and its settings file's title |
| `version`, `author`, `description` | for players (the loader logs `version`) |
| `loader` | `"x.y"` or `"x.y.z"`: the oldest loader the mod works with; an older loader skips the mod and tells the player once |
| `game` | (2.0.4) `["5c25db8fe242", ...]`, one line: the game builds the mod is made for (full ids or their first 7+ digits, `"any"` = all). On another build the whole mod is skipped and the player told once. Leave it out unless the mod has addresses of its own: then it follows the loader. See [GAME_VERSIONS.md](GAME_VERSIONS.md) |
| `enabled` | `false`: the mod is not loaded at all (also its DLLs) |
| `needs` | files that must be there (paths relative to the mod folder, or to `override\` when the mod has one); one missing and the mod's files next to `mod.toml` and site edits are skipped (the log says which file); an `override\` folder and DLLs are not held back by it |
| `events` | code mods: the events the DLL subscribes to; an event not named by any mod is not hooked |

Rows of older mods that 3.0 no longer uses (`[[catalog]]`, `[[byte_patch]]`, `[[excavator_bucket]]`) do not stop
a mod from loading: its files, site edits, settings and code are used, and the log says which rows are not. Machines
go in the mod's `official\` folder in the game's own format ([OFFICIAL_MODS.md](OFFICIAL_MODS.md)).

Keys a loader does not know are ignored, so `mod.toml` files made for other loaders (`id`, `depends`, ...) still
read; plain `[tables]` are ignored too. Write the top-level keys at the top of the file, before the first `[[...]]`.
A `mod.toml` that is not valid TOML is not used (the log names the line), and neither are the mod's files next to it.

On staging, a `[[site_edit]]` that replaces part of `machines/<id>.toml` can set `spawner_display`.
When the edit applies, F10 moves the existing stock machine row to **From mods** and uses this label.
The row keeps its original machine ID and station orders.

### Rules that keep every mod working together

- **Never change `dirttown.exe` or `data.pack` on disk.** Everything is done in memory at start; a patched
  exe turns the loader's hooks off for every mod (the player sees why).
- **Don't ship `version.dll`** (not even this loader: from 2.0 it is its own download), a launcher, or a
  `mod_configs\*.ini` (the loader writes those; a shipped one would overwrite the player's keys on every update).
- **Don't patch the game's code from a mod DLL.** Ask the loader for events instead (below); then two mods
  never fight over the same bytes, and a game update only needs a new loader.
- **Put vehicles in the game's own format in `official\`**, not as rows in a site file: they work on every map
  and do not collide with a map's own machines.
- **Ship your source files** (meshes, textures, tomls) as plain files, so other people can learn from them and
  fix them when the game updates.
- **Declare `loader = "x.y"`** when you use something new; then players with an old loader get a clear message
  instead of a broken mod.

### Code mods (2.0)

A code mod is a `.dll` in the mod's top folder. It includes `sdk\modloader.h` (in the loader's zip next to this
file, and in the `sdk` folder on GitHub), names its events in `mod.toml` and binds at load:

```c
#include "modloader.h"
static const MLApi* ml;
static void OnTick(uintptr_t site) {
    if (ml->KeyPressed("my_mod", "raise bed")) ml->Toast("Bed up");
}
BOOL WINAPI DllMain(HINSTANCE h, DWORD why, LPVOID r) {
    if (why == DLL_PROCESS_ATTACH && (ml = MLBind()))     // null without loader 2.0: then do nothing
        ml->Subscribe("my_mod", ML_TICK, (void*)&OnTick);
    return TRUE;
}
```

The first argument is the mod's folder name (it names `mod_configs\<folder>.ini`). Events: `tick`, `frame` (inside
the game's Dear ImGui frame: draw your own windows there with `ml->ImGui`), `draw_item`, `cab_screen`,
`camera`; `modloader.h` gives each one's callback.
Settings: `Setting`, `SetSetting`, `KeyHeld`, `KeyPressed`, `KeyName`. On screen: `Card` (the paper card at the
bottom), `Toast` (a note at the top), `FreeMouse` (the mouse is your window's). The loader guards every call and
stops calling a callback after five faults; the log says so.

### Notes on screen

When the game starts, the loader puts a note at the top of the screen ("Mod Loader 3.0.0 loaded - 12 mods").
A code mod that shows its own notes at the top uses `ml->Toast`, or starts them at `ml->NoticeBottom()`.
`version.dll` also exports, for mods without the SDK:

```c
float ModLoaderNoticeBottom(void);   // > 0: start your notes at this y (pixels); -1: the loader's note is still
                                     // to come, leave one note's room at the top; 0: the top is free
const char* ModLoaderVersion(void);  // "3.0.0"
```

### Versions

The loader's version is on the first line of `mods\modloader.log`, on the main menu's bottom line ("Mod Loader
active - v3.0.0 - 12 mods installed") and under `version.dll` > Properties > Details. A `mods\*\loader\version.dll`
that is newer than the running one replaces it for the next start.
