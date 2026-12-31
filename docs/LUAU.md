# Extended Luau (optional)

Dirt Town provides its own machine scripting API. Start with [the game format](OFFICIAL_MODS.md).
For extra tables on a supported build, set `extended luau = true` in `mod_configs/mod_loader.ini` and restart.
This applies to all installed scripts. Enable it only with trusted packages. The F10 menu is independent.

## Contents

- [Using it](#using-it)
- [The `loader` table](#the-loader-table)
- [The `world` table](#the-world-table)
- [The `terrain` table](#the-terrain-table)
- [The `store` table](#the-store-table)
- [Format 2: step, render and cab](#format-2-step-render-and-cab)
- [Multiplayer and players without the loader](#multiplayer-and-players-without-the-loader)
- [For code mods](#for-code-mods)
- [How it works](#how-it-works)
- [Log lines](#log-lines)

## Using it

Check that the table is there, so the mod still works for players without the loader:

```lua
if loader then
    loader.log("my mod: loader", loader.version, "on game", loader.game_id)
end

function step(dt)
    if loader then
        local p = loader.player_pos()          -- a vector, or nil
        ...
    end
end
```

Do not name a variable `loader` yourself: it would hide the table in that part of your script.

## The `loader` table

| Name | Where | What |
| --- | --- | --- |
| `loader.version` | anywhere | The loader's version, `"4.0.1"`. |
| `loader.game_id` | anywhere | The game build's id, the 12 hex digits on the main menu (`"6567e33bb70c"`). |
| `loader.game_version` | anywhere | The game's version, `"0.2.0"`. |
| `loader.log(...)` | anywhere | Writes its arguments, as `tostring` shows them, to `mods\modloader.log` as `luau: ...`. |
| `loader.key_held(mod, setting)` | anywhere | True while a key of your mod's `[[setting]]` list (in `mod_configs\<mod>.ini`) is down and the game is in front. |
| `loader.key_pressed(mod, setting)` | anywhere | True once each time that key goes down (since your mod last asked). |
| `loader.show(id, text [, seconds])` | anywhere | A line of text on screen, on the loader's paper slip at the left. It stays `seconds` (1 by default), so a script that shows it every tick keeps it up; one line per `id`, 16 at most; `loader.show(id, nil)` takes it off. Only on this player's screen. |
| `loader.marker(id, x, y, z, text [, seconds])` | anywhere | A label pinned to a point in the world: a pin and a small paper tag with the text and the distance, drawn where the game's camera sees the point. Kept for `seconds` (1 by default, so a script calling it every tick keeps it up); `loader.marker(id, nil)` takes it off. Up to 32. Only drawn on this player's screen. |
| `loader.gauge(id, label, value [, min, max [, seconds]])` | anywhere | A bar on screen, on a paper slip at the right: the label, a bar filled from `min` (0) to `max` (1), and the value. Kept for `seconds` (1 by default, so a script that sets it every tick keeps it up); `loader.gauge(id, nil)` takes it off. Up to 12. Only on this player's screen. Loader 2.4.0. |
| `loader.spawn(item [, "station"])` | anywhere | Orders a shop item (its row name, `"dozer"`, or a mod's item id) the way the F10 spawner does, beside you or `"station"` at the forward station. It runs in the next frame, not inside the script; true when queued, and `mods\modloader.log` says what came (`spawner: ...`). |
| `loader.toast(text)` | anywhere | A short note at the top of the screen. |
| `loader.player_pos()` | anywhere | Where the local player is, as a vector (seated: the machine's place); `nil` before a site runs. |
| `loader.controlled()` | anywhere | The name of the machine the local player drives (`"lowboy_2"`), or the walker's on foot; `nil` when none. |
| `loader.session()` | anywhere | Multiplayer: `{ online = true while this game is in a session, host = this game is the host (true in single player), player = this game's player number, 0 for the host }`. Loader 2.3.1. |
| `loader.is_host()` | anywhere | True when this game changes the world: single player, or the host's game in a session. Loader 2.3.1. |
| `loader.simulator(name)` | anywhere | Multiplayer: the player number whose game simulates that machine (its driver's, the host's when nobody drives it; 0 in single player), `nil` when there is no such machine. Loader 2.3.1. |
| `loader.simulated_here(name)` | anywhere | True when this game simulates that machine (always in single player): only there does its `step` run and may a script move it. Loader 2.3.1. |
| `loader.stats()` | anywhere | How fast the game runs, timed by the loader over the last 60 frames and the last 60 simulation ticks: `{ fps, frame_ms, frame_ms_max, tick_rate, tick_ms, tick_ms_max }`. `tick_rate` is ticks a second (60 when the simulation keeps up, less when it is behind; on a guest's game in a session it read a steady 30 in our test, whatever the frame rate); `_ms` are the average and the longest gap between two. All six fields are always there, so `loader.stats().tick_rate < 55` never errors. Check for 0 first, since `fps < 30` is also true when there is no reading. A field is 0 when there is no reading yet: before two samples exist, while nothing has come for a second (the simulation stops while the game is paused), and for the first tick or frame after such a gap, because the window starts again then so that the readings after a pause are not dragged down by it. Timed by the loader, not the game's own timers. Loader 4.1.8. |

"Anywhere" means the file's top level, `start()`, `step` and `render`, as in the game's own table.

## The `world` table

The site: what is on it and what scripts may change. It requires extended Luau. Check `if world then`.
The readers give what this player's game holds right now and return nil before a site runs. The functions that
change something (`move`, `remove`, `complete_job`, `add_money`, `set_weather`) act on the host's game only; on a
guest's game they do nothing. See [Multiplayer](#multiplayer-and-players-without-the-loader).

| Name | What |
| --- | --- |
| `world.tick()` | The site's clock in simulation ticks, 60 a second. |
| `world.weather()` | `{ season = "summer" / "fall" / "winter" / "spring", temperature = deg C, rain = mm/h, snowfall = m/h, wetness = 0..1 }` |
| `world.machines()` | Every machine on the site, in the game's order: a list of `{ name = "dozer", position = vector }`. Walkers (players on foot) are in the list too. |
| `world.find(name)` | One machine by its exact name (`"lowboy_2"`): `{ name, position }`, or nil. |
| `world.nearest(position [, part])` | The machine nearest a point, and its distance in metres. `part` keeps only names that contain it (`"loader"`). |
| `world.remove(name)` | Takes a machine off the site, with what it carries, through the game's own removal. Runs in the next frame; true when queued. The log says `luau: world.remove("name"): removed` (or that the game kept it). In a game with others, call it on the host's game. |
| `world.jobs()` | The site's job, one entry per task: `{ name, sheet, material, x, z, width, length, yaw, done, progress }`. `x`/`z` is the middle of the task's area, `width`/`length` its size in metres, `yaw` its turn in degrees, `sheet` the line on the job sheet, `material` what it wants (gravel), when it names one. `progress` is the game's own measure (0 to 1); `done` is true once the game counts the task done (its done record). An empty list on a site without a job. Read-only. |
| `world.complete_job(name)` | Marks the task called `name` done, in the next frame. It first goes through the game's own claim step (the one a player's crew uses); for tasks the game measures from the ground (dig, gravel, level), which refuse a claim, it writes the game's done record the same way the claim step does. `world.jobs()` then reports it done and the game's progress goes to 1. True when queued, false for no task of that name. No pay comes with it: use `world.add_money` for that. Call it on the host's game. |
| `world.money()` | The balance in this player's game (the one the corner of the screen shows). |
| `world.add_money(amount)` | Adds to it (a negative amount takes) and returns the new balance. The site saves it. In a game with others, call it on the host's game: the host keeps the money. |
| `world.move(name, x, z [, yaw])` | Puts a machine down at (x, z), facing `yaw` degrees, with the game's own put-down (the ground's height; what it carries comes along). It runs in the next frame, not inside the script; true when queued, false for no machine of that name. The log says `kit: <name> moved by a script to (x, z)`. |
| `world.info(name)` | Another machine's readings, the same ones its own script gets from `machine.*`: `{ name, running, rpm, speed, forward_speed, throttle, load, wet, occupied, stalled, towing }`. Only for machines made in the game's machine format (like the script's own machine); the game's built-in machines (dozer, walkers, hooklifts...) give nil, their readings are kept elsewhere. |
| `world.events([cursor])` | What happened on the site since `cursor`: a list of `{ n, kind, name, tick }` and the new cursor. `kind` is `"added"` / `"removed"` (a machine came onto or left the site; `name` is the machine), `"boarded"` / `"left"` (the machine `loader.controlled()` names changed; on foot is no machine) or `"site"` (`name` is `"entered"` or `"left"`). Call it with no cursor to get only the cursor (start from now), then pass the cursor back each time. After the first request the loader looks once a tick and keeps the last 256 events. Loader 2.4.0. |
| `world.set_weather{ season, temperature, rain, snowfall, wetness }` | Holds the given values on the site every tick (the rest stay the game's), the same values the game's own season choice sets, and starts or stops the rain and snow with them; `world.set_weather(nil)` gives the weather back to the game. On staging 0.2.0 the game shows no falling snow or rain for any weather, its own included: lying snow comes only from a site's starting snow row. On this player's game only. |

```lua
if world then
    local w = world.weather()
    if w and w.season == "winter" then loader.toast("Cold one today: " .. w.temperature .. " C") end
    local near, d = world.nearest(machine.body("frame"):position(), "loader")
    if near and d < 10 then loader.log("a loader is close:", near.name) end
end
```

Where the loader finds these on a new game build: the site's clock and weather come from the instructions of the
game's own `weather: tick ...` log line, and the machine list from the loader's site figures. `mods\modloader.log`
says `luau: world: site tick +0x..., temperature +0x..., ...` at start.

## The `terrain` table

The ground, through the same queries the game's own `body:height()` and `body:ground()` use, but at any
point of the site. These return nil (or 0) before a site runs.

| Name | What |
| --- | --- |
| `terrain.height(x, z)` | The ground's height in metres at that point. |
| `terrain.material(x, y, z)` | The material at that point, as its name and id (`"dirt", 12`), or nil in the open air. Ask a little below the ground: `terrain.material(x, terrain.height(x, z) - 0.2, z)`. |
| `terrain.dig(x, z, radius, depth)` | Lowers the ground within `radius` metres (12 at most) by `depth`, softened at the edge, eating down through the layers. Returns the cubic metres taken. |
| `terrain.fill(x, z, radius, height [, material])` | Raises it by `height` onto the top layer; `material` is a material id (from `terrain.material`) for a new top layer. Returns the cubic metres added. |
| `terrain.flatten(x, z, radius, level)` | Brings the ground to the height `level`. Returns the cubic metres added (negative: taken). |
| `terrain.water(x, z)` | Metres of standing water over the ground at that point (0 when dry), or nil when the point is off the site or the game build is not supported. Only on the public build `8bc760ee0dcf`, staging4 (`c0b48cb517ec`, `778e4f870e24`) and staging5 (`b9b1e6c63227`, `d92831bb5c11`). It includes a change the game has queued but not applied yet. Loader 4.1.8. |
| `terrain.add_water(x, z, radius, depth)` | Puts `depth` metres of water on every cell within `radius` metres (12 at most; `depth` 100 at most, and no cell is given more than 100 m: a cell already that deep is left alone). Two calls on the same cell add up. Returns the cubic metres added; 0 where unsupported. In a multiplayer session only on the host's game, which sends the water to the other players: see below. Loader 4.1.8. |
| `terrain.remove_water(x, z, radius, depth)` | Takes up to `depth` metres off every cell within `radius` (12 at most). Returns the cubic metres taken, as the depth showed when written. Water flows back: a pond refills the cells within a few steps, and in tests only about a third of the counted volume stayed away, so repeat the call each tick for a suction effect and count what you removed after the refill. In a multiplayer session only on the host's game, which sends the change to the other players: see below. Loader 4.1.8. |
| `terrain.session_water` | `true` when this game's water sender was found, so in a multiplayer session the host's `add_water` and `remove_water` reach the other players; `false` where it was not found; `nil` on loaders before this one. It is `true` on a guest's game as well, where the calls still do nothing: check `loader.is_host()` too. It is set when the script starts: if the sync turns itself off after a fault (the log says `sync is off`), a script already running still reads `true`, and its edits in a session return 0. New after loader 4.1.9. |

The changes go through the game's own ground edits: the game applies them on its next tick (so `terrain.height` reads the new ground a tick later), and the ground's look, its physics and what other players are sent follow as they do for a bucket's cut. The game keeps a budget of edits; a very large change in one go can be dropped (`ground: edit budget exceeded` in the game's log). The site saves the changes. Edits made in a site's first 3 seconds (while it loads, which would undo them) are held and applied then, and return 0. Machines and players on the changed ground settle onto it (tested: a dozer dropped into a pit dug under it).

Water (`terrain.water`, `add_water`, `remove_water`) is only on the builds where the loader finds the game's water writer at start; the log line `luau: terrain water: set depth game+0x...` says whether it was found, and where it was not nothing is held either. Edits go through that writer, which has an edit budget: past 0x20000 pending changes it drops them, so the loader stops at half of that, to leave room for the game's own changes, and logs it once. Water edits made while the site loads are held apart from the ground ones, 64 at most, and a call like the one before it (same place, same kind) keeps the larger depth instead of adding up. In a multiplayer session `add_water` and `remove_water` work on the host's game, and the loader sends each change to the other players through the game's own water message: the game sends a player a block of water (32 by 32 cells) only when that block is in the player's send queue, and the loader puts the blocks it changed there. In a test on `d92831bb5c11` (a Windows host and a Proton guest) the guest had the host's water within a second, for adds, removes and a removal every frame alike, and the two games then read the same to 0.1 mm. A changed block is sent at most ten times a second, so a script may call them every frame. On a guest's game they do nothing and return 0, with one line in the log: the host's game would put its own water back over a guest's edit. Make them where the host's game runs them: in `step` of a machine nobody drives, or guarded with `loader.is_host()`. A player who joins later gets the water as it is then. A guest's game applies the water with the game's own code, so a guest without the loader should get it too; that was not tested. Where the loader does not find this game's water sender (only `d92831bb5c11` is checked so far) they do nothing in a session, on every game, and where it does not find the session flag they are off altogether, since it could not tell a session apart. The log says `luau: terrain water sync: host sender game+0x... on` when the sender was found. A script tells whether its edits will count with `local s = loader.session and loader.session(); local ok = not (s and s.online) or (terrain.session_water == true and loader.is_host())`: an older loader has no `terrain.session_water`, so `ok` is then false in a session, as it should be.

```lua
if terrain then
    local p = machine.body("frame"):position()
    local name = terrain.material(p.x, terrain.height(p.x, p.z) - 0.2, p.z)
    if name == "mud" then loader.toast("Stuck in the mud?") end
end
```

## The `store` table

Values a mod keeps between game starts (loader 2.4.0): settings a player changed, a counter, the last job done.
Each mod has its own file, `mods\.data\<mod>.txt`; the loader writes changes at most once a second and when the
game closes. Values are text (4000 characters at most), numbers or true/false; up to 1000 keys a mod.

| Name | What |
| --- | --- |
| `store.get(mod, key)` | The value, or nil. |
| `store.set(mod, key, value)` | Keeps it; `nil` deletes the key. A key is 1 to 128 characters, no `=` or line breaks. |
| `store.keys(mod)` | A list of the mod's keys, sorted. |
| `store.clear(mod)` | Deletes all of the mod's keys. |

`mod` is your mod's id (letters, digits, `_`, `-`). The file is this player's: in multiplayer each game keeps its own.

```lua
if store then
    local runs = (store.get("my_mod", "runs") or 0) + 1
    store.set("my_mod", "runs", runs)
    loader.gauge("my_mod_fuel", "fuel", machine.fuel and machine.fuel() or 0, 0, 1)
end
local cursor
if world and world.events then
    local _, latest = world.events()
    cursor = latest
end
function step(dt)
    if not cursor then return end
    local list
    list, cursor = world.events(cursor)
    for _, e in list do
        if e.kind == "added" then loader.toast("New on site: " .. e.name) end
    end
end
```

## Format 2: step, render and cab

On game builds that read the game's mod format 2 (staging 48a77946f76f, 2026-12-09, and later), an item has up to
three scripts, `[scripts] step`, `render` and `cab`, each in a Luau state of its own. The loader puts its tables in
all three. Where to call what:

| script | runs on | use the loader for |
|---|---|---|
| `step(dt)` | the one game that simulates the machine | everything, including the calls that change the world (`world.set_weather`, `add_money`, `remove`, `move`, `complete_job`, `loader.spawn`, `terrain.dig`, `fill`, `flatten`, `add_water`, `remove_water`) |
| `render(dt)` | every game that has the machine | reading only: `world`, `terrain.height`, `loader.show`, `loader.marker`. A world change here would run once on every player's game |
| `cab(dt, fresh)` | only the game whose eye is in this cab | `loader.show`, `loader.key_held`, readings |

The game's own `tune` table and handles (`machine.ram`, `machine.body`, ...) are the game's own. The game itself still lets a script read only its own machine; `world.info` and `world.nearest`
are how a script reads the others.

## Multiplayer and players without the loader

Staging2 `3c3449b46d64` can use the host's native mods for a session. A guest may have different local mods and no loader. Extended Luau applies to the whole scripting environment. Turn it off and restart before joining a host whose scripts you do not trust.

- A script must work when `loader` is nil, as above. Players without the loader still have the mod's machine
  and its own features.
- What the `loader` table reads is local to each game (your position, your machine). Use it for what one player
  sees and hears: a note, a sound, a log line. Do not let it change how a machine moves in a session, or two
  games will disagree.
- The functions that change the game (`terrain.dig/fill/flatten`, `world.remove`, `world.complete_job`,
  `world.add_money`, `world.set_weather`) run on the host's game only. The ground edits (`dig`, `fill`, `flatten`) go to the other players the
  game's own way; money and jobs are the host's. Water edits (`add_water`, `remove_water`) run on the host's game, and the loader sends them to the other players (see [the `terrain` table](#the-terrain-table)). On a guest's game (loader 2.3.1) they do nothing and return their
  "nothing done" value (`false`, `nil` or `0`), with one line in the log the first time. Check `loader.is_host()`
  before you call them, so a guest's script can say why.
- `loader.spawn` works on every game: on a guest it goes through the game's own order, which asks the host, and
  the host's game adds the machine for everyone (the F10 spawner does the same).
- `world.move` moves a machine only on the game that simulates it (`loader.simulated_here(name)`); elsewhere it
  returns `false`, because the next state from that game would put the machine back.
- `step(dt)` runs only on the game that simulates the machine: the driver's. `render` runs on every game. A
  script's variables are neither saved nor sent: a join, a loaded save, or another player taking the machine over
  starts the script afresh on that game. Keep what matters in the machine itself (a joint's position, a lever)
  and read it back in `start()`. An example, from a dump truck with a lifting axle:

  ```lua
  local axle_up = false
  function start()
      axle_up = machine.joint("pusher") > 4   -- the axle stays up for the next driver
  end
  ```

- Session checks in a script:

  ```lua
  local s = loader and loader.session and loader.session()
  if s and s.online and not s.host then
      -- a guest: show things, but leave the world to the host
  end
  ```

- Every player in a session needs the same mods (the game refuses a join otherwise) and should have the same loader
  version, so every game's scripts get the same functions.
- Time of day and props cannot be changed yet: staging 0.2.0 draws daylight whatever the hour, and stands props
  only when a site is built. See [ROADMAP.md](ROADMAP.md).

## For code mods

A code mod (a DLL, [CODE_MODS.md](CODE_MODS.md)) can add Luau functions that every script gets. Needs `ml->version
>= 4` (loader 2.3.0):

```c
#include "modloader.h"
static const MLApi* ml;

// loader.my_mod_hello(name) -> "hello <name>"
static int Hello(void* L) {
    const MLLuau* lua = ml->luau;
    const char* who = lua->checklstring(L, 1, 0);
    char out[128];
    snprintf(out, sizeof out, "hello %s", who);
    lua->pushstring(L, out);
    return 1;                                   // one result
}

BOOL WINAPI DllMain(HINSTANCE, DWORD why, LPVOID) {
    if (why == DLL_PROCESS_ATTACH && (ml = MLBind()) && ml->version >= 4 && ml->luau) {
        ml->LuauFunction("my_mod", "my_mod", "hello", &Hello);    // a table of your own: my_mod.hello
    }
    return TRUE;
}
```

- `LuauFunction(mod, lib, name, fn)` adds `lib.name`. `lib` is `"loader"` or a table of your own, made the first
  time. The game's own globals (`machine`, `math`, `string`, ...) and the loader's own names cannot be replaced, and
  two mods cannot add the same name: the second gets 0 and a log line.
- Add functions from `DllMain` or soon after: a script gets the functions added before its machine's script was
  started.
- `ml->luau` is the game's own Luau C API (`MLLuau` in `sdk/modloader.h`): the same functions as Luau's `lua.h` and
  `lualib.h`. Raise an error with `lua->error(L, "...")` as the very last thing your function does, with no C++
  objects alive in it: Luau unwinds the stack through your function.

## How it works

The game builds each script's state the same way: Luau's libraries, the `machine` table, then `luaL_sandbox`, which
makes `_G` read only. The loader hooks that `luaL_sandbox` call and adds its tables just before it.

The loader uses no fixed addresses for this. It finds Luau's standard libraries by their tables of names in the
game's data (`"abs"`, `"acos"`, ... for `math`), and the C API from the calls those small functions make
(`math.abs` calls `luaL_checknumber`, then `lua_pushnumber`). Each function is checked against a second library
function. The game's script set-up is the function that uses the text `"dig.handles"`. A new game build moves all of
these, and the loader finds them again. This was checked on two staging builds, d688fe6ae923 and 6567e33bb70c.

Source: `src/luau_bridge.cpp`.

Code mods learn about sessions with `ml->Session(&player)` (`ml->version >= 5`, loader 2.3.1): 1 in a session,
0 in single player; `player` is 0 for the host. A code mod that changes the world does it only when
`ml->Session(&p) == 0 || p == 0`.

## Log lines

| Line in `mods\modloader.log` | Meaning |
| --- | --- |
| `luau: math.abs +0x..., set-up +0x..., luaL_sandbox +0x... called at +0x...; API found and checked` | Found at start. |
| `luau: the loader's libraries are in the game's scripts (loader + N from code mods)` | The first script got them. |
| `luau: the game's Luau libraries were not found (...)` | This game build is laid out differently: scripts work as without the loader. Please report it. |
| `luau: ... API NOT consistent` | A check failed: nothing is changed. Please report it with the log. |
| `luau: fault 0x... while adding the loader's libraries to a script` | A bug in the loader or a code mod's function: the script runs on without them. |
| `<mod>: Luau function lib.name added` | A code mod added a function. |
| `luau: sessions: in-session flag site+0x..., this game's player site+0x...` | Found at start: `loader.session()` works. `(NOT found ...)` means this build is laid out differently: scripts see single player. |
| `luau: world.add_money on a guest's game: not done, ...` | A script called a world-changing function on a guest's game; only the host's game changes the world. Told once per function. |
