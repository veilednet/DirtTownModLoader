# water_probe
The test of `terrain.add_water` and `terrain.remove_water` in a multiplayer session, on staging5 `d92831bb5c11`, with a Windows host and a Linux/Proton guest. Not for normal play.

## What was wrong, and the fix
The host's game sends a guest water in its host-only `water` message: blocks of 32 x 32 cells, 1024 depths each, Deflated. It sends a block only when it is in that guest's send queue, and a block gets there only when the guest reports its water there as different from the host's. The game's water writer, which the loader uses, queues nothing. So, in two-player runs without the fix:
- a host's edit stayed on the host's game, and never reached a guest who was already in;
- a guest's own edit was reported as different and replaced with the host's copy within 1 to 11 s;
- the host's water reached a guest only when a guest's report happened to cover it.

The loader now hooks the game's call to its per-guest sender and, just before it, puts the blocks it changed into that guest's queue through the game's own queue routine. The game then packs and sends them as usual. Only the host's game edits water in a session; on a guest's game the calls return 0. The guest had the host's water within a second, for adds, removes and a removal every frame, and the two games then read the same to 0.1 mm.

## Files
- `sync_test_step.luau`, `sync_test_render.luau`: the test of the fix (`results/sync.md`, test 2).
- `results/sync.md`: what the test found, and the addresses and reading of the game's code.

## Running the sync test
1. Give a machine mod item `sync_test_step.luau` as its step script and `sync_test_render.luau` as its render script, on both games; the scripts read its place from a body named `load`. Set `extended luau = true` in `mod_configs\mod_loader.ini`.
2. Check the host's `mods\modloader.log` for `luau: terrain water sync: host sender game+0x... on`.
3. The host loads a site and the guest joins, then the host spawns the machine. Stay a minute.
4. Compare the `water_sync_test:` lines of the two logs: A and B must match from the reading after each host edit, and C must stay dry, with `terrain.add_water on a guest's game: not done` in the guest's log.
