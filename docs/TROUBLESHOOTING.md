# Troubleshooting a mod

Almost every problem shows up in **`Dirt Town\mods\modloader.log`**. The loader writes it fresh every time the game
starts. Open it with Notepad after the game has run (keep the game open, or start it again: the log is rewritten).

## The game does not start or closes at once

Copy `mods\modloader.log` **before** you start the game again: every start makes it fresh.

| what the log shows | what it means |
|---|---|
| no log, or an old one | the loader never ran: `version.dll` is not next to `dirttown.exe`, or Windows blocked it (right-click > Properties > Unblock) |
| the last line is `CRASH: exception 0x... at my_mod.dll+0x...` | that mod's code crashed. Park it (`_` in front of its name) and send the log to its maker |
| `CRASH: ... at version.dll+0x...` | the loader crashed. Send the whole log in an issue |
| `CRASH: ... at dirttown.exe+0x...` | the game crashed. Park all mods and try again; if it still crashes without mods it is the game (Verify integrity of game files) |
| it ends without a `CRASH` line | the game was closed from outside (antivirus, overlay, another mod loader). Check that only one `version.dll` / loader is in the game folder |

`0xC0000005` is an access violation (code read or wrote memory it should not); the log adds the address.

## Windows Defender or another antivirus removed version.dll

Some antivirus programs guess at any `version.dll` next to a game, because that is how loaders like this one get in.
Windows Defender's guess for loader 2.1.3 was `Program:Win32/Contebrew.A!ml` (the `!ml` means a machine-learning
guess, not a known threat). 2.1.4 and newer scan clean with Defender here. If yours is flagged:

1. Download the newest loader from the Nexus page (Nexus scans every file).
2. Windows Security > Virus & threat protection > Protection history: pick the entry and Restore it, or add the
   game folder under Exclusions.
3. Report it as a false positive at https://www.microsoft.com/wdsi/filesubmission (pick "Software developer" or
   "Home customer", "Incorrectly detected"), so the next signature update knows the file.

The loader changes no files on disk, has no network code, and its source is public.

## First checks

1. The first line names the loader's version. No log at all: `version.dll` is not next to `dirttown.exe`, or the
   game was started from somewhere else.
2. Search the log for your mod's folder name. `mod folder ...\mods\my_truck` means the loader found it.
3. Then look for `kit mod <your mod's name>`: the line with your counts of files and site edits.
4. Then search for `skipped`, `CONFLICT`, `not`, `FAILED`.

A message box in the game shows each problem **once**. To see the messages again, delete
`mods\modloader_notices.txt`.

## The mod is not found

| log line | what it means and what to do |
|---|---|
| *(nothing about your mod)* | its name starts with `_` or `.` (parked), or it is more than three folders deep. Since 2.1.4 a mod one or two folders too deep (`mods\MyMod\my_mod\mod.toml`) is found: the log says `is a folder in a folder` |
| *(the game's MODS button lists it as refused: `mod.toml: format is missing`)* | it is in the game's own mods folder (`AppData\Roaming\Dirt Town\<id>\mods`), which only takes mods in the game's own format. Mods for this loader go in `mods` next to `dirttown.exe`. Since 2.2.1 the loader moves them there at the next start: the log says `was in the game's own mods folder ... moved to` |
| `mods: X is a mod for this loader in the game's own mods folder (...), and mods\X is there too` | the same mod is in both folders: the one in `mods` next to `dirttown.exe` is used. Delete the one in AppData |
| `mods: X.zip holds no mod this loader reads (no mod.toml, override\, sites\ or .dll in it)` | the zip has your files but no `mod.toml` next to them. Add a `mod.toml` with a `name` line |
| `mods: X.zip not used: ...` | a broken zip, a password, or a packing method other than stored / Deflate. Zip it again with Windows or 7-Zip (zip, Deflate) |
| `mods: X.zip: ... skipped (a path that leaves its folder)` | a path with `..` in the zip |
| `mods: X.zip: my_mod is also a folder in mods (or another zip): that one is used, not the zip's` | you have the folder and the zip: the folder wins. Remove one |
| `mod X: enabled = false, not loaded` | `enabled = false` in its `mod.toml` |
| `mod X: needs loader 2.1 or newer (this is 2.0.1), not loaded` | the mod asks for a newer loader with `loader = "..."` |
| `mod X: a locked .dtenc pack for another loader, not loaded` | made for a loader that encrypts its mods. See [COMPATIBILITY.md](COMPATIBILITY.md) |

## The mod is found, but files or site edits are not used

| log line | what it means and what to do |
|---|---|
| `kit mod X: mod.toml not read: ... line N` | a TOML mistake on that line: a missing quote or bracket, or a top-level key written after a `[[site_edit]]` block. Top-level keys go first |
| `kit mod X: skipped, missing props.toml (see its README)` | a file in `needs = [...]` is not in the mod. Check the path and spelling |
| `kit mod X: CONFLICT, machines/foo.toml also comes from Y (X wins)` | two mods give the same file. The folder name that sorts last wins. Use names of your own for new files |
| `kit mod X: N [[catalog]] row(s) not used: loader 3 leaves machines to the game's own mods ...` | the mod has rows for machines (`[[catalog]]`, `[[byte_patch]]` or `[[excavator_bucket]]`). 3.0 does not add machines; the rest of the mod loads. Ship the machine in the game's own format in an `official\` folder: [OFFICIAL_MODS.md](OFFICIAL_MODS.md) |
| `kit: X, edit on F: the text to find occurs 0 times (needs exactly 1), edit skipped` | a `[[site_edit]] find` text is not in the file exactly once. Copy it from the game's file (`dt_files.py get F`), including spaces |
| `kit: X edits F, which is not in the game: skipped` | the `file` of a `[[site_edit]]` is not a game file |

When all is well you see your counts, and when the game reads your files:

```
kit mod My tweaks 1.0: 2 file(s), 1 site edit(s)
read props.toml
override props.toml -> ...\mods\my_tweaks\props.toml (ok)
```

`override ... (FAILED, the game's copy is used)` means the file could not be read from your mod (locked, or deleted
while the game ran).

## Machines

Since 3.0 the loader adds no machines: a machine is made in the game's own format and ships in the mod's
`official\` folder ([OFFICIAL_MODS.md](OFFICIAL_MODS.md)).

| log line / what you see | what to do |
|---|---|
| `kit mod X: N [[catalog]] row(s) not used ...` | an older machine mod. Its machines need a version in the game's own format in an `official\` folder |
| `mod X: its machines in the game's own format -> <folder>` | copied to the game's mods folder; the game's MODS page lists it |
| `mod X: the game loads its machines itself; the loader's version of it is not loaded` | normal: a mod with an `official\` folder is handed to the game whole, and its loader parts (DLL, files) are not loaded. Put those in a second mod folder |
| `mod X: <folder> is in the game's mods folder already, not from the loader: left as it is` | a folder of that name is there that the loader did not make (a hand copy). Delete it, or give yours another name |
| `mod X: the game's mods folder is not there yet` | the game makes it on its first start: start the game once more |
| the MODS page says a mod was refused | the game's own check. The reason is in `%APPDATA%\Dirt Town\<account>\log\run.*.log`, lines starting `mod:`. Check it against the limits in [OFFICIAL_MODS.md](OFFICIAL_MODS.md#the-games-limits), and run `tools/dt_check.py` on the folder |
| a machine is not at the forward station | a machine without a seat is not offered there. The game reads mods only at start: restart after a change |
| a note says a mod is "made for another version of Dirt Town" | its `mod.toml` has a `game = [...]` line without your build: wait for an update of that mod |
| you fall through its deck, dirt falls through its bed | its walk file was made for another version of the model. `python dt_walk.py check` ([MODELS.md](MODELS.md#6-walk-files)) |
| a friend cannot join your session | every player needs the same mods, file for file: compare the content codes on the MODS page |

## The F10 spawner

| what you see | why |
|---|---|
| F10 does nothing, or the log says `not a build this loader knows` | line 2 of the log names your game build. The spawner and code mods' events need a build the loader knows; after a game update, wait for a loader update. Mod files, site edits, Luau and the game's own mods still work. See [GAME_VERSIONS.md](GAME_VERSIONS.md) |
| "get out of the machine first" | staging: the game only brings machines to you on foot. Step out and order again |
| "no longer yours, but it stays" after Remove | a machine the site started with: the game always keeps those. It is no longer yours |
| "removed: off the site and no longer yours" | the machine is gone from the site and the save |
| "this site has no forward station" | pick Bring to me instead of At the station |
| "no room, the site has its 16 buckets and beds" | the game's own limit for that kind (buckets, beds, hoppers). Remove one |
| a row spawns nothing and the note says why | the game's own order refused it. Read the note; `modloader.log` has a `kit:` line for each order |

**Self-test for testers and mod makers.** In a new site, on foot, put a file named `spawner_test.txt` in the `mods`
folder (empty, or with the word `attachments` in it to test those rows too). Within a second the spawner brings and
removes every machine and trailer row one by one (about 7 seconds each), and writes `mods\spawner_test_result.txt`: one line per
row with PASS or FAIL and what came and went, then `done: N PASS, N FAIL`. The same lines are in `modloader.log`
(`spawntest:`). Rows the game itself never spawns on staging (tracked carrier, tipping trailer, wheel loader
bucket, angle plow, pallet forks, jib) are listed as SKIP, not FAIL. The file is renamed to `spawner_test.done`, so it runs once. Use a new site you do not mind: it adds and removes
machines in it. Leaving the site stops the test.

## Dirt falls through a truck or trailer

The game gives loose dirt and gravel **1024 collision boxes** for all the machines on a site together. A site with
a lot of machines goes over that (Cedar Creek's starting fleet does), and then the machines past the 1024th, often the
ones brought out last, hold no dirt: it falls straight through them. The game's own log
(`%APPDATA%\Dirt Town\dirttown.log`) says so once:

```
grains: 1357 collider boxes for 1024 solver slots, the last 333 are not colliders: ...
```

Send back machines you do not use at the forward station, then bring the truck or trailer out again. This is the
game's limit; neither the loader nor a mod can raise it.

## Settings (mod_configs)

| log line | what it means |
|---|---|
| `mod_configs: wrote my_mod.ini with its defaults` | first start with your mod: the file is made from your `[[setting]]` rows |
| `mod_configs: added N new setting(s) to my_mod.ini` | a new version of your mod declares more settings |
| `mod_configs: my_mod.ini changed: read it again` | the player saved the file: read live, no restart |
| `mod_configs: my_mod.ini: "x = y" is not a key it knows: ... stays` | not a key name. The key list is in [CODE_MODS.md](CODE_MODS.md#settings-and-keys) |

## Code mods

| log line | what it means and what to do |
|---|---|
| `code mod loaded: ...\my_mod.dll` | loaded |
| `code mod FAILED to load (error 126): ...` | a DLL it needs is missing. Build with `/MT` so the C runtime is inside |
| `code mod FAILED to load (error 193): ...` | a 32-bit DLL. Build 64-bit |
| `kit: the ... is not what was expected: no <event>` | that event is off on this game build; `Subscribe` returns 0 for it |
| `<mod>: ...` lines | your own `ml->Log` lines |
| a callback faulted | logged the first three times; after five faults the loader stops calling it. Guard your reads of game memory with `__try` / `__except` |

More in [CODE_MODS.md](CODE_MODS.md#threads-timing-and-faults).

## Maps

| log line | what it means |
|---|---|
| `sites: installed my_map.toml -> ...` | copied into the player's sites folder |
| `sites: no player profile yet (first start of the game), waiting for it` | first start on this PC: the site is copied once the game made the profile |
| `sites: ... uninstalled (its mod folder ... is gone)` | the mod was removed, its unchanged site files too |

## Still stuck

Open an [issue](https://github.com/veilednet/DirtTownModLoader/issues) with your `mods\modloader.log` and your
`mod.toml` (the log has your game build and branch).
