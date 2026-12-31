# The host's water sent to guests (Dec 30, ~23:31 and ~23:36), staging5 d92831bb5c11
Host: Windows. Guest: Linux/Proton. Both on the loader build that hooks the game's per-guest water sender
(`luau: terrain water sync: host sender game+0xB426B0, queue game+0xB3D150, 32x32 water blocks on` in both logs).
Scripts: `sync_test_step.luau` and `sync_test_render.luau` (the second test's version) on `stats_test_weight`.
Site `flat_test`. The guest joined, then the host spawned the machine. Logs: both games' `mods\modloader.log`.
The raw logs stay with the testers.

## What was wrong
Read from the exe (`d92831bb5c11`):
- The host's game sends a guest water in its host-only `water` frame (kind `0x14`, decoder `0x8aac80`): a count, then
  per record a block id, the packed and raw byte counts (raw is always `0x1000`) and Deflate data that inflates to 1024
  floats, the depths of one 32 x 32 cell block. The guest's game copies them into its water grid (`0xee3840`).
- The per-guest sender (`0xb426b0`, called once per guest by the scheduler at `0xb73a8f`) sends a water record only for
  a block in that guest's queue (`+0x140`) that is also in its water set (`+0x2c0`).
- A block gets there through the queue routine `0xb3d150`, called from the handler of a guest's block report
  (`0xb3d550`). With its last argument 1 it files the block in the water set; the handler does that when the depth
  the guest reports for a block differs from the host's (`0xb3d830`). With 0 it files it in the ground set (`+0x2a0`).
- The game's water writer, which `terrain.add_water` and `remove_water` use, queues nothing. So a host's edit stayed on
  the host's game, and a guest's own edit was reported as different and replaced with the host's copy within 1 to 11 s
  (seen in two-player runs before the fix). The two times the host's water did reach a guest in those runs followed a
  guest report.

## The fix
The loader hooks the scheduler's call to the sender. Just before the game sends to a guest, the loader puts each
32 x 32 block it changed into that guest's queue through `0xb3d150` with the flag 1, the way the game does for a water
mismatch. The game then collects the block, packs it and sends its ordinary `water` frame. Only the host's game edits;
on a guest's game `add_water` and `remove_water` return 0.

## Test 1 (~23:31): two adds
The host added 0.20 m over a 6 m circle at A at 5 s and at B, 30 m away, at 15 s. The guest made no water edits.

| t (s) | A host | A guest | B host | B guest |
|---:|---:|---:|---:|---:|
| 5 | 0.2000 | 0.0000 | | |
| 6 | 0.1323 | 0.1323 | | |
| 9 | 0.0767 | 0.0767 | | |
| 15 | | | 0.2000 | 0.0000 |
| 16 | | | 0.1324 | 0.1324 |
| 19 | | | 0.0767 | 0.0767 |

The guest had each edit at its next reading (1 s later; the loader looks every 100 ms). From 20 s on the two games read
within 0.0001 m over 73 readings.

## Test 2 (~23:36): add, remove, suction, a guest's edit
- A: the host added 0.30 m over 6 m at 5 s (34.05 m3) and removed 0.30 m there at 15 s (6.68 m3, what was left).
  The guest followed both: 0.1672 on both games at 6 s, 0.0000 on both at 16 s.
- B: the host added 0.30 m at 20 s and removed 0.01 m over 3 m every frame from 25 to 35 s (600 calls, 7.414 m3
  counted). The guest had the add at its next reading, 1 to 6 mm deeper than the host's for three readings (0.1728
  against 0.1672 at 21 s, 0.1063 against 0.1050 at 23 s). Both read 0.0000 from 26 to 37 s, and the refill after the
  suction stopped matched to 0.0002 m (0.0212 and 0.0210 at 50 s).
- C: the guest tried to add 0.30 m at 40 s. The loader refused it (0 m3, `terrain.add_water on a guest's game: not
  done ...`), and C stayed dry on both games.
- Over the 117 readings, the differences beyond 0.001 m were the reading in the frame of each host edit (the guest
  gets it on its next reading), B for three readings after its add, and B at 25 s, the first second of the suction
  (0.0729 against 0.0836). The largest after 30 s: 0.0004 m.

## Not tested
- A guest without the loader (it should get the water, since its game applies the frame with its own code).
- More than one guest, a guest that joins after the edits (the game's join sends the water as it is then), and
  edits larger than the 12 m radius one call may make.
- Any game build other than `d92831bb5c11`: the loader checks the sender's bytes and leaves session edits off elsewhere.

## Test 3 (~23:49): test 2 again on the final build
The same scripts on a later build with a reworked `WaterSessionRefused`. Every line of test 2 held: the host's add at A (34.05 m3), its remove (6.68 m3), the add at B and the suction
(600 calls, 7.414 m3); the guest's add at C refused with `terrain.add_water on a guest's game: not done, the host's game
changes the water in a session (loader.is_host())`, C dry on both games. The guest had each change at its next reading
(0.1672 m on both games at 6 s, 0.0000 on both at 16 s). Readings over 1 mm apart: the frame of each host edit, B at 21 s
(0.1672 against 0.1694) and at 25 s, the first second of the suction. After 30 s the largest gap was 0.0001 m over 63
readings.

## Test 4 (Dec 31, ~00:09): `terrain.session_water`
The same scripts on the build that adds `terrain.session_water`, with the render script logging it at start. Both games
read `session_water true` (the guest too, as documented: its edits still do nothing, so a script also checks
`loader.is_host()`). The rest repeated test 3: the host's add at A (34.05 m3) and remove (6.68 m3), the add at B and the
suction (600 calls, 7.415 m3); the guest's add at C refused (0 m3) and C dry on both games; after 30 s the largest gap
between the games was 0.0001 m over 51 readings.
