# Helping with the Dirt Town Mod Loader

Anyone can help. Fork the repo, make a branch and open a pull request against `main`.

## What helps most

- Play testing after a game update. Updates get done here first, so what helps is finding, fixing or adding what got missed
- Fixes for open [issues](https://github.com/veilednet/DirtTownModLoader/issues)
- Small features people ask for. For anything big open an issue first so nobody does work that cant go in

## Pull requests

- One fix or feature each, as small as you can
- Say what it does, why, which game build you tried it on and what you did not test
- Source only. No DLLs, zips or other built files
- Keep the older game builds and existing mods working
- Run `build.bat` and `tests\run.bat` before you open it
- Only send code you are allowed to share. It goes in under this repos [license](LICENSE)

## What happens next

Every line gets read before anything is built. After that it gets built from source and tested. If its good it goes in
and you get credited in the changelog.

These take longer: new network use, starting other programs, writing outside the game and profile folders,
`third_party`, build scripts and very big changes.

## Releases

Releases are only built from this repo and only posted on its
[releases page](https://github.com/veilednet/DirtTownModLoader/releases) and [Nexus](https://www.nexusmods.com/dirttown/mods/87).
If you got it anywhere else its not from here.
