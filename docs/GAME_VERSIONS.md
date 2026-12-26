# Game builds

Use the build ID visible in the menu or the first lines of `mods/modloader.log`. Several builds share a version number. Steam branch names can change.

| Recognized build IDs | Machine format |
| --- | --- |
| `b9b1e6c63227`, `778e4f870e24`, `c0b48cb517ec`, `8bc760ee0dcf`, `6b14b4017d86`, `a6b08be93651`, `2d4db417ddf2`, `25c710534b58`, `3c3449b46d64`, `4b79ec0bbdee`, `5c25db8fe242`, `48a77946f76f` | 2 |
| `6567e33bb70c`, `d688fe6ae923` | 1 |

4.1.5 adds staging5 `b9b1e6c63227` (Steam 27678834). The order is at site+0xDFD0 and the account at +0xDFD8, both through pointers as on 778e4f870e24, and so are rain, wetness and season (an object at +0x7B8) and the mission's records (+0xAC8). Snow is its own object here (+0x7A8, the value at +4); on 778e4f870e24 it still sits in the site at +0x7AC. It passes the isolated startup checks and was played in single player by its contributor with the spawner (bring and paid delivery); multiplayer was not tried. The loader still exposes SDK v5.

4.1.3 adds staging4 `778e4f870e24` (Steam 27634278). Most site offsets moved. The account with the station's owned rows, the station's order, the rain and wetness, the mission's records and some more moved out of the site into objects of their own, and the site keeps a pointer to each. A native plugin that reads them has to follow that pointer. The position method stays in slot 31 and the lists still use counts. The loader still exposes SDK v5.

4.1.2 adds staging4 `c0b48cb517ec` (Steam 27601761). Site lists still use counts. The machine position method moved from slot 30 to 31, the site offsets changed and mission tasks shrank from 480 to 360 bytes. Plugins reading game memory need their own build checks. The loader still exposes SDK v5.

4.0.1 adds Dirt Town 0.2.0 public `25c710534b58` (Steam 27366926). It retains `3c3449b46d64` (Steam 27345207), which shipped on staging2 and then public. All seven Windows executables passed isolated startup checks. These checks do not exercise gameplay or multiplayer. Machine fields can differ even within a format.

4.1.0 adds `8bc760ee0dcf` (Steam 27535554), staging3 since December 19 and public since December 20. Cab Screen, Diesel Smoke and Dirt Town Trainer need their own update for it and stay off until then.

On `8bc760ee0dcf` the lists in the site (machines, owners, simulators, jobs) are a pointer and a count. Before they were a pointer and an end. A native plugin that reads them itself must change with it. `MachineCount` and `MachineAt` in the SDK work on every supported build.

4.0.6 adds staging3 `6b14b4017d86` (Steam 27489676, December 17). On it use Cab Screen 2.5.0, Diesel Smoke 2.1.8 and Dirt Town Trainer 1.6.0. 4.0.4 adds staging3 `a6b08be93651` (Steam 27427751, December 15). On it use Cab Screen 2.4.3, Diesel Smoke 2.1.7 and Dirt Town Trainer 1.5.9. On the earlier staging3 `2d4db417ddf2` Cab Screen 2.4.2 and Trainer 1.5.8 or later work. Omit `origin` on the root body, even when all three coordinates are zero. Child bodies can still have a local origin.

Each plugin must support the running executable. On `25c710534b58` use Cab Screen 2.4.1, Diesel Smoke 2.1.6 and Dirt Town Trainer 1.5.7 or later. Older ones turn themselves off there. Mods pinned to `3c3449b46d64` are skipped on the newer build.

A loader mod may pin one build with `game = "3c3449b46d64"` or list several with `game = ["4b79ec0bbdee", "5c25db8fe242"]`. Matching accepts prefixes of at least seven digits. Use full IDs for clarity. Leave the key out for a portable package.

On a mismatch the package is skipped. Unknown builds skip native plugins and optional gameplay features. The loader still attempts compatible data mods and sites. Overrides require a recognizable file reader. [Developer testing](MODDER_MODE.md) allows a single named exception to a manifest pin.
