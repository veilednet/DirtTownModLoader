# Making mods for Dirt Town: start here

Everything you need to make a mod that runs on the Dirt Town Mod Loader. No programming is needed for most mods:
a mod is a folder of files plus a short `mod.toml`. Code is only for new behaviour (keys, windows, moving parts).

## Which page do I need?

| I want to... | Read |
|---|---|
| make my first mod, step by step, in a few minutes | [QUICKSTART.md](QUICKSTART.md) |
| see the game's own files to copy and change | [GAME_FILES.md](GAME_FILES.md) |
| replace a picture, sound or setting of the game | [MAKING_MODS.md, step 4](MAKING_MODS.md#4-replacing-and-adding-game-files) |
| add a machine or a trailer with a seat (the game's own format, in the mod's `official` folder) | [MAKING_MODS.md, step 5](MAKING_MODS.md#5-machines) and [OFFICIAL_MODS.md](OFFICIAL_MODS.md) |
| make or change a 3D model (`.mesh`) | [MODELS.md](MODELS.md) |
| add a map | [MAKING_MODS.md, step 6](MAKING_MODS.md#6-sites-maps) |
| add props (posts, signs, fences, walls, buildings) to a map | [MAKING_MODS.md, props](MAKING_MODS.md#props-posts-signs-walls-and-buildings) |
| change a few lines of a big game file | [MAKING_MODS.md, step 7](MAKING_MODS.md#7-editing-a-game-file-instead-of-replacing-it) |
| look up a `mod.toml` key | [MOD_FORMAT.md](MOD_FORMAT.md) |
| write code: keys, windows, cards, my own logic | [CODE_MODS.md](CODE_MODS.md) |
| use the loader from a Luau script, or add Luau functions from a code mod | [LUAU.md](LUAU.md) |
| turn on the tools for mod makers (inspector, hot reload) | [MODDER_MODE.md](MODDER_MODE.md) |
| find where the game keeps a value (the inspector, modder mode) | [INSPECTOR.md](INSPECTOR.md) |
| rebuild a code mod while the game runs | [HOT_RELOAD.md](HOT_RELOAD.md) |
| check a mod in the game's format before starting the game | [tools/README.md, dt_check.py](../tools/README.md#dt_checkpy) |
| see what is coming next for modders | [ROADMAP.md](ROADMAP.md) |
| find out why my mod does not show up or work | [TROUBLESHOOTING.md](TROUBLESHOOTING.md) |
| port a mod made for another loader | [COMPATIBILITY.md](COMPATIBILITY.md) |
| know which game builds and Steam branches mods work on, or say which ones my mod is for | [GAME_VERSIONS.md](GAME_VERSIONS.md) |
| make machines in the game's own mod format, or move an old loader machine mod to it | [OFFICIAL_MODS.md](OFFICIAL_MODS.md) |
| know what the loader does inside the game | [HOW_IT_WORKS.md](HOW_IT_WORKS.md) |
| answers for players | [FAQ.md](FAQ.md) |

## The tools

Four small Python scripts in [`tools/`](../tools) (Python 3.8 or newer, nothing else to install):

| script | what it does |
|---|---|
| [`dt_files.py`](../tools/dt_files.py) | lists the game's data files and copies any of them out, so you can start from the game's own |
| [`dt_mesh.py`](../tools/dt_mesh.py) | shows what is in a `.mesh`, turns a Blender OBJ into a `.mesh`, and a `.mesh` back into an OBJ |
| [`dt_walk.py`](../tools/dt_walk.py) | makes a model's walk file (what you stand on) and keeps its hash right when the model changes |
| [`dt_glb.py`](../tools/dt_glb.py) | turns a `.mesh` into a GLB for the game's own mod packer ([OFFICIAL_MODS.md](OFFICIAL_MODS.md#dt_glbpy)) |


More in [tools/README.md](../tools/README.md).

## Examples to copy

- [`examples/data_mod`](../examples/data_mod): the smallest mod there is, one picture replaced
- [`examples/code_mod`](../examples/code_mod): the smallest code mod, a key, a note and a card
- Cedar Creek (a map with its own props) is a full example of a map mod: its `mod.toml` is commented.

## Words used in these docs

| word | what it means |
|---|---|
| **data** | the game's own files (machines, pictures, sounds, maps), packed in `data.pack`. Every file has a path like `machines/hooklift.toml` |
| **override** | your file at the same path as a game file: the game gets yours instead |
| **class** | one of the game's machine types, with its own physics, controls and code: `hooklift`, `tractor`, `excavator`, `bale_trailer`... |
| **spec** | what the game reads from a machine's file: its mass, engine, wheels, model |
| **official folder** | `official\<folder>\` in a mod: machines in the game's own mod format, which the loader copies into the game's mods folder ([OFFICIAL_MODS.md](OFFICIAL_MODS.md)) |
| **mod id** | your mod's folder name (`my_tweaks`). It names the settings file `mod_configs\my_tweaks.ini` and is the name your code uses |
| **build** (game build) | one exact `dirttown.exe`, named by the 12 hex digits after the game's version: `0.2.0 5c25db8fe242`. The spawner and code mods' events need one of the builds the loader knows; file-only mods and maps work on any build. See [GAME_VERSIONS.md](GAME_VERSIONS.md) |
| **branch** | Steam's `public` or a beta such as `staging` or `staging2`. A branch only points to a build: on 2026-12-11 public is 0.2.0 5c25db8fe242 and staging2 0.2.0 4b79ec0bbdee |
| **walk file** | `<model>.walk.toml`: boxes the player stands on and that dirt rests on, made for one exact `.mesh` |

## The rules that keep every mod working together

1. Never change `dirttown.exe` or `data.pack` on disk. The loader does everything in memory.
2. Never ship `version.dll` or a `mod_configs\*.ini` in your zip. The loader is its own download, and the
   settings files belong to the player.
3. Use names of your own for new files (`sounds/my_tweaks_horn.wav`, not `sounds/horn2.wav`).
4. Put machines in the game's own format in `official\`, never into a map's file.
5. Code mods ask the loader for events. They never patch the game's code themselves.
6. Ship only the files you made or changed, never a copy of the game's data.
7. Write `loader = "3.0"` (or newer) in `mod.toml`, so players with an older loader get a clear message.

Questions, or something these pages do not answer: open an
[issue](https://github.com/veilednet/DirtTownModLoader/issues). If you need an event the loader does not have yet,
ask there too.
