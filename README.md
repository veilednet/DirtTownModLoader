# Dirt Town Mod Loader

**4.1.9** for Windows x64 supports staging5 `d92831bb5c11` (Steam 27700264), the earlier staging5 `b9b1e6c63227` (Steam 27678834), staging4 `778e4f870e24` (Steam 27634278), the earlier staging4 `c0b48cb517ec` (Steam 27601761), public and staging3 `8bc760ee0dcf` (Steam 27535554), the earlier staging3 `6b14b4017d86` (Steam 27489676), the earlier public `25c710534b58` (Steam 27366926) and staging2 `3c3449b46d64` (Steam 27345207). The loader handles file replacements, text edits, packaged sites and native plugins. Check [game builds](docs/GAME_VERSIONS.md) for older versions and plugin compatibility.

**Making a machine?** Start with Dirt Town's [own mod format](docs/OFFICIAL_MODS.md). The game loads the machine, runs its standard Luau scripts and lists it at the station. Use the game's MODS page, Reload and Workshop for native content. None of those features requires this DLL.

| What you're doing | What to use |
| --- | --- |
| Adding a vehicle, implement, cab script or other supported machine feature | The game's tools and MODS folder |
| Replacing a picture, editing a stock machine or combining prop entries | [Data mod](docs/QUICKSTART.md) |
| Shipping a site with its assets | [Site package](docs/MAKING_MODS.md) |
| Adding in-game behavior that needs native events | [Plugin SDK](docs/CODE_MODS.md) on a supported build |
| Opening a machine menu anywhere | F10 spawner |
| Accessing the world from a trusted script | Optional [extended Luau](docs/LUAU.md) |
| Inspecting a site or rebuilding a plugin while testing | [Modder mode](docs/MODDER_MODE.md) |

## Players

Use the **player ZIP**. Close the game, back up your profiles and existing loader, then copy only `version.dll` next to `dirttown.exe`. Put trusted loader mods in `mods/` beside the executable and restart. Use one ZIP or one folder per mod. Prefix it with `_` to disable it.

Read [installation and rollback](INSTALL.txt) before upgrading. The first launch creates `mod_configs/mod_loader.ini`. F10 is on by default. Extended Luau and developer tools are off. Existing settings are preserved. [Changes from v3](docs/COMPATIBILITY.md) and [troubleshooting](docs/TROUBLESHOOTING.md) cover older packs.

## Authors

Unpack the **SDK ZIP** in a work folder. [Choose a format](docs/README.md), try an example, then ship only your own mod. Leave the DLL and player settings out of your release. The SDK keeps API v5 and adds [vehicle direction](docs/CODE_MODS.md#the-api-table-mlapi) in v6.

## Building the loader from source

Use the repository checkout, Visual Studio with Desktop development with C++ (x64) and Python 3.11+. From the repository root run

```bat
build.bat
tests\run.bat
python -B tools\package.py
```

The build stays under `build/v4/`. Packaging writes separate player and SDK ZIPs to `build/v4/release/`. See [runtime and test notes](docs/HOW_IT_WORKS.md) for additional local checks.

## Helping out

The community helps keep this up to date. Fixes, new game builds and features are welcome as pull requests, see [CONTRIBUTING.md](CONTRIBUTING.md).

[License](LICENSE)
