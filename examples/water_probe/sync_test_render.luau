-- Host-to-guest water sync test 2 for the loader's host sync hook. Spots from the test item's position:
--   A (the item)        host adds 0.30 m over 6 m at 5 s, removes 0.30 m there once at 15 s
--   B (30 m along x)    host adds 0.30 m over 6 m at 20 s, then removes 0.01 m over 3 m every frame from 25 to 35 s
--                       (a pump's suction)
--   C (30 m along z)    the guest tries to add 0.30 m at 40 s: it must be refused (0 m3) and stay dry on both games
-- Every game logs one `water_sync_test:` line a second and pins A, B and C.
local t, next_read, role = 0, 1, nil
local ax, az, bx, bz, cx, cz
local done, sucked, sucks = {}, 0, 0
local function fmt(x) return x == nil and "nil" or string.format("%.4f", x) end
local function log(...) loader.log("water_sync_test:", role or "?", ...) end
local function pin(id, x, z, label, w)
    local y = terrain.height(x, z)
    if y then loader.marker(id, x, y + 1.5, z, label .. " " .. fmt(w) .. " m", 2) end
end
local function once(key, at, fn)
    if not done[key] and t >= at then done[key] = true fn() end
end
function render(dt)
    if not loader or not terrain or not terrain.water then return end
    role = role or (loader.is_host() and "host" or "guest")
    t += dt
    if not ax then
        local ok, p = pcall(function() return machine.body("load"):position() end)
        if not ok or not p then return end
        ax, az = p.x, p.z
        bx, bz = ax + (ax > 64 and -30 or 30), az
        cx, cz = ax, az + (az > 64 and -30 or 30)
        log(string.format("spots A %.2f %.2f B %.2f %.2f C %.2f %.2f session_water %s", ax, az, bx, bz, cx, cz, tostring(terrain.session_water)))
    end
    if role == "host" then
        once("addA", 5, function() log("add A m3", terrain.add_water(ax, az, 6, 0.30)) end)
        once("remA", 15, function() log("remove A m3", terrain.remove_water(ax, az, 6, 0.30)) end)
        once("addB", 20, function() log("add B m3", terrain.add_water(bx, bz, 6, 0.30)) end)
        if t >= 25 and t < 35 then
            sucked += terrain.remove_water(bx, bz, 3, 0.01) or 0
            sucks += 1
        end
        once("suckEnd", 35, function() log(string.format("suction B done: %d calls, %.3f m3 counted", sucks, sucked)) end)
    else
        once("addC", 40, function() log("guest add C m3 (must be 0)", terrain.add_water(cx, cz, 6, 0.30)) end)
    end
    if t < next_read then return end
    next_read += 1
    local a, b, c = terrain.water(ax, az), terrain.water(bx, bz), terrain.water(cx, cz)
    pin("wst_a", ax, az, "A", a); pin("wst_b", bx, bz, "B", b); pin("wst_c", cx, cz, "C", c)
    log(string.format("t=%.1f A=%s B=%s C=%s", t, fmt(a), fmt(b), fmt(c)))
end
