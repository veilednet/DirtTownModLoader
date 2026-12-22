# Troubleshooting

Start with `mods/modloader.log` beside the game. It is rewritten each launch. Copy it before restarting. Check the game ID, the line beginning with `Plan` and your folder ID.

| Symptom | Check |
| --- | --- |
| Game will not start, or error `0xc0e90002` | Windows is blocking `version.dll`. See [below](#windows-blocks-the-loader) |
| No log | Verify the DLL is beside `dirttown.exe` and the game can write to `mods/` |
| Machine missing | Check it is in the folder shown on the MODS page, not in `mods/` beside the game. Read the game's MODS page and its `log/run.*.log` under the profile. Check the format and any manual copy with the same name |
| Package skipped | Look for a missing file, missing or circular dependency, game pin, loader minimum or disabled folder |
| File change missing | Search the log for the file, `CONFLICT` and `exactly 1`. Check the winner and the current base text |
| No "Mod Loader active" on the main menu | The DLL is not loaded, or this loader does not know the game build. Read the first lines of the log |
| No log on Linux or Steam Deck | Proton uses its own `version.dll`. See [below](#linux-and-steam-deck) |
| Download deleted or flagged as a virus | See [below](#a-virus-scanner-flags-the-download) |
| F10 does nothing | If the main menu says "F10 menu off", enable `spawner = true`, restart, enter a site and check the key binding. If a note says the menu ran into an error, send `mods/modloader.log` |
| Missing script tables | Confirm the game build and `extended luau` setting. Leave it off for untrusted scripts |
| Site update missing | Check for a manual or edited copy. Back it up and move it aside before retrying |
| Crash after adding a mod | Exit, prefix its ZIP or folder with `_` and restart. Restore your previous DLL if needed |

## Windows blocks the loader

Error `0xc0e90002` means a Windows code policy refused to load a file. The loader's DLL is not signed, so Smart App Control on Windows 11 can block it. Other security software can also stop it without showing this code.

1. Move `version.dll` out of the game folder and start the game. If it starts now, the DLL was the cause.
2. Open Windows Security > App & browser control > Smart App Control to see if it is on. Protection history lists what was blocked.
3. Smart App Control has no exception list for single files. If it is the cause, the loader cannot run while it is on. Turning it off lowers protection for the whole PC, so that is your choice. Machines made for the game's MODS page still work without the loader.

## A virus scanner flags the download

The loader is an unsigned DLL that loads into the game and changes code in its memory. Scanners can flag that pattern without finding anything known. Only use the files from the Nexus page or this repository's releases. If your scanner still removes one, report it as a false positive to the scanner's maker, or build the DLL from the source here.

## Linux and Steam Deck

Under Proton the game gets Wine's own `version.dll` unless you ask for the one in its folder. In Steam open Properties > Launch Options and enter

```
WINEDLLOVERRIDES="version=n,b" %command%
```

Start the game once, then check that `mods/modloader.log` exists. The loader is tested on Windows only, so please include the log and your Proton version in a report. There is no macOS version.

For a useful bug report include loader version, game ID, enabled options, smallest mod set that reproduces it and relevant log lines. Remove private paths and account IDs.
