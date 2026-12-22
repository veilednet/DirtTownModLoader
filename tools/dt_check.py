#!/usr/bin/env python3
"""dt_check.py - check a mod in the game's own format (format 2) before you start the game.

The game can refuse a mod for one wrong key. This tool finds common
refusals in a second, without the game: the files and their sizes, ids and names, the tables an item may have and how
many, which body hangs from which joint, the state slots, signals that name no unit, the rows that need each other
(including road drive, passenger seats, winches, decks and the staging rules: wheels, axles, bogies, articulations, steers, roll springs, wheel drive, container,
tailgate, the running gear's wheels, frames, tracks and drivetrain, the tow eye) and the WAV files
(mono 16-bit PCM).

    python dt_check.py <mod folder> [<mod folder> ...]
    python dt_check.py --all <mods folder>       every folder under it that has a mod.toml

Exit code 0 when nothing is wrong (warnings allowed), 1 when the game would refuse something.
It is not the game: a mod it passes can still be refused for a range or a key it does not know. The game's own line
on the Mods page is the last word.
"""
import os
import re
import struct
import sys

try:
    import tomllib
except ImportError:  # Python < 3.11
    sys.exit("dt_check needs Python 3.11 or newer (tomllib)")

ID = re.compile(r"^[a-z][a-z0-9_]{0,31}$")
TAIL = re.compile(r"_\d+$")
GAME_ITEMS = {"dozer", "bucket", "none", "excavator", "loader", "hauler", "truck", "trailer", "grader", "roller",
              "skid_steer", "backhoe", "compactor", "blade", "forks", "ripper", "hammer"}

LIMITS = {".toml": 256 * 1024, ".luau": 64 * 1024, ".mesh": 16 << 20, ".coarse": 8 << 20, ".wav": 4 << 20}
ITEM_TABLES = {
    # name: (array?, most)
    "scripts": (False, 1), "tune": (False, 1), "body": (True, 33), "joint": (True, None), "seat": (True, 1),
    "engine": (True, 1), "control": (True, 33), "filter": (True, None), "pump": (True, 1), "ram": (True, None),
    "steer": (True, None), "roll_spring": (True, None), "track_pair": (True, 1), "wheels": (False, 1),
    "axle": (True, 16), "bogie": (True, 8), "hydrostatic_drive": (True, 1), "wheel_drive": (True, 1),
    "passenger_seat": (True, 32), "winch": (False, 1), "deck": (False, 1), "rings": (False, 1),
    "road_drive": (True, 1), "bracket": (False, 1), "hooks": (False, 1), "bucket": (False, 1),
    "ram_voice": (True, 1),
    "grade_hold": (True, 1), "hitch": (True, 1), "container": (True, 1), "tailgate": (True, 1),
    "recovery": (True, 16), "model": (False, 1), "lamp": (True, 64), "wipers": (False, 1), "exhaust": (False, 1),
    "warning_light": (False, 1), "tell_tale": (True, 64), "key_fob": (True, 8), "driver": (True, 1),
    "screen": (True, 1), "light_bar": (True, 16), "engine_voice": (True, 1), "pump_voice": (True, 1),
    "track_voice": (True, 1), "klonk": (True, 1), "horn": (True, 1), "bed_voice": (True, 1),
    "jolt_voice": (True, 1), "drive_voice": (True, 1),
    "plane": (True, 4), "coupler": (False, 1), "s_pins": (False, 1), "tow_eye": (False, 1), "catch": (False, 1),
    "panel": (True, 4), "belt": (True, 2), "intake": (True, 4), "shaker": (True, 4), "jaw": (True, 1),
    "value": (True, None), "hose": (True, 64), "hose_look": (False, 1), "loop_voice": (True, 4),
    "wheel": (True, 32), "frame": (True, 64), "track": (True, 16), "motor": (True, 64), "gear": (True, 64),
    "diff": (True, 64), "clutch": (True, 64), "brake": (True, 64),
}
# known to game build 8bc760ee0dcf (December 19-20, 2026); an older one may refuse them
NEW_TABLES = {"plane", "coupler", "s_pins", "tow_eye", "catch", "panel", "belt", "intake", "shaker", "jaw", "value",
              "hose", "hose_look", "loop_voice"}
# the running gear's rows, known to game build c0b48cb517ec (staging4)
DRIVETRAIN = ("motor", "gear", "diff", "clutch", "brake")
GEAR_TABLES = ("wheel", "frame", "track") + DRIVETRAIN
# the older running gear: an item stands on these or on [[wheel]] rows
OLDER_GEAR = ("wheels", "axle", "bogie", "track_pair", "hydrostatic_drive", "wheel_drive", "road_drive", "tow_eye")
GEAR_KEYS = {
    "wheel": "on at strut tyre radius width mass friction longitudinal_friction lateral_friction keyed wear "
             "tyre_pressure shear_gain slide_shear compact_depth rolling_resistance ride_damping flat_length",
    "frame": "parent at rot_deg turn slide ask rate free",
    "track": "path inertia damping longitudinal_friction lateral_friction",
    "motor": "engine out throttle torque torque_curve torque_peak_at inertia",
    "gear": "in out ratio ratios select shift_up_frac shift_down_idle shift_hold_s",
    "diff": "in out ratio limited_slip lock",
    "clutch": "in out engage",
    "brake": "on torque ask unseated",
}
GEAR_REQUIRED = {
    "wheel": "on at radius width", "frame": "parent at", "track": "path", "motor": "engine out throttle torque",
    "gear": "in out", "diff": "in out", "clutch": "in out engage", "brake": "on torque ask",
}
GEAR_RANGES = {
    "wheel": {"radius": (0.05, 3), "width": (0.05, 3), "mass": (1, 10000), "friction": (0.1, 3),
              "longitudinal_friction": (0.1, 5), "lateral_friction": (0.1, 5), "keyed": (0, 1), "wear": (0, 7),
              "tyre_pressure": (10, 2000), "shear_gain": (0.1, 10), "slide_shear": (0, 10),
              "compact_depth": (0.02, 2), "rolling_resistance": (0, 0.3), "ride_damping": (0, 2),
              "flat_length": (0.05, 3)},
    "track": {"inertia": (0.1, 10000), "damping": (0, 10), "longitudinal_friction": (0.1, 5),
              "lateral_friction": (0.1, 5)},
    "motor": {"torque": (1, 100000), "torque_peak_at": (0.01, 0.99), "inertia": (0, 100)},
    "gear": {"shift_up_frac": (0.1, 1), "shift_down_idle": (0, 5), "shift_hold_s": (0, 30)},
    "diff": {"limited_slip": (1, 10)},
    "clutch": {},
    "brake": {"torque": (0, 1000000), "unseated": (0, 1)},
    "frame": {},
}
TRAILER_LIKE = ("trailer", "bale_trailer", "forward_station", "wheeled_crusher", "screener")
# all an attachment ([hooks] or [s_pins]) may have beside its hooks
ATTACHMENT_TABLES = {"name", "hooks", "s_pins", "body", "joint", "ram", "control", "value", "scripts", "model", "bucket",
                     "catch", "recovery"}
UNIT_ROWS = ["ram", "track_pair", "seat", "control", "filter", "engine", "pump", "hydrostatic_drive", "wheel_drive", "road_drive",
             "grade_hold", "hitch", "container", "tailgate", "steer", "roll_spring", *GEAR_TABLES]
# inputs that take a signal "<unit>.<output>" (or a number)
SIGNAL_KEYS = {"ask", "demand", "left", "right", "throttle", "steer", "range", "input", "lever", "brake", "pedal",
               "releases", "x", "y", "value", "hold",
               "engage", "lock", "select"}


class Report:
    def __init__(self, where):
        self.where, self.errors, self.warnings = where, [], []

    def err(self, msg):
        self.errors.append(msg)

    def warn(self, msg):
        self.warnings.append(msg)


def load_toml(path, rep):
    try:
        with open(path, "rb") as f:
            return tomllib.load(f)
    except FileNotFoundError:
        rep.err(f"{os.path.basename(path)}: missing")
    except (OSError, UnicodeError, tomllib.TOMLDecodeError) as e:
        rep.err(f"{os.path.basename(path)}: not valid TOML: {e}")
    return None


def check_id(rep, what, v):
    if not isinstance(v, str) or not ID.match(v):
        rep.err(f"{what} {v!r}: 1 to 32 of a-z 0-9 _, starting with a letter")
    elif TAIL.search(v):
        rep.err(f"{what} {v!r}: may not end in _ and digits (the game names a second machine kind_2)")


def check_wav(path, rep):
    name = os.path.basename(path)
    try:
        with open(path, "rb") as f:
            head = f.read(12)
            if head[:4] != b"RIFF" or head[8:12] != b"WAVE":
                rep.err(f"{name}: not a WAV"); return
            while True:
                ch = f.read(8)
                if len(ch) < 8:
                    rep.err(f"{name}: no fmt chunk"); return
                cid, n = ch[:4], struct.unpack("<I", ch[4:])[0]
                if cid == b"fmt ":
                    fmt, chans, rate, _, _, bits = struct.unpack("<HHIIHH", f.read(16))
                    if fmt != 1: rep.err(f"{name}: format {fmt}: a mod's sound is PCM")
                    if chans != 1: rep.err(f"{name}: {chans} channels: a mod's sound is mono")
                    if bits != 16: rep.err(f"{name}: {bits}-bit: a mod's sound is 16-bit")
                    return
                f.seek(n + (n & 1), 1)
    except OSError as e:
        rep.err(f"{name}: {e}")


def names_of(rows):
    return [r.get("name") for r in rows if isinstance(r, dict)]


def number(v, lo, hi):
    return isinstance(v, (int, float)) and not isinstance(v, bool) and lo <= v <= hi


def check_range(rep, what, row, key, lo, hi):
    if key in row and not number(row[key], lo, hi):
        rep.err(f"{what} {key} = {row[key]!r}: {lo} to {hi}")


def resolve_like(tag, kind, lst, rep):
    """The rows of one running gear kind as the game reads them: like = an earlier row copies its keys."""
    out, named = [], {}
    for r in lst:
        if not isinstance(r, dict):
            rep.err(f"{tag}: expected a table for each [[{kind}]]")
            continue
        row = dict(r)
        if "like" in r:
            base = named.get(r["like"]) if isinstance(r["like"], str) else None
            if base is None:
                rep.err(f"{tag}: [[{kind}]] '{r.get('name')}' like = {r['like']!r} names no earlier [[{kind}]]")
            else:
                copied = {k: v for k, v in base.items() if k not in ("name", "like")}
                for a, b in (("strut", "tyre"), ("turn", "slide"), ("ratio", "ratios")):
                    if a in r: copied.pop(b, None)
                    if b in r: copied.pop(a, None)
                if "free" in r: copied.pop("ask", None); copied.pop("rate", None)
                if "ask" in r: copied.pop("free", None)
                row = {**copied, **r}
        if isinstance(r.get("name"), str):
            named[r["name"]] = row
        out.append(row)
    return out


def check_running_gear(tag, doc, rows, rep):
    body_rows = {b.get("name"): b for b in rows["body"] if isinstance(b, dict)}
    posed = {j.get("child") for j in rows["joint"] if isinstance(j, dict) and j.get("posed")}
    for k in GEAR_TABLES:
        for r in rows[k]:
            what = f"{tag}: [[{k}]] '{r.get('name')}'"
            for key in sorted(set(r) - set(GEAR_KEYS[k].split()) - {"name", "like"}):
                rep.err(f"{what}: unknown key '{key}'")
            for key in GEAR_REQUIRED[k].split():
                if key not in r: rep.err(f"{what} has no {key}")
            for key, (lo, hi) in GEAR_RANGES[k].items():
                check_range(rep, what, r, key, lo, hi)
            if "at" in r and not (isinstance(r["at"], list) and len(r["at"]) == 3 and all(number(n, -20, 20) for n in r["at"])):
                rep.err(f"{what} at: [x, y, z], each -20 to 20")

    frames = {}
    base = {}   # frame name -> the body its chain of parents ends on
    for f in rows["frame"]:
        n = f.get("name")
        what = f"{tag}: [[frame]] '{n}'"
        if n in body_rows: rep.err(f"{what}: a [[body]] has that name")
        p = f.get("parent")
        if p in body_rows: base[n] = p
        elif p in frames: base[n] = base.get(p)
        elif p is not None: rep.err(f"{what} parent = '{p}' is no [[body]] or earlier [[frame]]")
        frames[n] = f
        turn, slide = f.get("turn"), f.get("slide")
        if turn is not None and slide is not None: rep.err(f"{what}: turn or slide, not both")
        for key, m, lo, hi in (("turn", turn, "min_deg", "max_deg"), ("slide", slide, "min", "max")):
            if m is None: continue
            far = 180 if key == "turn" else 2
            if not (isinstance(m, dict) and isinstance(m.get("axis"), list) and len(m["axis"]) == 3 and
                    number(m.get(lo), -far, 0) and number(m.get(hi), 0, far) and m[lo] != m[hi]):
                rep.err(f"{what} {key}: axis, {lo} from {-far} to 0 and {hi} from 0 to {far}, not equal")
        if "free" in f:
            if turn is None: rep.err(f"{what}: free is for a turn alone")
            if "ask" in f or "rate" in f: rep.err(f"{what}: a free frame has no ask and no rate")
            if isinstance(f["free"], dict):
                check_range(rep, what + " free", f["free"], "rate", 0.01, 10)
                check_range(rep, what + " free", f["free"], "friction", 0, 1)
        elif turn is not None or slide is not None:
            if "ask" not in f or "rate" not in f: rep.err(f"{what}: a moving frame that is not free needs ask and rate")
            elif turn is not None: check_range(rep, what, f, "rate", 1, 3600)
            else: check_range(rep, what, f, "rate", 0.01, 10)
        elif "ask" in f or "rate" in f:
            rep.err(f"{what}: a fixed frame has no ask and no rate")

    wheels = {w.get("name"): w for w in rows["wheel"]}
    carrying = set()
    for n, w in wheels.items():
        what = f"{tag}: [[wheel]] '{n}'"
        on = w.get("on")
        if on in frames:
            p = on
            while p in frames and p not in carrying:
                carrying.add(p)
                p = frames[p].get("parent")
            on = base.get(on)
        elif on is not None and on not in body_rows:
            rep.err(f"{what} on = '{on}' is no [[body]] or [[frame]]")
        if on in body_rows and (on in posed or "cut" in body_rows[on] or body_rows[on].get("bears")):
            rep.err(f"{what}: body '{on}' cuts, bears or is a posed part, so it carries no wheel")
        if ("strut" in w) == ("tyre" in w):
            rep.err(f"{what}: exactly one of strut and tyre")
        if isinstance(w.get("strut"), dict):
            s = w["strut"]
            travel = s.get("travel", [0.05, 0.35])
            if not (isinstance(travel, list) and len(travel) == 2 and all(number(t, 0, 2) for t in travel) and travel[0] <= travel[1]):
                rep.err(f"{what} strut travel: [min, max], 0 to 2 m, min not over max")
            check_range(rep, what + " strut", s, "freq", 0.1, 20)
            check_range(rep, what + " strut", s, "damping", 0, 5)
        if isinstance(w.get("tyre"), dict):
            t = w["tyre"]
            check_range(rep, what + " tyre", t, "freq", 0.1, 20)
            check_range(rep, what + " tyre", t, "damping", 0, 5)
            check_range(rep, what + " tyre", t, "rim_radius", 0.01, 3)
            rim, radius = t.get("rim_radius", 0.3), w.get("radius")
            if number(rim, 0, 100) and number(radius, 0, 100) and rim >= radius:
                rep.err(f"{what} tyre rim_radius {rim} must be under radius {radius}")
    for n, f in frames.items():
        if "free" in f and n not in carrying:
            rep.err(f"{tag}: [[frame]] '{n}' is free with no [[wheel]] under it")

    tracked = {}
    for t in rows["track"]:
        n, path = t.get("name"), t.get("path")
        what = f"{tag}: [[track]] '{n}'"
        if n in wheels: rep.err(f"{what}: a [[wheel]] has that name")
        if path is None: continue
        if not isinstance(path, list) or len(path) < 2:
            rep.err(f"{what} path: two or more [[wheel]] names"); continue
        for w in path:
            if not isinstance(w, str) or w not in wheels: rep.err(f"{what} path names {w!r}, no [[wheel]]"); continue
            if "strut" not in wheels[w]: rep.err(f"{what} path names '{w}', on a tyre mount: a track's station is a strut")
            if w in tracked: rep.err(f"{what}: wheel '{w}' is already in a path")
            tracked[w] = n

    engines = {e.get("name"): e for e in rows["engine"] if isinstance(e, dict)}
    leaves = {w for w in wheels if w not in tracked} | {t.get("name") for t in rows["track"]}
    made, taken, below, starts = {}, set(), {}, []

    def shaft(what, v):
        if not isinstance(v, str) or not v or "." in v:
            rep.err(f"{what}: {v!r} is not a shaft (a bare name, not a signal)"); return False
        if v in tracked:
            rep.err(f"{what}: '{v}' is a wheel in [[track]] '{tracked[v]}''s path: name the track"); return False
        return True

    for k in DRIVETRAIN:
        for r in rows[k]:
            what = f"{tag}: [[{k}]] '{r.get('name')}'"
            ratio = (1.0, 1.0)
            if k in ("gear", "diff"):
                listed = r.get("ratios") if k == "gear" else None
                if k == "gear" and ("ratio" in r) == ("ratios" in r):
                    rep.err(f"{what}: exactly one of ratio and ratios")
                if listed is not None and not (isinstance(listed, list) and 1 <= len(listed) <= 9):
                    rep.err(f"{what} ratios: 1 to 9 numbers"); listed = None
                values = listed if listed is not None else [r.get("ratio", 1)]
                if all(number(x, -100, 100) and abs(x) >= 0.01 for x in values):
                    ratio = (min(map(abs, values)), max(map(abs, values)))
                    if listed is not None and "select" not in r and any(x < 0 for x in values):
                        rep.err(f"{what}: a box that shifts itself has every ratio forward")
                else:
                    rep.err(f"{what}: a ratio is 0.01 to 100 either way")
                if ("ratios" not in r or "select" in r) and any(x.startswith("shift_") for x in r):
                    rep.err(f"{what}: shift_ keys are only for a box that shifts itself")
            if k == "motor":
                if "engine" in r and r["engine"] not in engines:
                    rep.err(f"{what} engine = '{r['engine']}' is no [[engine]]")
                curve = r.get("torque_curve", [0.8, 1.0, 0.8])
                if not (isinstance(curve, list) and len(curve) == 3 and all(number(x, 0, 2) for x in curve)):
                    rep.err(f"{what} torque_curve: three numbers, 0 to 2")
                if "out" in r and shaft(what, r["out"]):
                    starts.append(r["out"])
                    if r["out"] in made: rep.err(f"{what}: shaft '{r['out']}' is the out of two rows")
                    made[r["out"]] = what
            elif k == "brake":
                on = r.get("on", [])
                if not isinstance(on, list) or ("on" in r and not 1 <= len(on) <= 64):
                    rep.err(f"{what} on: 1 to 64 shafts"); continue
                starts += [s for s in on if shaft(what, s)]
            else:
                source = r.get("in")
                outs = r.get("out")
                if k == "diff" and outs is not None and not (isinstance(outs, list) and len(outs) == 2):
                    rep.err(f"{what} out: two shafts, [a, b]"); continue
                outs = [] if outs is None else outs if k == "diff" else [outs]
                ok = source is not None and shaft(what, source)
                if ok:
                    if source in leaves: rep.err(f"{what} in = '{source}': a wheel or a track turns nothing, it is never an in")
                    taken.add(source)
                for o in outs:
                    if not shaft(what, o): continue
                    if o in made: rep.err(f"{what}: shaft '{o}' is the out of two rows")
                    made[o] = what
                    if ok: below.setdefault(source, []).append((o, ratio))
    for s, what in made.items():
        if s not in leaves and s not in taken:
            rep.err(f"{what} out = '{s}' turns nothing: a shaft ends in a wheel or a track, or is the in of a row")

    looped = set()

    def turn_down(s, lo, hi, above, rate=True):
        if s in above:
            looped.add(s); return
        if rate and s in leaves and (lo < 1e-4 or hi > 1e4):
            rep.err(f"{tag}: the ratios down to '{s}' multiply past 10000 to 1")
        for o, (a, b) in below.get(s, []):
            turn_down(o, lo * a, hi * b, above | {s}, rate)
    for s in starts:
        turn_down(s, 1.0, 1.0, frozenset())
    for s in below:   # a loop no motor or brake reaches
        turn_down(s, 1.0, 1.0, frozenset(), rate=False)
    if looped:
        rep.err(f"{tag}: the drivetrain loops back on shaft '{sorted(looped)[0]}'")


def check_tow_eye(tag, eye, rep):
    what = f"{tag}: [tow_eye]"
    for key, lo, hi in (("reach", 0.01, 2), ("reach_y", 0.01, 2), ("draw_rate", 0.01, 5), ("yaw_max_deg", 1, 170),
                        ("pitch_max_deg", 1, 89), ("roll_max_deg", 1, 89)):
        check_range(rep, what, eye, key, lo, hi)
    if "like" in eye and eye["like"] not in TRAILER_LIKE:
        rep.err(f"{what} like = {eye['like']!r}: one of {', '.join(TRAILER_LIKE)}")
    at = eye.get("eye")
    if at is not None and not (isinstance(at, list) and len(at) == 3 and number(at[2], 1e-9, 1000)):
        rep.err(f"{what} eye: [x, y, z] with z over 0")


def check_item(folder, file, rep):
    path = os.path.join(folder, file)
    doc = load_toml(path, rep)
    if doc is None:
        return
    tag = file
    for k, v in doc.items():
        if k == "name":
            if not isinstance(v, str) or not 1 <= len(v.encode()) <= 64:
                rep.err(f"{tag}: name: text of 1 to 64 bytes")
            continue
        if k not in ITEM_TABLES:
            if k == "drawbar":
                rep.err(f"{tag}: [drawbar] was replaced by [tow_eye]. Its jack is now a body on a slider [[joint]] worked by a [[ram]] with pump = \"hand\" or \"outlets\"")
                continue
            rep.err(f"{tag}: unknown table '{k}'" + (" (format belongs in mod.toml)" if k == "format" else ""))
            continue
        arr, most = ITEM_TABLES[k]
        if arr and not isinstance(v, list):
            rep.err(f"{tag}: '{k}' is written [[{k}]]")
        if not arr and not isinstance(v, dict):
            rep.err(f"{tag}: '{k}' is written [{k}]")
        if arr and isinstance(v, list) and most and len(v) > most:
            rep.err(f"{tag}: {len(v)} [[{k}]] rows, at most {most}")
    if "name" not in doc:
        rep.err(f"{tag}: name is missing")
    fresh = sorted(NEW_TABLES.intersection(doc))
    if fresh:
        rep.warn(f"{tag}: {', '.join(fresh)}: made for game build 8bc760ee0dcf or newer, older builds may refuse the mod")

    rows = {k: (doc.get(k) if isinstance(doc.get(k), list) else []) for k, (a, _) in ITEM_TABLES.items() if a}

    for k in GEAR_TABLES:
        rows[k] = resolve_like(tag, k, rows[k], rep)

    # names
    for k, lst in rows.items():
        for i, r in enumerate(lst):
            if not isinstance(r, dict): continue
            if k == "recovery": continue              # its name is a word in a caption, not an id
            if "name" in r: check_id(rep, f"{tag}: [[{k}]]", r["name"])
            elif k in UNIT_ROWS or k in ("body", "joint", "axle", "bogie"):
                rep.err(f"{tag}: [[{k}]] #{i + 1} has no name")
    bodies = names_of(rows["body"])
    joints = rows["joint"]
    for what, lst in (("[[body]]", bodies), ("[[joint]]", names_of(joints))):
        seen = set()
        for n in lst:
            if n in seen: rep.err(f"{tag}: two {what} named '{n}'")
            seen.add(n)
    units = {}
    for k in UNIT_ROWS:
        for n in names_of(rows[k]):
            if n is None: continue
            if n in units: rep.err(f"{tag}: unit name '{n}' used by [[{units[n]}]] and [[{k}]]")
            units[n] = k

    # bodies and joints: order, children, slots
    if not bodies:
        rep.err(f"{tag}: no [[body]]")
    if rows["body"] and isinstance(rows["body"][0],dict) and "origin" in rows["body"][0]:
        rep.err(f"{tag}: omit origin on the root [[body]] for staging3. Express root geometry in item coordinates.")
    hung = {bodies[0]} if bodies else set()
    children = {}
    slots = 0
    axis_names = {}   # "joint.axis" -> kind / motored
    axis_kinds = {j.get("name"): j.get("kind") for j in joints if isinstance(j, dict)}
    for j in joints:
        if not isinstance(j, dict): continue
        jn, kind = j.get("name"), j.get("kind")
        p, c = j.get("parent"), j.get("child")
        if p not in bodies: rep.err(f"{tag}: [[joint]] '{jn}' parent = '{p}' is no [[body]]")
        elif p not in hung: rep.err(f"{tag}: [[joint]] '{jn}' parent = '{p}' is neither the root nor the child of a joint written before it")
        if c not in bodies: rep.err(f"{tag}: [[joint]] '{jn}' child = '{c}' is no [[body]]")
        elif c in children: rep.err(f"{tag}: [[body]] '{c}' is the child of two joints ('{children[c]}', '{jn}')")
        elif bodies and c == bodies[0]: rep.err(f"{tag}: [[joint]] '{jn}': the first body is the root, no joint's child")
        else: children[c] = jn; hung.add(c)
        axes = j.get("axes") or []
        if kind in ("hinge", "slider"):
            slots += 1
        elif kind == "gimbal":
            if not 1 <= len(axes) <= 4: rep.err(f"{tag}: gimbal '{jn}' has {len(axes)} axes (1 to 4)")
            slots += sum(1 for a in axes if isinstance(a, dict) and not a.get("set") and not a.get("reads"))
        elif kind == "articulation":
            if len(axes) != 2: rep.err(f"{tag}: articulation '{jn}' needs exactly 2 axes")
            slots += 2
        else:
            rep.err(f"{tag}: [[joint]] '{jn}' kind = {kind!r}: hinge, slider, gimbal or articulation")
        for a in axes:
            if isinstance(a, dict) and a.get("name"):
                axis_names[f"{jn}.{a['name']}"] = (kind, "hz" in a)
                if "hz" in a and "damping" not in a:
                    rep.err(f"{tag}: '{jn}.{a['name']}' has hz and no damping")
    slots += 2 * len(rows["bogie"]) + len(rows["road_drive"]) + len(rows["value"])
    slots += sum(1 for f in rows["frame"] if "turn" in f or "slide" in f)
    for b in bodies[1:]:
        if b not in children: rep.err(f"{tag}: [[body]] '{b}' is no [[joint]]'s child")
    if slots > 32:
        rep.err(f"{tag}: {slots} state slots (joint axes, 2 an articulation, 2 a bogie, 1 a road drive, 1 a value, 1 a moving frame): at most 32")

    # signals
    def signal(row_kind, rn, key, v):
        if isinstance(v, (int, float)) or v is None: return
        if not isinstance(v, str) or "." not in v:
            return
        u = v.split(".", 1)[0]
        extra = [n for k in ("value", "belt", "intake", "shaker", "jaw", "panel") for n in names_of(rows[k])]
        if u not in units and u not in extra and u not in [n for n in names_of(joints)]:
            rep.err(f"{tag}: [[{row_kind}]] '{rn}' {key} = '{v}' names no unit")
    for k in UNIT_ROWS + ["lamp", "tell_tale", "light_bar"]:
        for r in rows.get(k, []):
            if not isinstance(r, dict): continue
            for key, v in r.items():
                if key in SIGNAL_KEYS: signal(k, r.get("name"), key, v)

    # what the rows need of each other
    has = lambda k: bool(rows.get(k)) or (k in doc and not ITEM_TABLES[k][0])
    scripts = doc.get("scripts") if isinstance(doc.get("scripts"), dict) else {}
    if has("bracket") and not has("seat"):
        rep.err(f"{tag}: [bracket] needs a [[seat]]")
    if has("hooks") and has("s_pins"):
        rep.err(f"{tag}: choose either [hooks] or [s_pins]")
    attachment = "hooks" if has("hooks") else "s_pins" if has("s_pins") else None
    if attachment:
        if len(bodies) > 1:
            rep.warn(f"{tag}: an attachment with bodies of its own needs game build 8bc760ee0dcf or newer")
        for key in sorted(set(doc) - ATTACHMENT_TABLES):
            rep.err(f"{tag}: [{attachment}] cannot be combined with {key}")
        if "cab" in scripts:
            rep.err(f"{tag}: an attachment has no seat, so no [scripts] cab")
        for c in rows["control"]:
            if isinstance(c, dict) and c.get("kind") == "select":
                rep.err(f"{tag}: [[control]] '{c.get('name')}' kind = 'select' needs a seat, an attachment has none")
    if has("tow_eye"):
        if not has("axle"): rep.err(f"{tag}: [tow_eye] needs an [[axle]]")
        for key in ("seat", "track_pair"):
            if has(key): rep.err(f"{tag}: [tow_eye] cannot be combined with [[{key}]]")
        for a in rows["axle"]:
            if isinstance(a, dict) and a.get("mount", "strut") == "strut":
                rep.err(f"{tag}: [[axle]] '{a.get('name')}': beside [tow_eye] an axle has mount = \"tyre\"")
            if isinstance(a, dict) and bodies and a.get("body") != bodies[0]:
                rep.err(f"{tag}: [[axle]] '{a.get('name')}': beside [tow_eye] an axle is on the root body")
    else:
        for r in rows["ram"]:
            if isinstance(r, dict) and r.get("pump") == "outlets":
                rep.err(f"{tag}: [[ram]] '{r.get('name')}' pump = 'outlets' needs [tow_eye]")
        if isinstance(doc.get("wheels"), dict) and "brake_torque" in doc["wheels"]:
            rep.err(f"{tag}: [wheels] brake_torque needs [tow_eye]")
    if has("coupler"):
        for k in ("bracket", "hitch"):
            if has(k): rep.err(f"{tag}: choose either [coupler] or {k}")
    if has("catch") and not attachment: rep.err(f"{tag}: [catch] needs [hooks] or [s_pins]")
    if attachment:
        for r in rows["ram"]:
            if isinstance(r, dict) and "pump" in r:
                rep.err(f"{tag}: [[ram]] '{r.get('name')}': an attachment's rams name no pump, its carrier's feeds them")
    for k in ("belt", "intake", "shaker", "jaw", "value"):
        if has(k) and "step" not in scripts: rep.err(f"{tag}: [[{k}]] needs a [scripts] step")
    if has("bucket"):
        if not attachment:
            rep.err(f"{tag}: [bucket] needs [hooks] or [s_pins]")
        interior = {"load_half_width", "floor_y", "back_z", "lip_z", "guard_back", "guard_front", "strike_lip"}
        bucket = doc["bucket"]
        if isinstance(bucket, dict) and interior.intersection(bucket) and not interior.issubset(bucket):
            rep.err(f"{tag}: incomplete [bucket] interior, missing {', '.join(sorted(interior - bucket.keys()))}")
    if has("ram_voice"):
        if has("bed_voice"):
            rep.err(f"{tag}: choose either [[ram_voice]] or [[bed_voice]]")
        if not has("seat") or not has("ram"):
            rep.err(f"{tag}: [[ram_voice]] needs a driver seat and a ram")
    if has("seat"):
        if not has("engine"): rep.err(f"{tag}: a [[seat]] needs an [[engine]]")
        if not (has("track_pair") or has("wheel_drive") or has("road_drive") or has("motor")): rep.err(f"{tag}: a [[seat]] needs tracks, [[wheel_drive]], [[road_drive]] or [[motor]]")
    else:
        if not attachment and not has("tow_eye"):
            rep.warn(f"{tag}: no [[seat]], [hooks], [s_pins] or [tow_eye]: the station does not offer it")
        for k in ("hitch", "winch", "horn", "coupler"):
            if has(k): rep.err(f"{tag}: {k} needs the seat")
        for e in rows["engine"]:
            if isinstance(e, dict) and "run" not in e: rep.err(f"{tag}: an [[engine]] needs the seat or a run")
        if has("control") and not has("panel") and not attachment and not has("tow_eye"):
            rep.err(f"{tag}: [[control]] needs a [[seat]], [hooks], [s_pins], [tow_eye] or a [[panel]]")
        if has("tow_eye") and not attachment:
            for c in rows["control"]:
                if isinstance(c, dict) and c.get("kind") == "select":
                    rep.err(f"{tag}: [[control]] '{c.get('name')}' kind = 'select' needs a seat")
    if has("track_pair") and has("axle"): rep.err(f"{tag}: tracks and axles: a machine rolls on one or the other")
    if has("track_pair") and not has("hydrostatic_drive"): rep.err(f"{tag}: [[track_pair]] with no [[hydrostatic_drive]]")
    if sum(has(k) for k in ("road_drive","hydrostatic_drive","wheel_drive")) > 1:
        rep.err(f"{tag}: choose only one drive type")
    if has("passenger_seat") and not has("seat"):
        rep.err(f"{tag}: passenger seats need a driver seat")
    if has("road_drive"):
        for engine in rows["engine"]:
            if isinstance(engine, dict) and ("power" in engine or "governor" in engine):
                rep.err(f"{tag}: road drive engines omit power and governor")
        ordered = [a.get("name") for b in bodies for a in rows["axle"]
                   if isinstance(a, dict) and a.get("body") == b]
        for drive in rows["road_drive"]:
            if not isinstance(drive, dict): continue
            ax = drive.get("axles")
            if not isinstance(ax, list) or len(ax) < 2 or ax != ordered[:len(ax)]:
                rep.err(f"{tag}: road drive needs two or more axles in body and wheel order")
    if has("axle") and "wheels" not in doc: rep.err(f"{tag}: [[axle]] rows need the [wheels] table")
    if has("wheel_drive"):
        for e in rows["engine"]:
            if isinstance(e, dict) and "governor" in e: rep.err(f"{tag}: an engine on a wheel drive has no governor")
    axles = {a.get("name"): a for a in rows["axle"] if isinstance(a, dict)}
    for a in axles.values():
        if a.get("body") not in bodies: rep.err(f"{tag}: [[axle]] '{a.get('name')}' body = '{a.get('body')}' is no [[body]]")
        if a.get("mount", "strut") not in ("strut", "tyre"): rep.err(f"{tag}: [[axle]] '{a.get('name')}' mount: strut or tyre")
    on_bogie = set()
    for bg in rows["bogie"]:
        if not isinstance(bg, dict): continue
        ax = bg.get("axles") or []
        if len(ax) != 2: rep.err(f"{tag}: [[bogie]] '{bg.get('name')}' names {len(ax)} axles (2)"); continue
        for a in ax:
            if a not in axles: rep.err(f"{tag}: [[bogie]] '{bg.get('name')}' axle '{a}' is no [[axle]]")
            elif a in on_bogie: rep.err(f"{tag}: axle '{a}' is on two bogies")
            on_bogie.add(a)
        if all(a in axles for a in ax):
            A, B = axles[ax[0]], axles[ax[1]]
            for key in ("body", "y", "track", "mount"):
                if A.get(key, "strut" if key == "mount" else None) != B.get(key, "strut" if key == "mount" else None):
                    rep.err(f"{tag}: [[bogie]] '{bg.get('name')}': its axles differ in {key}")
    if axles:
        lines = len([a for a in axles if a not in on_bogie]) + len(rows["bogie"])
        if not has("tow_eye"):
            if lines != 2: rep.err(f"{tag}: the axles stand on {lines} lines (each lone axle one, each bogie one): a machine on axles has exactly 2")
        else:
            zs = [a.get("z") for a in axles.values()]
            if all(number(z, -20, 20) for z in zs) and abs(sum(zs) / len(zs)) > 0.001:
                rep.err(f"{tag}: beside [tow_eye] the mean z of the wheels is 0, here {sum(zs) / len(zs):.3f}")
            radius = doc["wheels"].get("radius") if isinstance(doc.get("wheels"), dict) else None
            for n, a in axles.items():
                if number(radius, 0, 100) and number(a.get("y"), -20, 20) and abs(a["y"] - radius) > 0.001:
                    rep.err(f"{tag}: [[axle]] '{n}': beside [tow_eye] a hub stands the tyres' radius up (y = {radius})")
    for st in rows["steer"]:
        if not isinstance(st, dict): continue
        j = st.get("joint")
        if j not in axis_names or axis_names[j][0] != "articulation" or not axis_names[j][1]:
            rep.err(f"{tag}: [[steer]] '{st.get('name')}' joint = '{j}' is no motored articulation axis (one with hz)")
        if "ask" in st and "engine" not in st: rep.err(f"{tag}: [[steer]] '{st.get('name')}' has an ask and no engine")
    for k, mot in (("steer", True), ("roll_spring", False)):
        seen = set()
        for r in rows[k]:
            if isinstance(r, dict):
                if r.get("joint") in seen: rep.err(f"{tag}: two [[{k}]] on '{r.get('joint')}'")
                seen.add(r.get("joint"))
    for ax_name, (kind, motored) in axis_names.items():
        if kind == "articulation" and motored and ax_name not in [s.get("joint") for s in rows["steer"] if isinstance(s, dict)]:
            rep.err(f"{tag}: motored articulation axis '{ax_name}' has no [[steer]]")
    for rs in rows["roll_spring"]:
        if not isinstance(rs, dict): continue
        j = rs.get("joint")
        if j not in axis_names or axis_names[j][0] != "articulation" or axis_names[j][1]:
            rep.err(f"{tag}: [[roll_spring]] '{rs.get('name')}' joint = '{j}' is no free articulation axis")
        if rs.get("body") not in bodies: rep.err(f"{tag}: [[roll_spring]] '{rs.get('name')}' body is no [[body]]")
        if rs.get("axle") not in axles: rep.err(f"{tag}: [[roll_spring]] '{rs.get('name')}' axle is no [[axle]]")
    for r in rows["ram"]:
        if not isinstance(r, dict): continue
        if "ask" in r and "pump" not in r and not attachment: rep.err(f"{tag}: [[ram]] '{r.get('name')}' has an ask and no pump")
        if "revs" in r and not has("wheel_drive"): rep.err(f"{tag}: [[ram]] '{r.get('name')}' revs needs a [[wheel_drive]]")
        if isinstance(r.get("load"), dict) and r["load"].get("container") not in names_of(rows["container"]):
            rep.err(f"{tag}: [[ram]] '{r.get('name')}' load names no [[container]]")
    if has("tailgate"):
        for t in rows["tailgate"]:
            if isinstance(t, dict) and t.get("container") not in names_of(rows["container"]):
                rep.err(f"{tag}: [[tailgate]] '{t.get('name')}' names no [[container]]")
    pumps = names_of(rows["pump"])
    for word in ("hand", "outlets"):
        if word in pumps: rep.err(f"{tag}: no [[pump]] is named '{word}'")
    spool = [r for r in rows["ram"] if isinstance(r, dict) and r.get("pump") == "outlets" and "ask" not in r]
    if len(spool) > 1:
        rep.err(f"{tag}: {len(spool)} rams with pump = 'outlets' and no ask: the carrier has one spool")
    for r in spool:
        if axis_kinds.get(r.get("joint")) not in (None, "hinge", "slider"):
            rep.err(f"{tag}: [[ram]] '{r.get('name')}': the spool's outlets ram is on a hinge or a slider")
    if isinstance(doc.get("tow_eye"), dict):
        check_tow_eye(tag, doc["tow_eye"], rep)

    if has("wheel"):
        for k in OLDER_GEAR:
            if k in doc:
                shown = f"[{k}]" if not ITEM_TABLES[k][0] else f"[[{k}]]"
                rep.err(f"{tag}: [[wheel]] beside {shown}: an item stands on [[wheel]] rows or on the older rows, not both")
        if has("motor"):
            for e in rows["engine"]:
                for key in ("governor", "revs", "power"):
                    if isinstance(e, dict) and key in e: rep.err(f"{tag}: an engine on a [[motor]] has no {key}")
        check_running_gear(tag, doc, rows, rep)
    else:
        for k in GEAR_TABLES[1:]:
            if has(k): rep.err(f"{tag}: [[{k}]] needs [[wheel]] rows")

    for j in joints:
        if isinstance(j, dict):
            for a in j.get("axes") or []:
                if isinstance(a, dict) and a.get("set") and "step" not in scripts:
                    rep.err(f"{tag}: '{j.get('name')}.{a.get('name')}' is set = true and there is no [scripts] step")
    servo = any(isinstance(g, dict) and "servo" in g for g in rows["grade_hold"])
    if has("grade_hold") and not servo and "step" not in scripts: rep.err(f"{tag}: [[grade_hold]] needs a [scripts] step")
    if has("screen") and not has("grade_hold"): rep.err(f"{tag}: [[screen]] needs the [[grade_hold]]")
    if has("light_bar") and not has("screen"): rep.err(f"{tag}: [[light_bar]] needs the [[screen]]")
    if has("jolt_voice") and has("klonk"): rep.err(f"{tag}: a jolt voice and a klonk are never both on a machine")
    needs_model = any(has(k) for k in ("lamp", "key_fob", "driver", "screen")) or "wipers" in doc or "exhaust" in doc
    if needs_model and "model" not in doc: rep.err(f"{tag}: lamps, wipers, exhaust, key fob, driver and screen need [model]")
    tune = doc.get("tune") if isinstance(doc.get("tune"), dict) else {}
    if len(tune) > 64: rep.err(f"{tag}: [tune] has {len(tune)} entries, at most 64")

    # what only the staging4 build reads: one note an item, never an error
    newer = [k for k in GEAR_TABLES if k in doc]
    eye = doc.get("tow_eye") if isinstance(doc.get("tow_eye"), dict) else None
    if eye is not None:
        if number(eye.get("yaw_max_deg"), 89.000001, 170): newer.append("yaw_max_deg over 89")
        if len(rows["axle"]) - len(rows["bogie"]) > 1: newer.append("more than one trailer axle line")
        on_panel = [n for p in rows["panel"] if isinstance(p, dict) and isinstance(p.get("controls"), list) for n in p["controls"]]
        if not has("seat") and not attachment and any(n not in on_panel for n in names_of(rows["control"])):
            newer.append("a trailer control off a panel")
        if any(isinstance(r, dict) and r.get("pump") == "outlets" and "ask" in r for r in rows["ram"]):
            newer.append("an outlets ram with an ask")
    if newer:
        rep.warn(f"{tag}: {', '.join(newer)}: needs game build c0b48cb517ec or later, older builds may refuse the mod")

    # files it names
    named = []
    for k in ("step", "render", "cab"):
        if k in scripts: named.append(scripts[k])
    model = doc.get("model") if isinstance(doc.get("model"), dict) else {}
    for k in ("file", "rig", "walk", "coarse"):
        if isinstance(model.get(k), str): named.append(model[k])
    wavs = set()

    def walk(v):
        if isinstance(v, str) and v.lower().endswith(".wav"): wavs.add(v)
        elif isinstance(v, dict): [walk(x) for x in v.values()]
        elif isinstance(v, list): [walk(x) for x in v]
    for k in ("engine_voice", "pump_voice", "track_voice", "klonk", "horn", "bed_voice", "jolt_voice", "drive_voice", "ram_voice", "loop_voice"):
        walk(doc.get(k))
    if len(wavs) > 64: rep.err(f"{tag}: the voice rows name {len(wavs)} WAV files: at most 64")
    for f in named + sorted(wavs):
        if not isinstance(f, str) or os.path.basename(f) != f: rep.err(f"{tag}: '{f}': plain file names only, no folders"); continue
        p = os.path.join(folder, f)
        if not os.path.isfile(p): rep.err(f"{tag}: names '{f}', which is not in the folder"); continue
        ext = os.path.splitext(f)[1].lower()
        lim = 1 << 20 if f.endswith(".walk.toml") or "rig" in f else LIMITS.get(ext)
        if lim and os.path.getsize(p) > lim: rep.err(f"{f}: {os.path.getsize(p)} bytes, at most {lim}")
        if ext == ".wav": check_wav(p, rep)
        if ext == ".mesh":
            with open(p, "rb") as fh:
                if fh.read(4) != b"DIGM": rep.err(f"{f}: not a packed mesh (no DIGM): pack the GLB into a .mesh first")


def check_mod(folder):
    rep = Report(folder)
    man = os.path.join(folder, "mod.toml")
    if os.path.isfile(man) and os.path.getsize(man) > 64 * 1024: rep.err("mod.toml: over 64 KB")
    doc = load_toml(man, rep)
    if doc is None: return rep
    if "needs_build" in doc:
        rep.err("mod.toml: remove needs_build, the game writes it when it publishes a preview")
    for k in doc:
        if k not in ("needs_build", "format", "id", "name", "author", "version", "item", "requires"):
            rep.err(f"mod.toml: unknown key '{k}'")
    fmt = doc.get("format")
    if fmt != 2: rep.err(f"mod.toml: format = {fmt}: this game reads 2" if fmt is not None else "mod.toml: format is missing")
    check_id(rep, "mod.toml: id", doc.get("id"))
    if not isinstance(doc.get("name"), str) or not 1 <= len(doc["name"].encode()) <= 64:
        rep.err("mod.toml: name: text of 1 to 64 bytes")
    # Game-native [[requires]] rows are separate from loader folder dependencies.
    dependencies = doc.get("requires", [])
    if not isinstance(dependencies, list):
        rep.err("mod.toml: write dependencies as [[requires]]")
        dependencies = []
    required = set()
    for row in dependencies:
        if not isinstance(row, dict):
            rep.err("mod.toml: expected a [[requires]] row with an id")
            continue
        rid = row.get("id")
        check_id(rep, "mod.toml: [[requires]] id", rid)
        if not isinstance(rid, str):
            continue
        if rid == doc.get("id"):
            rep.err(f"mod.toml: cannot require itself ({rid})")
        if rid in required:
            rep.err(f"mod.toml: duplicate requirement '{rid}'")
        required.add(rid)
        if "min_version" in row and (type(row["min_version"]) is not int or row["min_version"] < 0):
            rep.err(f"mod.toml: [[requires]] '{rid}' min_version must be a non-negative integer")
        for key in sorted(set(row) - {"id", "min_version"}):
            rep.err(f"mod.toml: unknown [[requires]] key '{key}'")
    items = doc.get("item") or []
    if not isinstance(items, list):
        rep.err("mod.toml: expected [[item]] rows")
        items = []
    if not 1 <= len(items) <= 32: rep.err(f"mod.toml: {len(items)} [[item]] rows, 1 to 32")
    seen = set()
    for it in items:
        if not isinstance(it, dict):
            rep.err("mod.toml: expected a table for each [[item]]")
            continue
        iid, f = it.get("id"), it.get("file")
        check_id(rep, "mod.toml: item id", iid)
        if not isinstance(iid, str): continue
        if iid in GAME_ITEMS: rep.err(f"mod.toml: item id '{iid}' is the game's own")
        if iid in seen: rep.err(f"mod.toml: item id '{iid}' twice")
        seen.add(iid)
        if not isinstance(f, str) or not f.endswith(".toml") or os.path.basename(f) != f or f.lower() in ("mod.toml", "workshop.toml", ".workshop.toml"):
            rep.err(f"mod.toml: item '{iid}' file = {f!r}: a plain name ending in .toml"); continue
        check_item(folder, f, rep)
    for e in os.scandir(folder):
        if e.is_dir(): rep.warn(f"subfolder '{e.name}' is ignored by the game")
    return rep


def main(argv):
    if not argv or argv[0] in ("-h", "--help"):
        print(__doc__); return 0
    folders = []
    if argv[0] == "--all":
        for root in argv[1:]:
            for dp, dn, fn in os.walk(root):
                if "mod.toml" in fn:
                    folders.append(dp)
    else:
        folders = argv
    bad = 0
    for f in folders:
        rep = check_mod(f)
        status = "REFUSED" if rep.errors else "ok"
        print(f"{f}: {status}")
        for e in rep.errors: print(f"  error: {e}")
        for w in rep.warnings: print(f"  note:  {w}")
        bad += bool(rep.errors)
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
