# How startup works

1. Read the loader options and identify the game build. Discover folders and ZIPs. A cached ZIP is unpacked again when it changes.
2. Route machine wrappers to the game's local profile folders. Validate loader manifests and resolve folder dependencies. See [format and order](MOD_FORMAT.md).
3. Collect replacement paths, compose text edits and install packaged sites. Enable file interception only if there are replacement paths.
4. Write the startup plan to `mods/modloader.log`. With no native plugins or optional features, gameplay integration stays inactive. Otherwise prepare requested services on a recognized game build.
5. A worker handles player notices and native DLL loading. The loader never replaces itself with a DLL from a mod.

The player still installs one DLL. Feature switches control runtime work. Discovery and file preparation run synchronously during DLL attach so the game's first reads see replacements. Large ZIPs and machine verification can add startup time. The release has no frame-rate or loading-time claims.

## Maintainer checks

From the repository root, build first with `build.bat`. Run `tests\run.bat` for isolated tests using a temporary profile. Maintainers with the matching local archives can add `--local-packages` to check two machine packages, a copied site and merged props.

In a checkout under the game's dev directory, `python -B tests/game_start.py` runs the local game's version command in a temporary directory. It exercises seven startup configurations. For a checkout elsewhere, pass `--exe` with the path to `dirttown.exe` in a folder containing the matching `steam_api64.dll` and `data.pack`. For staging2 with the matching local companion releases, `python -B tests/staging.py` checks all three plugins with extensions off and then on in another temporary profile. It never loads a playable site. See the [release checklist](ROADMAP.md).

Both scripts accept `--exe` to test an archived executable with the installed game's Steam library and data pack. To verify the selected public build and an archived staging2 build, run

```bat
python -B tests/game_start.py --expect 25c710534b58
python -B tests/game_start.py --exe ../builds/staging_3c3449b46d64/dirttown.exe --expect 3c3449b46d64
python -B tests/staging.py --exe ../builds/staging_3c3449b46d64/dirttown.exe
```
