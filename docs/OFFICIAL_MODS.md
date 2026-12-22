# Machines through Dirt Town's MODS page

## Start with the game

Use the guide and examples for the game build you're targeting. Pack your model with the game's tools and put your mod's files together in a folder named for your mod. Its own `mod.toml` contains the game format. Ordinary engine, wheel, cab and machine-script features work without the loader.

1. With Python 3.11 or newer, run `python tools/dt_check.py path/to/my_truck` from the SDK directory for a format 2 package. Treat this as a first pass. It cannot verify behavior or every game rule.
2. Place `my_truck/` directly inside the folder shown on the game's MODS page. Check for `mods/my_truck/mod.toml` in that profile.
3. On staging2 `3c3449b46d64`, press **Reload** on the MODS page. On older builds restart the game. Check the list and try the station. Look for `mod:` lines in the profile's `log/run.*.log` if the game refuses it.
4. Ship that folder. Only list the loader as required if your mod actually relies on one of its features.

## Native dependencies

On staging2 `3c3449b46d64` the game understands dependency rows in a format 2 machine manifest. Reference the other native mod's ID. For example, an attachment pack that needs version 2 of a carrier pack can declare

```toml
[[requires]]
id = "carrier_pack"
min_version = 2
```

Use a separate row per dependency. Avoid duplicates and self-references. The offline checker validates row shape. The game checks that the required mod and version are actually available.

## Workshop and multiplayer

Use the game to subscribe, publish, turn native mods on or off and join a host with different machines. Host-provided content can be temporary. Leave Workshop and session folders to the game. A host's native mod list does not install loader plugins. Leave extended Luau off unless you trust every active script, including any supplied by the host.

For a machine you publish, keep the working copy in a manual game folder. Exclude `workshop.toml` and `.workshop.toml` from loader ZIPs. The loader leaves a published folder in place when it sees either file. Reload refreshes native content. Restart after changing loader packages, wrappers or settings.

## Optional ZIP for players who use the loader

For a collection distributed through the loader, put the same files inside a thin wrapper.

```text
mods/my_truck/mod.toml                     # name = "My truck"
mods/my_truck/official/my_truck/mod.toml   # game manifest
mods/my_truck/official/my_truck/...        # flat game package
```

The loader selects matching payloads by format, stages them, verifies file hashes and installs them for detected local profiles. The game still validates and runs them. An outer `enabled = false` disables this wrapper. Put an optional plugin in its own package.

If the same destination already holds a manual install, that copy wins. A `.modloader` marker identifies managed copies. Edit the source package because edits in a managed copy may be replaced. A previous version and retired copies can remain in `.dt-loader` beside the profile's mods directory. Back these up before removing them. On the first run with no profile, restart after the game creates one.

## Format 2 on 8bc760ee0dcf

Public and staging3 `8bc760ee0dcf` (December 19 and 20) still read format 2 and add a lot to it. A mod that uses any of this is refused on older builds, so publish it as a preview until your players have the build.

- **Trailers.** An item with `[tow_eye]` is towed by any hitch. It has no `[[seat]]` and no `[[track_pair]]`, stands on one axle line (one `[[axle]]` or one `[[bogie]]`, more on staging4) with `mount = "tyre"` on the root body, and may have `[wheels] brake_torque`. The station lists it under trailers. On the earlier staging3 build the table was `[drawbar]`. Rename it, and make its jack a body on a slider worked by a `[[ram]]` with `pump = "hand"` or `"outlets"`.
- **Attachments with moving parts.** Beside `[hooks]` or `[s_pins]` an item can have several bodies, joints, rams, controls, values and a step script. Its rams name no `pump`, the carrier feeds them. It has no `select` control and no cab script.
- **New rows.** `[coupler]`, `[catch]`, `[[plane]]`, `[[panel]]`, `[[value]]`, `[[belt]]`, `[[intake]]`, `[[shaker]]`, `[[jaw]]`, `[[hose]]`, `[hose_look]` and `[[loop_voice]]`.
- **Previews.** PUBLISH PREVIEW puts up a second Workshop item that older builds leave inactive. The game writes `needs_build` itself. Leave it out of your own `mod.toml`.
- **Pictures.** The game takes the picture of every item. It no longer uses a picture file from the mod.
- **Several of a kind.** Players can have many of one machine. Do not look a machine up by its name and expect only one. The second is called `<id>_2`.

`tools/dt_check.py` knows these rules.

## Running gear on staging4

Staging4 `c0b48cb517ec` adds a second kind of running gear, built from single parts.

- `[[wheel]]` is one ground contact, on a strut or a tyre. At most 32.
- `[[frame]]` turns or slides the wheels on it. A signal moves it, or it is free to follow the ground.
- `[[track]]` is a belt over a path of wheels. At most 16.
- `[[motor]]`, `[[gear]]`, `[[diff]]`, `[[clutch]]` and `[[brake]]` join the engine to wheels and tracks by named shafts. At most 64 of each.

A moving frame takes one of the 32 state slots. A seat on these rows needs a `[[motor]]`.

For now these rows need staging4 `c0b48cb517ec` or later. Public `8bc760ee0dcf` does not have them. They cannot be mixed with the older rows. An item with `[[wheel]]` has no `[wheels]`, `[[axle]]`, `[[bogie]]`, `[[track_pair]]`, `[[hydrostatic_drive]]`, `[[wheel_drive]]`, `[[road_drive]]` or `[tow_eye]`, so a trailer stays on the older rows.

The same build also changes trailers. They can stand on several axle lines, turn up to 170 degrees on the pin, have seat controls without a `[[panel]]`, and use more than one hydraulic function fed by the carrier.

`tools/dt_check.py` notes each item that uses any of this. It does not work out which track wheels are raised, so the game may still refuse a track whose grounded wheels differ in radius.

## Format 2 on staging2

Build `3c3449b46d64` adds a carrier's `[bracket]`, an attachment's `[hooks]`, an optional `[bucket]` and hydraulic audio in `[[ram_voice]]`. A bracket needs a driver's seat. A hooked attachment has one body. Use a ram voice or a bed voice on a machine, with only one of those two systems active. These are game features. The old loader catalog and bucket rows remain retired.

Build `4b79ec0bbdee` includes road drive, winches, decks, passenger seats, recovery rings, key fobs and driver rim support. Earlier builds can use the same format number with fewer features. Prefer the matching game guide for field names and limits. [Build IDs](GAME_VERSIONS.md)

## dt_glb.py

`tools/dt_glb.py` turns a `.mesh` (ours or the game's) into a GLB shaped for the game's packer.

```
python dt_glb.py truck.mesh truck.glb --wheel wheel_fl --drop "wheel_??" --drop "chain_*"
python dt_glb.py dump.mesh dump.glb --merge hoist_lo=ram_stage0,ram_stage1,ram_stage2 --node hoist_base=frame@0,1.45,11.05
```

| option | does |
|---|---|
| `--drop PATTERN` | leaves out parts (and their children) whose name matches |
| `--merge NEW=A,B,C` | joins parts into one |
| `--parent CHILD=PARENT` | hangs a part from another, where it stands |
| `--rename OLD=NEW` | renames a part (a `[[body]]` mesh, a link) |
| `--wheel PART[=NAME]` | makes PART the wheel node: at the root, unturned, nothing under it |
| `--node NAME=PARENT@X,Y,Z` | an empty node, a pin for a link or cylinder |
| `--keep-empty` | keeps parts with no triangles |

In Python, `dt_glb.Model` does the same and more (`reframe` a part around a pin, `world`, `children`), which is how
our own build scripts make every official item from the loader models.
