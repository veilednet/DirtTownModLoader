# The game's files

Dirt Town keeps all its data (machines, models, pictures, sounds, maps, settings) in one file, `data.pack`, next to
`dirttown.exe`. A mod changes the game by giving it its own version of one of those files, or a new file. So the
first thing you need is to see the game's own files.

## Getting them out: dt_files.py

[`tools/dt_files.py`](../tools/dt_files.py) reads `data.pack` and copies files out of it. It never writes
`data.pack`. Python 3.8 or newer, nothing to install.

```
python dt_files.py list                          every file (822 in 0.2.0 6567e33bb70c)
python dt_files.py list machines/hooklift        only paths with this text
python dt_files.py get machines/hooklift.toml    one file, to .\game_files\machines\hooklift.toml
python dt_files.py get "machines/*.toml"         every file that matches (* and ? work)
python dt_files.py get ui/machines --out C:\dt   a whole folder, into C:\dt
```

It finds the game by itself when it sits in the game folder (or a folder below it). Otherwise add
`--game "D:\SteamLibrary\steamapps\common\Dirt Town"`.

The paths it prints are the paths your mod uses: `machines/hooklift.toml` in the game is
`mods\<your mod>\machines\hooklift.toml` in your mod.

Use the game's files to learn from and to start from. Ship only what you change or add, never a copy of the
game's data.

**The other way to find a path:** start the game with the loader, play a little, and open `mods\modloader.log`.
Every file the game reads is listed once as `read <path>`.

## What is where

| path | what it is |
|---|---|
| `machines/<class>.toml` | a machine's spec: mass, engine, gears, wheels, cab, its model (`[mesh] file`). Change it with `[[site_edit]]` |
| `machines/<class>.mesh` | its 3D model (see [MODELS.md](MODELS.md)) |
| `machines/<class>.walk.toml` | the boxes you can stand on and that dirt rests on, made for that exact model |
| `machines/<class>_rig.toml`, `*.<tool>.walk.toml` | moving rigs and tools of some machines (excavator, dozer, loaders) |
| `ui/machines/<name>.jpg` | machine pictures, 640 x 480, baseline JPEG |
| `ui/paint/<class>/` | the paint shop's patterns |
| `shop.toml` | the store: one `[row]` per machine with `price` and `tagline` |
| `ship.toml` | what can be spawned: `[items]` maps a kind to the classes it needs |
| `audio.toml` | every sound setting: engines, horns, tools, materials |
| `sounds/` | the sound files: 16-bit PCM WAV at 48000 Hz. A replacement should match the file it replaces (the same channels); change single settings in `audio.toml` with `[[site_edit]]` |
| `props.toml`, `props/` | `props.toml`: the kinds of box props a site can place (posts, signs; see [MAKING_MODS.md](MAKING_MODS.md#props-posts-signs-walls-and-buildings)). `props/`: the models of the player's hand tools (pipes, drill, dynamite, remote) |
| `sites/<site>/<site>.toml` | the game's maps (`valley`, `flower_hill`) |
| `grains.toml`, `materials/materials.toml` | soil, gravel, rock and how they behave |
| `world.toml`, `look.toml`, `vegetation.toml`, `trees.toml` | the world, light, grass and trees |
| `bindings.toml`, `controls.toml`, `key_layouts.toml` | keys and controls |
| `lang/<code>.toml` | the game's text, 24 translations. English is built into the game (there is no `lang/en.toml`). Change single strings with `[[site_edit]]` `find` / `replace` |

## The game's machine classes

The game's own machine classes, from the 0.1.0 data. 0.2.0 has no `machines/tractor.toml` (trailers are listed in
`machines/trailers.toml`), and many stock models have a `.coarse` file next to them.

Since 3.0 the loader does not build mod machines on these classes. Change a stock machine with `[[site_edit]]`; make
a new machine in the game's own format ([OFFICIAL_MODS.md](OFFICIAL_MODS.md)).

| class | what it is | stock model in `data.pack` |
|---|---|---|
| `hooklift` | hook truck (carries a `tipper` box) | yes |
| `truck` | the pickup (2.6 t) | yes |
| `hauler` | the articulated dump truck | yes |
| `dozer` | dozer | yes |
| `excavator` | excavator | yes |
| `large_loader` | wheel loader | yes |
| `compactor` | roller | yes |
| `wheeled_crusher`, `screener`, `feeder` | the crushing line | yes |
| `dirtbike` | dirt bike | yes |
| `tractor` | farm tractor: the only class that tows trailers | no |
| `medium_loader`, `bandvagn`, `snowmobile` | in the game's files but not sold | no |
| `tipper` | the hook truck's dump body (an attachment) | yes |
| `bale_trailer` | flat trailer | no |
| `trailer` | the tipping trailer (file `machines/tipping_trailer.toml`) | no |

Attachments: `excavator_bucket`, `planing_bucket`, `rock_bucket`, `breaker`, `rock_claw`, `tiltrotator`,
`loader_planing_bucket`, `loader_rock_bucket`, `large_bucket`, `forks`.

"No" means the class's `.toml` is there but its `.mesh` is not in the game's data.

## Reading a machine file

The files are TOML. Most keys say what they are. Some notes from the hook truck's file:

```toml
[body]
mass = 10500                          # kg
chassis_half = [1.0, 0.30, 4.13]      # half sizes (x, y, z) of the chassis box, metres
mesh_offset = [0.0, -1.02, 0.095]     # where the model sits against the physics body
cab_seat = [0.55, 1.45, 3.30]         # the driver's eye
[wheels]
front_axle_z = 2.6375                 # axles along z (forward is +z)
radius = 0.54
[drive]
engine_torque = 2000
gear_ratios = [6.0, 3.6, 2.2, 1.4, 1.0]
max_speed = 22
[mesh]
file = "hooklift.mesh"                # in machines/
```

Coordinates are metres, `x` = the machine's left, `y` = up, `z` = forward. A trailer's file starts with
`name = "<class>"` and has a `[frame]` with `eye`, the hitch point.

Change a few numbers at a time and test: the physics is touchy, and a machine that is too light or too strong can
flip or jump.

## Game updates

The files change when the game updates. Mods that replace a whole file (`machines/hooklift.toml`) keep the old
version and can miss new keys. Where you only need a line or two, use a `[[site_edit]]`
([MAKING_MODS.md, step 7](MAKING_MODS.md#7-editing-a-game-file-instead-of-replacing-it)), which edits the game's
current file. After an update, check that each `find` text is still there: `python dt_files.py get <path>`.
