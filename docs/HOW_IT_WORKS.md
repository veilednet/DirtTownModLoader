# How the Dirt Town Mod Loader works

This page is for the curious and for people reading the source. Players do not need any of it: see the
[README](../README.md). The loader's addresses for each game build it knows are in `src/kit.cpp` (`kLight`).

## Contents

- [How it gets loaded](#how-it-gets-loaded)
- [What happens at start](#what-happens-at-start)
- [Mod folders and zips](#mod-folders-and-zips)
- [Data overrides](#data-overrides)
- [mod.toml mods: files and site edits](#modtoml-mods-files-and-site-edits)
- [Sites](#sites)
- [The game's own mods: the official copy](#the-games-own-mods-the-official-copy)
- [Code mods](#code-mods)
- [The game's code: hooks and the build check](#the-games-code-hooks-and-the-build-check)
- [The spawner (F10)](#the-spawner-f10)
- [Events for code mods](#events-for-code-mods)
- [Settings: mod_configs](#settings-mod_configs)
- [On screen](#on-screen)
- [One loader for every mod](#one-loader-for-every-mod)
- [Messages to the player](#messages-to-the-player)
- [The log](#the-log)
- [Developer file: kit_cmd.txt](#developer-file-kit_cmdtxt)
- [Source map](#source-map)

## How it gets loaded

`dirttown.exe` imports `version.dll`. Windows looks for a DLL in the program's own folder before `System32`, so a
`version.dll` placed next to the game is loaded instead of the system one. The loader then:

1. loads the real `C:\Windows\System32\version.dll` and forwards all 17 of its functions to it (`src/version.def`),
   so nothing that uses them notices a difference;
2. sets up overrides, installs sites, puts in its hooks and loads code mods, as described below;
3. writes `mods\modloader.log`.

It also exports three functions of its own: `ModLoaderApi` (the code mods' API, `sdk/modloader.h`),
`ModLoaderNoticeBottom` and `ModLoaderVersion`. The loader links only `KERNEL32`, `USER32` and `BCRYPT` (the
last for the SHA-256 of the exe in the build message), with the static C runtime.

## What happens at start

All of this runs in the loader's `DllMain`, before the game's own code starts (`src/loader.cpp`):

1. create `mods\` if needed and open `mods\modloader.log`;
2. make the list of mod folders, unpacking changed zips (`mods::Prepare`, `src/mod_dirs.cpp`);
3. look for a newer copy of the loader in `mods\*\loader\version.dll` (see
   [One loader for every mod](#one-loader-for-every-mod)), then queue the one-time messages;
4. set up the code mods' API table (`ml::Init`);
5. collect the files in every mod's `override\` folder (`ScanMods`);
6. read every `mod.toml`: its files, `events`, `[[setting]]` rows, `[[site_edit]]` rows (and logs
   rows 3.0 does not use) (`kit::LoadMods`, `src/kit.cpp`); build the edited copies of game files in `mods\.cache\`;
7. write or extend the `.ini` files in `mod_configs\` (`cfg::Init`, `src/mod_config.cpp`);
8. copy sites into the player profiles (`InstallSites`);
9. hook the game's file reader, if there is anything to override;
10. put in the hooks when the exe is a build the loader knows (`kit::PatchGame`);
11. start a thread that loads the code mods' DLLs.

## Mod folders and zips

Every part of the loader reads one list of mod folders, `mods::Dirs()`, made first thing at start
(`src/mod_dirs.cpp`):

- every folder in `mods\` whose name does not start with `_` or `.` (those are "parked");
- every `mods\*.zip` (not parked), unpacked once to `mods\.unpacked\<zip name>\`, with the zip's file times.
  `mods\.unpacked\<zip name>.stamp` keeps the zip's size and time and the mod folders found in it, so a zip is
  unpacked again only when it changes, and its unpacked copy is deleted when the zip is gone;
- minus mods whose `mod.toml` says `enabled = false`, or `loader = "x.y"` newer than this loader, and locked
  `mod.dtenc` packs made for another loader.

Which folders inside a zip are mods: each folder that holds a `mod.toml`, an `override\`, `sites\` or `loader\`
folder, or a `.dll` other than `version.dll`, and is not inside another such folder. So all of these work:

```
MyTruck.zip: mod.toml, official\...                      the mod itself, named after the zip ("MyTruck")
MyTruck.zip: my_truck\mod.toml, ...                      one folder, named after it ("my_truck")
MyTruck.zip: version.dll, mods\my_truck\mod.toml, ...    a zip made to unpack into the game folder ("my_truck")
```

Files outside every mod folder (a `version.dll`, a readme at the top) are not unpacked. The unpacker reads stored
and Deflate entries and zip64; it refuses the whole zip when an entry is password protected, packed with another
method, damaged (size or CRC), or has a path that would leave its folder (`..`, an absolute path, a drive letter).
A zip with no mod folder in it is reported as "made for another loader?". A folder `mods\<name>` beats a zip with a
mod of the same name.

The list is sorted by folder name (case-insensitive). That order decides who wins when two mods give the same file.

## Data overrides

Every data file the game reads passes through one internal function, `ReadFile(const std::string& path, ...)`. The
loader finds it by a byte signature, not a fixed address, and hooks it. For a path under the game's `data` folder,
when a mod has a file at the same relative path, the game is given that file's full path instead, and the game's
own reader loads it from disk. If that read fails, the game's own copy is used.

```
mods\mymod\override\props.toml                 -> replaces data\props.toml
mods\mymod\override\machines\tractor\...       -> adds or replaces machine files
```

Paths are compared in lower case with `/`. If several mods give the same file, the mod whose folder name sorts last
wins (`zz_mymod` beats `mymod`), and the log says `CONFLICT`. Files served from a `mod.toml` mod's own folder (next
section) are added after the `override\` folders, so they win over an `override\` file of another mod. Every data
path the game asks for is logged once (`read <path>`), which is how you find the names to override.

If the signature is not found (the game updated in a way that moved the reader), overrides are off and the log says
so. Code mods still load.

## mod.toml mods: files and site edits

This part (`kit::LoadMods`) started as support for mods made for the Dirt Town Spawn Menu kit, and it is the
format the loader's own mods use today. A mod is a folder with a `mod.toml` and the game files next to it:

```
mods\my_tweaks\mod.toml
mods\my_tweaks\props.toml                      -> the game file props.toml
```

The kit's installer rewrites `dirttown.exe` and `data.pack`. The loader leaves both alone:

- **Files.** Everything in the mod folder except `mod.toml`, a top-level `README.txt` / `README.md`, `docs\`,
  `loader\` and top-level `.dll` / `.zip` files is served like an override. A mod with an `override\` folder keeps
  the loader's layout instead: only `override\` is served.
- **`enabled = false`** skips the mod. **`needs = [...]`** skips it when a listed file is missing (paths relative
  to the mod folder, or to `override\` when it has one).
- **`[[site_edit]]`** (`file` plus `find` / `replace`, or `append`) is applied to the game's file, read from
  `data.pack` (or from the override in force), and the edited copy is served from `mods\.cache\` (rebuilt at every
  start). If the text to find does not occur exactly once, that edit is skipped and the log says so. `data.pack` is
  never written.
- **Rows 3.0 does not use.** `[[catalog]]`, `[[byte_patch]]` and `[[excavator_bucket]]` rows added machines on game
  9b728dc85f75, which is gone. A mod that still has them loads; the log says
  `N [[catalog]] row(s) not used: loader 3 leaves machines to the game's own mods (the mod's official folder)`.

The TOML reader covers what `mod.toml` files use: strings (all four kinds), numbers, booleans, arrays and
`[[array tables]]`. Plain `[tables]` and inline tables are skipped, unknown keys are ignored. A file that does not
parse is logged (`mod.toml not read: ... (line N)`) and the mod's files, site edits and settings are not used.

## Sites

A mod's `sites\<site>\` folder is copied into `%APPDATA%\Dirt Town\<player id>\sites\<site>\` for every player
profile, file by file (the files directly in that folder). A file is copied when it is missing there or the mod's
copy is newer. A copy the player saved from the editor since is newer, so it is kept; a file of the player's own
that would be replaced is kept as `<file>.bak`.

Each site folder the loader fills gets a note, `modloader-installed.txt`: the mod folder it came from, then one line
per file copied (name, size, time). When that mod folder is gone, the copies that are still unchanged are removed at
the next start, so the site leaves the list; files the player changed or added stay. Saves are in the profile's
saves folder and are not touched.

On the very first start of the game the profile folder does not exist yet, so the loader waits for it (up to 5
minutes) on a thread of its own and installs the sites when it appears.

## The game's own mods: the official copy

From d688fe6ae923 on, the game loads machines itself from
`%APPDATA%\Dirt Town\<account>\mods\<folder>\`. Since 3.0 this is the only way a mod adds a machine. The loader finds out by looking for the game's own
`mod: loaded` text in `dirttown.exe` (`GameHasMods`), not by the build id, so it also works on builds it does not
know yet.

At start, for every mod with an `official\` folder (`InstallOfficial` in mod_dirs.cpp):

1. each `official\<folder>\` with a `mod.toml` is copied, files only, into the mods folder of every account folder
   (all-digit names) under `%APPDATA%\Dirt Town\`, with a `.modloader` file in it: where it came from and each
   file's name, size and time;
2. a copy whose `.modloader` already matches is left as it is; one that differs is replaced;
3. a folder of that name without a `.modloader` (the player's own) is never touched: the log says so;
4. a copy whose mod is gone is removed at the next start;
5. the mod is then handed to the game whole: the loader loads nothing else from it.

The log lines are `its machines in the game's own format -> <folder>` and `the game loads its machines itself`.
How to make such a mod: [OFFICIAL_MODS.md](OFFICIAL_MODS.md).

## Code mods

Every `.dll` directly inside a mod's folder is loaded with `LoadLibrary` at game start, in alphabetical order of
path, on a thread of the loader's own, after the loader's `DllMain` has finished. Sub-folders are not scanned, so
helper DLLs can go in a sub-folder. The log says `code mod loaded: ...` or `code mod FAILED to load (error N): ...`.

A code mod binds to the loader with `MLBind()` and subscribes to events: see [CODE_MODS.md](CODE_MODS.md).

## The game's code: hooks and the build check

The spawner and the code mods' events change the game's code in memory. They are made for each build, and the
loader checks the exe before it changes anything:

- **Which game it is.** At start the loader reads the game's build id from its own texts in memory (the 12-hex id
  that sits most often next to the version, for example `0.2.0` / `5c25db8fe242`) and the Steam branch and build
  number from `steamapps\appmanifest_5275590.acf` (UserConfig BetaKey). Both go on line 2 of the log, and code mods
  get them (`ml->game_id`, `ml->steam_branch`). Mods with a `game = [...]` line that leaves this build out are
  skipped before anything else (mod_dirs.cpp). See [GAME_VERSIONS.md](GAME_VERSIONS.md).
- **The build check.** The build id must be one the loader knows (d688fe6ae923, 6567e33bb70c, 48a77946f76f,
  5c25db8fe242, 4b79ec0bbdee) and `dirttown.exe`'s file size that build's. If not, no hook is put in: no spawner, no
  code-mod events, no loader line on the main menu. Data overrides, site edits, sites, Luau, the `official\` copy and
  code DLL loading still work. If another tool changed dirttown.exe on disk, verifying the game files fixes it. The
  exe's SHA-256 goes to the log.
- **Every place is checked.** Each hook site's bytes are compared with what the loader expects before it is
  changed. If a place differs, that feature stays off and the log says which and why.

What the hooks are (`PatchLight` in `src/kit.cpp`):

- `tick`: the game's springs update, once per simulation step;
- `draw_item`: the draw-item routine's entry (only when a mod names the event);
- `frame`: the HUD call and the call after it, for the spawner, code mods' windows and the loader's notes, and the
  mouse for those windows;
- `cab_screen` and `camera`: the in-cab screen's draw and the camera update (only when a mod names one of them;
  `src/kit_light.cpp`);
- the main menu's foot line (`src/kit_notice.cpp`).

**Bring to me lands next to you, on foot or driving** (`src/kit_bring.cpp`). The game's own bring puts a machine
beside the forward station whenever you are near it, or in the site's delivery area, and refuses while you sit in a
machine. For spawner orders:

- on foot, the station and the delivery area are skipped, so the game's own search picks the nearest flat, dry,
  clear spot around you;
- seated, the game refuses every order, so the loader brings it itself: yours out on the site is put down at the
  nearest free spot beside the machine you drive, else a new one is spawned there and made yours;
- yours already beside you (within 30 m, or you sit in it): another one, put down beside you and made yours. Any
  number, kept in the save;
- "At the station" with yours already out: put down beside the site's forward station. A site with no forward
  station is said up front.

The station board's own orders are unchanged. In multiplayer, a guest's orders go through the game's own order and
its spawn beside you, which ask the host.

## The spawner (F10)

`src/kit_spawner.cpp`. In a site, **F10** brings out a sheet of the game's paper (clip, ruled paper, the game's
Roboto and Courier Prime faces, red pen) headed "SPAWNER", with "IN A SITE" under the title (or "NOT IN A SITE -
LOAD ONE TO ORDER"). Three tabs, **Machines**, **Attachments**, **Trailers**; each lists the machines of the
game's own mods under "From mods", with the mod's name on a small inked tag (smaller, then cut short with "..", when
a long row name leaves little room), and the game's own folded under a bar. **Order: Bring to me / At the station / Send back /
Remove**, then the row's button. The mouse is the sheet's while it is out. The key is `spawner menu` in
`mod_configs\mod_loader.ini` (default F10; a key from the old `mods\modloader.ini [spawner] key` is taken over the
first time the file is written).

How: the game is built with Dear ImGui 1.92.9, docking branch. The loader compiles the same version
(`third_party/`, MIT) and draws with it in the game's own context (`GImGui`) and allocator, using the game's own
fonts (found by their file names in the game's font atlas). Before it does, it checks the game's code for the
context's size, its `NextWindowData` offset and the allocator slots; if any differ the spawner stays off. Orders go
through the game's own order (`src/kit_bring.cpp`). The spawner is there also when no mod adds a machine (it lists
the game's own then). The HUD call it rides on is skipped while the game's debug overlay is off, so the call
after it brings the spawner, code mods' windows and the notes then.

## Events for code mods

The loader owns every change to the game's code; a mod DLL never patches the game itself. A mod names the moments it
wants to run in, `events = [...]` in its `mod.toml`, and the loader puts only those hooks in at start (an event no
installed mod names costs nothing; `tick` and `frame` are in anyway because the loader uses them itself). The DLL
binds with `MLBind()` (`sdk/modloader.h`: it calls the `ModLoaderApi` export of the game folder's `version.dll`)
and `Subscribe`s.

| event | where the loader calls it | used by |
|---|---|---|
| `tick` | the game's springs update, once per simulation step (main thread) | Heavy Haul, Diesel Smoke |
| `frame` | the HUD, inside the game's Dear ImGui frame | Diesel Smoke's sheet, Cab Screen |
| `draw_item` | the draw-item routine's entry, every draw item | Diesel Smoke (stack positions) |
| `trailer_item`, `trailer_mask`, `physics_step`, `machine_panel` | not hooked by 3.0 (they were on 9b728dc85f75 only) | |
| `cab_screen` | around the game's draw of the in-cab screen | Cab Screen |
| `camera` | before the game's camera update | Cab Screen |

Every callback is called inside `__try` / `__except`. A callback that faults is logged (the first three times) and
is no longer called after five faults. Up to 16 subscribers per event.

## Settings: mod_configs

`<game>\mod_configs\` is a folder next to `mods`, one `.ini` per mod, `name = value` lines with a `#` note above
each, written for people opening them in Notepad (`src/mod_config.cpp`).

- The loader's own file, `mod_loader.ini`, is built in: `spawner menu = F10`, `modder mode`, `hot reload` and more.
- Every other file is declared by the mod it is for: the `[[setting]]` rows of its `mod.toml` (`name`, `default`,
  `help`). The file is named after the mod's folder.
- At start the loader writes a file with its defaults when it is missing, and appends settings a newer version
  declares to an older file, leaving the player's lines alone. Nobody gets files for mods they do not have.
- Edits count within a second, no restart: a lookup checks the file's time at most once a second. A value that is
  not a key keeps the default and says so in the log, once.
- Delete a file to get its defaults back on the next start. Zips should **not** carry these files: an update would
  overwrite the player's keys.

Keys: a letter or digit, `F1`..`F24`, `PageUp`, `PageDown`, `Home`, `End`, `Insert`, `Delete`, arrows (`Up`...),
`Space`, `Tab`, `Enter`, `Backspace`, `CapsLock`, `Pause`, `ScrollLock`, `Numpad0`..`Numpad9`, `NumpadPlus`,
`NumpadMinus`, `NumpadStar`, `NumpadSlash`, `NumpadDot`, `Mouse3`..`Mouse5`, punctuation (`` ` `` `;` `/` `[` `]`
`\` `'` `,` `.` `-` `=`); `Ctrl+` / `Alt+` / `Shift+` in front; `A or B` for two keys; `none` for off. A hotkey
without Ctrl / Alt does not fire while they are held (so `Alt+I` is not `I`); Shift held does not stop a key that
does not ask for it. Keys only count while the game's window is in front.

## On screen

`src/kit_notice.cpp`. The main menu's foot line ("Dirt Town by ...") is one `ImDrawList::AddText` call; the
loader's `KitFooterText` draws it, then "Mod Loader active - v3.0.0 - N mods installed" left of it in the same face,
size and colour, and for 7 s after the menu first shows a slip at the top, "Mod Loader 3.0.0 loaded - N mods". N
counts the mod folders with a `mod.toml`, `override\`, `sites\` or a code `.dll`.

Other mods' notes go below the slip: `version.dll` exports `ModLoaderNoticeBottom()` (y in pixels; -1 while the menu
is not up yet, so leave one note's room; 0 when the top is free) and `ModLoaderVersion()`. The trainer uses them.

## One loader for every mod

From 2.0 the loader is its own download and no mod zip carries `version.dll`. The loader's own zip holds it twice:

```
version.dll                               next to dirttown.exe
mods\mod_loader\loader\version.dll        the same file
```

At start the loader reads the version mark (`DT-MOD-LOADER-VERSION=x.y.z;`) of every `mods\*\loader\version.dll`;
when one is newer than itself it renames itself to `version.dll.old` and copies the newer one in its place, for the
next start (which deletes the `.old`). So when an old 1.x mod zip puts an older `version.dll` next to the exe, 2.0
comes back by itself. `loader\` folders are never served as game files.

Releasing a changed loader: bump `LOADER_VERSION` in `src/loader.cpp` and the numbers in `src/version.rc`, build,
test in game, pack. Mods do not need repacking.

## Messages to the player

`mods::Notice`: a message box on its own thread, shown once per key; the keys shown are kept in
`mods\modloader_notices.txt` (delete it to see them again). Messages are shown for:

- mods that need a newer loader (or a restart, after the loader updated itself);
- zips that could not be used;
- content made for other loaders: `mod.dtenc` packs, folders with a `mod.json` and no `mod.toml` or `override\`,
  zips with no mod in them, `modloader_dt.exe` next to `dirttown.exe`;
- a game build the loader's hooks are not for (only when an installed mod has events).

## The log

`mods\modloader.log` is written fresh at every start. It lists:

- the loader version and the game folder;
- every mod folder found (and from which zip), and every mod skipped with the reason;
- each mod's override files and `mod.toml` contents: files, site edits, rows not used and why;
- the hooks put in, and any that were left out and why;
- each code mod: `code mod loaded: ...` or `code mod FAILED to load (error N): ...`, and what each one logs;
- each override as it is served, and each data file the game reads, once (`read <path>`);
- the settings in force.

## Developer file: kit_cmd.txt

For setting up test scenes and screenshots. It is not needed to play.

**`<game>\mods\kit_cmd.txt`** is read on the game thread about twice a second while you are in a site, then renamed
to `kit_cmd.done`. One command a line; the results go to `mods\modloader.log` (mostly as `cmd: ...` lines):

| command | what it does |
|---|---|
| `dump` | every machine: number, name, position |
| `put <name> <x> <z> <heading>` | the game's put-down (ground height, attachments follow); heading in degrees |
| `place <name> <x> <y> <z> <yaw>` | the game's place-at, exact height; yaw in degrees |
| `spawn <kind> <name> <x> <z>` | a machine of a stock kind named `<name>` (both 15 letters at most) |
| `ground <x> <z>` | the ground height there |
| `peek <name> <hex offset> [n]` | n bytes (up to 64) of the machine object |
| `owners` | the game's state and owner bytes, per machine |
| `why` | the game's "which is yours" checks, per machine |

## Source map

| file | what is in it |
|---|---|
| `src/loader.cpp` | the proxy, start-up, overrides, sites, code DLL loading, self-update |
| `src/mod_dirs.cpp` | mod folders, zips (with `src/inflate.h`), messages, the exe's SHA-256 |
| `src/kit.cpp` | `mod.toml` reading, site edits, the hooks and the build check |
| `src/kit_thunks.asm` | the jumps from the game's code into the loader |
| `src/kit_light.cpp` | the `draw_item`, `cab_screen` and `camera` entries for code mods |
| `src/kit_bring.cpp` | deliveries (bring to me, at the station, another one, seated), ownership, `kit_cmd.txt` |
| `src/kit_spawner.cpp` | the F10 spawner, cards and notes on screen |
| `src/kit_notice.cpp` | the main menu line and the start-up slip |
| `src/ml_api.cpp` | the code mods' API and the event dispatch |
| `src/mod_config.cpp` | `mod_configs\*.ini` and hotkeys |
| `src/version.def`, `src/version.rc` | the exports and the file's version info |
| `sdk/` | what mod makers need: `modloader.h`, `paper.h`, `imconfig_game.h` |
