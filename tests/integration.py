"""Run the built DLL inside our own host, never in the game or a live Steam profile."""
import hashlib, os, shutil, subprocess, sys, tempfile, tomllib, zipfile
from pathlib import Path

loader = Path(__file__).resolve().parents[1]
build = loader / "build/v4"
if not __debug__:
    raise SystemExit("Assertions are required")
def put(p, text):
    p.parent.mkdir(parents=True, exist_ok=True)
    p.write_text(text, encoding="utf-8")
def hashfile(path):
    return hashlib.sha256(path.read_bytes()).digest()

def suite(root):
    mods = root / "mods"
    mods.mkdir()
    profile = root / "app/Dirt Town/123"
    native = profile / "mods"
    native.mkdir(parents=True)
    (profile / "sites").mkdir()
    ini = root / "mod_configs/mod_loader.ini"
    for f in ["host.exe","version.dll"]:
        shutil.copyfile(build/f, root/f)
    def run():
        process = subprocess.run([root/"host.exe"], cwd=root, env={**os.environ,"APPDATA":str(root/"app")},
                                 capture_output=True, timeout=20)
        log = (mods/"modloader.log").read_text(encoding="utf-8",errors="replace")
        assert process.returncode == 0, (process.returncode, log[-1000:])
        assert "startup stopped" not in log and "format 2 (1 mods folder)" in log, log[-1400:]
        assert hashfile(root/"version.dll")==hashfile(build/"version.dll")
        return log
    log = run()
    assert "spawner on" in log and "extended Luau off" in log and "developer tools off" in log, log
    assert "Unsupported build abc123def456" in log and not (mods/"modloader_notices.txt").exists(), log
    assert "spawner = true" in ini.read_text() and "extended luau = false" in ini.read_text()
    print("PASS clean install has F10 on, quiet on an unknown game")
    put(ini, ini.read_text().replace("spawner = true", "spawner = false"))
    log = run()
    assert "Gameplay integration inactive" in log and "spawner off" in log and "extended Luau off" in log
    assert "abc123def456" in log, log
    assert "spawner = false" in ini.read_text() and "strict game versions" not in ini.read_text()
    print("PASS clean startup, exports, forwarding and no runtime services")
    # 4.0.0 to 4.1.0 wrote F10 off by default. Turned on once; a choice made later stays.
    old = ("# Dirt Town Mod Loader 4\n# Optional tools. Leave these off for ordinary mods.\n\n# Enable the optional machine menu. "
           "Restart after changing this.\nspawner = false\n\n# Key for the spawner when enabled.\nspawner menu = F8\n")
    for eol in ("\n", "\r\n"):
        ini.write_bytes(old.replace("\n", eol).encode())
        log = run()
        assert "spawner on" in log and "F10 turned on" in log, log
        text = ini.read_bytes().decode()
        assert "spawner = true" + eol in text and "spawner menu = F8" + eol in text and "Enable the optional" not in text, text
        ini.write_bytes(text.replace("spawner = true", "spawner = false").encode())
        log = run()
        assert "spawner off" in log and "F10 turned on" not in log and "spawner = false" in ini.read_text(), log
    ini.write_bytes(old.replace("spawner = false", "spawner = true").encode())
    assert "F10 turned on" not in run()
    put(ini, "spawner = false\nspawner menu = F10\n")
    assert "spawner off" in run()
    print("PASS F10 turned on once where an older loader wrote it off")
    put(ini,"# custom\nspawner menu = F7\nstrict game versions = false\nhot reload = true\n")
    put(mods/"outer/a/mod.toml",'name="Nested duplicate"')
    put(mods/"a/mod.toml",'name = "Dependent"\nrequires = ["z"]\n[[site_edit]]\nfile="props.toml"\nfind="old"\nreplace="new"\n')
    put(mods/"z/override/props.toml",'value="old"\n')
    put(mods/"z/mod.toml",'name="Base"\n[[setting]]\nname="speed"\ndefault=3\n')
    put(mods/"z/loader/version.dll","DT-MOD-LOADER-VERSION=99.0.0;")
    put(mods/"broken/mod.toml",'needs=["absent"]\n')
    put(mods/"broken/override/no.toml","bad")
    put(mods/"off/mod.toml",'enabled=false\n')
    put(mods/"cycle/mod.toml",'requires=["cycle"]\n')
    put(mods/"nope/mod.toml",'requires=["missing"]\n')
    put(mods/"_parked/mod.toml","")
    put(mods/"path/mod.toml",'[[site_edit]]\nfile="../bad.toml"\nappend="bad"\n')
    put(mods/"other/mod.toml",'game = [\n "123456789abc",\n]\n')
    put(mods/"other/override/wrong.toml","bad")
    put(mods/"other/other.dll","test dummy, never load")
    put(mods/"modloader_notices.txt","game:abc123def456|other (made for 123456789abc)\nformat2|legacy\n")
    log = run()
    assert 'ready z' in log, log
    assert "skip duplicate nested folder" in log and log.count("ready a") == 1
    assert log.index("ready z")<log.index("ready a")
    assert "missing required file" in log and "skip cycle" in log and "skip nope" in log
    assert "skip other" in log and "ready _parked" not in log and "0 native plugins" in log
    assert not (mods/"bad.toml").exists() and "relative game path" in log
    assert 'speed = 3' in (root/"mod_configs/z.ini").read_text()
    assert 'spawner menu = F7' in ini.read_text() and "spawner on" in log and "spawner = true" in ini.read_text()
    put(ini, ini.read_text().replace("spawner = true", "spawner = false"))
    assert tomllib.loads((mods/".cache/props.toml").read_text())["value"]=="new"
    assert not (mods/".data/loader_trial.txt").exists()
    print("PASS dependencies, version gates, settings migration, safe edits, no self-update")
    source = mods/"maps/sites/example"
    target = profile/"sites/example"
    put(target/"manual.toml", "user")
    put(source/"manual.toml", "do not replace")
    put(source/"example.toml", "original")
    put(source/"extra.txt", "managed")
    put(mods/"a/override/check.txt","winner")
    put(mods/"z/check.txt","base")
    (mods/"z/override/props.toml").rename(mods/"z/props.toml")
    (mods/"z/override").rmdir()
    log = run()
    assert "check.txt also comes from z (a wins)" in log
    assert (target/"manual.toml").read_text()=="user"
    put(target/"example.toml","my edited site")
    put(source/"example.toml","updated")
    run()
    assert (target/"example.toml").read_text()=="my edited site"
    (mods/"maps").rename(mods/"_maps")
    run()
    assert (target/"manual.toml").exists() and (target/"example.toml").exists() and not (target/"extra.txt").exists()
    print("PASS mixed override layouts and site ownership")
    put(mods/"plugin/mod.toml",'needs=["dummy.dll"]')
    put(mods/"plugin/dummy.dll","not executable")
    size = (root/"host.exe").stat().st_size
    with (mods/"modloader_notices.txt").open("a") as f: f.write(f"build:{size}:abc123def456|plugin\n")
    log = run()
    assert f"notice shown before (build:{size}:abc123def456|plugin)" in log, log
    assert "Native plugins skipped" in log and "code mod FAILED" not in log
    (mods/"plugin").rename(mods/"_plugin")
    print("PASS unknown game rejects native plugin before loading")
    put(mods/"old/official/old/mod.toml","format = 1")
    put(mods/"old/wrong.dll","test dummy, never load")
    put(mods/"old/official/current/mod.toml","format = 2")
    put(mods/"old/official/current/model.mesh","first")
    put(mods/"manual/official/manual/mod.toml","format = 2")
    put(native/"manual/mod.toml","manual")
    dest = native / "current"
    src = mods / "old/official/current"
    log = run()
    assert (dest/"model.mesh").read_text()=="first" and not (native/"old").exists()
    assert "already installed manually" in log and (native/"manual/mod.toml").read_text()=="manual"
    assert "0 native plugins" in log
    marker=dest/".modloader"
    before=marker.read_bytes()
    assert "is current" in run()
    put(src/"model.mesh","second")
    put(src/"workshop.toml","refused in a package")
    put(mods/"modloader_notices.txt","broken|old (official install failed, see modloader.log)\ngame:abc123def456|other (made for 123456789abc)\n")
    assert "failed to install" in run()
    assert marker.read_bytes()==before and (dest/"model.mesh").read_text()=="first"
    (src/"workshop.toml").unlink()
    put(src/"extras/notes.txt","the game reads no subfolders")
    put(mods/"direct/mod.toml","format = 2")
    put(mods/"both/mod.toml","format = 2")
    put(native/"both/mod.toml","format = 2")
    put(mods/"modloader_notices.txt","misplaced|direct\ngame:abc123def456|other (made for 123456789abc)\nformat2|old\n")
    log = run()
    assert "subfolder extras" in log and not (dest/"extras").exists()
    assert "notice shown before (misplaced|direct)" in log and "both belongs" in log and "it is there too" in log
    shutil.rmtree(mods/"direct")
    shutil.rmtree(mods/"both")
    shutil.rmtree(native/"both")
    assert (dest/"model.mesh").read_text()=="second" and marker.read_bytes()!=before
    (dest/"model.mesh").write_text("broken")
    run()
    assert (dest/"model.mesh").read_text()=="second"
    dest.rename(root/"held")
    run()
    assert (dest/"model.mesh").read_text()=="second"
    (mods/"old").rename(mods/"_old")
    run()
    assert not dest.exists() and (native/"manual/mod.toml").exists()
    print("PASS official install, manual ownership, rollback, repair, recovery and parking")
    put(mods/"published/official/published/mod.toml","format = 2")
    run()
    pub = native/"published"
    put(pub/"workshop.toml", "local publication")
    put(mods/"published/official/published/mod.toml","format = 2\nversion = 2")
    run()
    assert (pub/"mod.toml").read_text()=="format = 2"
    (mods/"published").rename(mods/"_published")
    run()
    assert (pub/"workshop.toml").read_text()=="local publication"
    print("PASS preserve Workshop metadata on upgrade and removal")
    put(root/"check-sdk","")
    put(ini,"modder mode = true\ntest mod = other\nspawner = true\nextended luau = true\n")
    # Only exercise feature selection. The fixture has no gameplay code.
    (mods/"other/other.dll").unlink()
    log = run()
    assert "developer: testing other" in log and "Unsupported build" in log
    assert "spawner on, extended Luau on" in log and "API found and checked" not in log
    print("PASS developer opt-in, SDK v5, unsupported build fallback")
    if "--local-packages" in sys.argv:
        put(ini,"spawner = false\n")
        (root/"check-sdk").unlink()
        (mods/"other").rename(mods/"_other")
        game = loader.parents[1]
        packages = ["HeavyHaul_3.0.zip","LonghoodDumpTruck_3.0.zip","CedarCreek_2.1.1.zip","GlenHelenMX.zip","zz_proptest.zip"]
        for name in packages:
            with zipfile.ZipFile(game/"mods"/name) as z:
                assert not any(n.lower().endswith(".dll") for n in z.namelist())
            shutil.copyfile(game/"mods"/name,mods/name)
        (mods/"z").rename(mods/"_z")
        (mods/"a").rename(mods/"_a")
        log=run()
        assert "0 native plugins" in log and "Gameplay integration inactive" in log,log
        for name in packages[:2]:
            with zipfile.ZipFile(mods/name) as z:
                for n in z.namelist():
                    if "/official/" in n and n.count("/")>3:
                        assert (native/n.split("/official/")[1]).read_bytes()==z.read(n)
        assert len(tomllib.loads((mods/".cache/props.toml").read_text(encoding="utf-8"))["prop"])==1122
        assert (profile/"sites/glen_helen_mx/glen_helen_mx.toml").is_file()
        print("PASS five local archives, 21 official files, copied site and 1122 merged props")

with tempfile.TemporaryDirectory(dir=build,prefix="test-") as tmp:
    suite(Path(tmp))
