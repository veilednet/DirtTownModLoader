# Upgrading to 4.0

## From 4.0.0 to 4.0.1

Close Dirt Town, back up the existing DLL and replace `version.dll`. Leave your settings in place. Public `25c710534b58` requires a compatible version of each build-specific plugin. Check [game builds](GAME_VERSIONS.md) before using an older plugin.

## On staging2

Use Cab Screen 2.4 and Diesel Smoke 2.1.5 or later. Older versions turn themselves off on a game build they do not know, including staging2 `3c3449b46d64`. Remove or disable earlier copies of a plugin before putting a new ZIP in `mods/`. SDK v6 adds `VehicleForward` and keeps the v5 interface. Plugins that use game-specific data still need their own build support.

The game handles Reload, Workshop, host-provided machines and [native dependencies](OFFICIAL_MODS.md#native-dependencies). Keep each machine in one place to avoid duplicate IDs.

## From 3.x

Back up profiles, settings and the previous DLL with the game closed. Follow [installation and rollback](../INSTALL.txt). Keep your working mod folders. The loader adds missing settings and leaves existing values and comments in place.

| If you used | What changes |
| --- | --- |
| A standard vehicle | You can install its inner official folder directly in the game's MODS location. Use one installation method |
| A ZIP with `official/` | Matching payloads are staged for the game. Outer plugin DLLs are ignored. Split optional extras into a separate package |
| F10 | It stays on, and since 4.1.1 it is on for a clean install too. The loader adds `spawner = true` to a 3.x settings file. Set it to `false` to turn it off. |
| Extra script libraries | Set `extended luau = true` only for trusted scripts. Guard all optional API calls |
| Inspector or hot reload | Enable modder mode. Hot reload also needs its own switch |
| A pinned mod from a different build | Wait for a compatible version. Players no longer enter a group trial |
| `strict game versions`, `no machine limit`, `tailgate lock` | Old entries are ignored. You may remove them |
| An older spare DLL in a mod | v4 never uses it to update itself. Update the main DLL manually |
| A native plugin | API v6 retains the v5 interface. Check `ml->version >= 6` before using `VehicleForward`. The loader skips native code on unknown builds. Confirm subscriptions and optional APIs |
| An old spawn menu subfolder | Install each package directly under `mods/` |
| Old `catalog`, `byte_patch` or `excavator_bucket` rows | These remain unsupported. Use the game's machine format |

If an old INI has confusing comments, move it outside the game folder while the game is closed and launch again to generate fresh defaults. Reapply your preferred keys.
