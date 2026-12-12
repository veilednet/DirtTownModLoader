# Compatibility with other mods and loaders

Dirt Town has several mod loaders, made by different people for different needs. This page says plainly what this
loader reads, what it does not, and how a mod made for another loader can be made to load here. It is not a
recommendation for or against any other project.

## Only one version.dll

Every one of these loaders gets into the game the same way: a `version.dll` next to `dirttown.exe`, which Windows
loads with the game. There can be only one file with that name in the folder, so **only one of these loaders can
run at a time**. Installing another loader replaces this one (and the other way round), and its mods then stop
loading.

If an old mod zip puts an older copy of *this* loader next to the game, that is fine: the newest copy in
`mods\*\loader\version.dll` puts itself back at the next start. That only works between versions of this loader.

## What this loader reads as it is

| layout | read? | notes |
|---|---|---|
| `mods\<name>\mod.toml` with game files next to it, by their data paths | yes | the main format; unknown `mod.toml` keys are ignored |
| `mods\<name>\override\<data path>` (with or without a `mod.toml`) | yes | only `override\` is served |
| `mods\<name>\sites\<site>\...` | yes | copied into the player profiles |
| `mods\<name>\*.dll` | yes | loaded at start, like any code mod (see below) |
| any of the above zipped, in `mods\` | yes | the mod may be at the zip's top, in one folder, or under `mods\<name>\` |
| mods made for the Dirt Town Spawn Menu kit (`mod.toml` with `[[site_edit]]`, `needs`, `enabled`) | yes | also from the kit's own `DirtTownSpawnMenu\mods\` folder next to the game; the kit's installer is not needed. Their `[[catalog]]` and `[[byte_patch]]` rows are not used since 3.0 (the log says so); the rest loads |
| `mods\<name>\official\<folder>\` (machines in the game's own format) | yes | copied into the game's mods folder ([OFFICIAL_MODS.md](OFFICIAL_MODS.md)) |
| `mods\<name>\` with game files but **no** `mod.toml` and **no** `override\` | no | add a `mod.toml` with a `name` line, or move the files into `override\` |
| a zip with game files but none of the above | no | the player is told it holds no mod this loader reads |
| folders with a `mod.json` and no `mod.toml` / `override\` (plugins for another runtime) | no | the player is told once |
| locked `mod.dtenc` packs | no | they need the loader they were made for; the player is told once |
| changes to `dirttown.exe` or `data.pack` on disk | - | see "Tools that patch the game's files" below |

About DLLs: this loader loads every `.dll` at the top of a mod folder. A DLL made for another loader's API will be
loaded too, but the API it expects is not there, so at best it does nothing. If you keep such folders around, park
them (`_` in front of the name) while you use this loader.

## Notes on specific loaders

These notes describe formats as far as they matter for loading here. Each project has its own documentation; read
it for the full picture.

- **dirttown-launcher** (MRNICEGUY / Componentopierce): a launcher with its own `version.dll`. Its mods are
  `mods/<id>/` overlay folders with a `mod.toml`. A data mod in that layout, with its files at their game data
  paths, is the same shape as this loader's main format and should load here as it is (keys this loader does not
  know are ignored). Vehicles that such a mod adds as rows in a site file stay site rows here too: they appear on
  that site only, not at the station or in the spawner. Locked `.dtenc` packs cannot be read by this loader.
- **RaresKeY Runtime**: a `version.dll` runtime that runs on the public branch, with plugins described by a
  `mod.json` next to a DLL. This loader does not provide that runtime's API, so its plugins do not work here as they
  are. A plugin that uses its `hook_call` can be ported with little work: `HookCall` in this loader's SDK (2.0.3)
  takes the same call site, expected target, function and original, and works on the public branch too. See
  [CODE_MODS.md](CODE_MODS.md#hooking-a-call-hookcall).
- **masterknack ModLoader**: a launcher plus a hook DLL, made for the public branch. Mods made for it go through its
  launcher; this loader does not read them.
- **Mod Manager v1.1**: changes `dirttown.exe` and `data.pack` on disk. See the next section.

## Tools that patch the game's files

This loader never writes `dirttown.exe` or `data.pack`; it changes the game in memory only, and only after checking
that the exe is the build it was made for. A tool that patches `dirttown.exe` on disk changes the file's size, so
this loader treats it as an unknown build: data mods, sites and code DLLs still load, but the spawner and code-mod
events stay off, and the player is told once, with how to fix it.

To go back to the game's own files: Steam > right-click Dirt Town > Properties > Installed Files > Verify integrity
of game files. Steam then restores both `dirttown.exe` and `data.pack`.

## Which game build

The loader goes by the game's build, not the Steam branch: on 2026-12-11 public is 0.2.0 5c25db8fe242 and staging2
0.2.0 4b79ec0bbdee. Details, and how a mod says which builds it is for: [GAME_VERSIONS.md](GAME_VERSIONS.md).

| | another build | d688fe6ae923, 6567e33bb70c, 48a77946f76f, 5c25db8fe242, 4b79ec0bbdee |
|---|---|---|
| file overrides, `[[site_edit]]`, sites | yes | yes |
| code mod DLLs are loaded (unless their `game` line leaves the build out) | yes | yes |
| code-mod events | no | tick, frame, draw_item, cab_screen, camera |
| `HookCall` (a code mod hooks a call itself, with its own addresses) | yes | yes |
| machines in the game's own format (`official\`, [OFFICIAL_MODS.md](OFFICIAL_MODS.md)) | yes | yes |
| the F10 spawner | no | yes |
| the loader's line on the main menu | no | yes |

The file reader the overrides use is found by its bytes, so it usually survives game updates; the spawner and the
events are tied to each build and come back with a loader update.

## Make your mod work with this loader: a checklist

For authors of mods made for another loader (or for none) who want them to load here too. Most of this is also good
practice for any loader.

1. **Lay the files out by game data path**, in a folder with a `mod.toml` (or inside an `override\` folder):
   `mods/<your_id>/props.toml`, `mods/<your_id>/ui/...`. The log's `read <path>` lines show the paths the game
   reads.
2. **Add a `mod.toml`** with at least:
   ```toml
   name = "Your mod"
   version = "1.0"
   loader = "3.0"
   ```
   Keys meant for another loader (`id`, `depends`, ...) can stay: this loader ignores them.
3. **Zip it as `mods/<your_id>/...`**, a normal zip. Players can drop it into `mods` or drag its `mods` folder into
   the game folder.
4. **Do not ship a `version.dll`**, a launcher or an installer, and **do not patch `dirttown.exe` or `data.pack` on
   disk**.
5. **Vehicles: use the game's own format** in an `official\` folder ([OFFICIAL_MODS.md](OFFICIAL_MODS.md)), rather
   than rows in a site file. They then work on every map, at the forward station and in the spawner. See
   [MAKING_MODS.md](MAKING_MODS.md#5-machines).
6. **Edit rather than replace** big shared files where you can (`[[site_edit]]` with `find` / `replace` or `append`),
   so two mods can change the same file.
7. **Use names of your own** for new files and rows, so nothing collides with another mod. Check the log for
   `CONFLICT`.
8. **Code**: a DLL at the top of the mod folder is loaded at start. To run at the game's moments without patching the
   game yourself, use the events in `sdk/modloader.h` ([CODE_MODS.md](CODE_MODS.md)); a DLL that makes `MLBind()`
   return null simply does nothing when the loader is not there.
9. **Settings**: declare them as `[[setting]]` rows; the loader writes `mod_configs\<your_id>.ini` for the player.
   Do not ship the `.ini`.
10. **Test** with the loader: read `mods\modloader.log` for skipped edits, rows not used, conflicts and the files the game read.

If something in your mod cannot be expressed in this format, open an issue on
https://github.com/veilednet/DirtTownModLoader and describe what it needs.
