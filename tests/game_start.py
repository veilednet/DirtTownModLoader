"""Optional Windows smoke check against the local game. --version never opens a site."""
import argparse, os, shutil, subprocess, tempfile
from pathlib import Path
build = Path(__file__).resolve().parents[1]/'build/v4'
game = build.parents[3]
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--exe', type=Path, default=game/'dirttown.exe',
                    help='Game executable to test with the local Steam library and data.pack')
parser.add_argument('--expect', help='Require a specific game build ID in the startup log')
args = parser.parse_args()
assert args.exe.is_file(), args.exe
# Use the matching pack when testing a Steam directory outside the checkout.
if (args.exe.parent/'data.pack').is_file() and (args.exe.parent/'steam_api64.dll').is_file():
    game = args.exe.parent
with tempfile.TemporaryDirectory(dir=build,prefix='version-') as tmp:
    root = Path(tmp)
    shutil.copyfile(game/'steam_api64.dll',root/'steam_api64.dll')
    shutil.copyfile(args.exe,root/'dirttown.exe')
    shutil.copyfile(build/'version.dll',root/'version.dll')
    (root/'profile/Dirt Town/123/mods').mkdir(parents=True)
    (root/'profile/Dirt Town/123/sites').mkdir()
    (root/'mod_configs').mkdir()
    # A fixture declares SDK events without loading third-party code.
    for name,options in [('default',''),('core','spawner = false'),('spawner','spawner = true'),('script','spawner = false\nextended luau = true'),('dev','spawner = false\nmodder mode = true'),('all','spawner = true\nextended luau = true\nmodder mode = true'),('data','spawner = false')]:
        (root/'mod_configs/mod_loader.ini').write_text(options)
        if name == 'all':
            example=root/'mods/events'
            example.mkdir()
            (example/'mod.toml').write_text('events=["tick","draw_item","frame","camera","cab_screen"]\n')
        if name == 'data':
            example.rename(root/'mods/_events')
            shutil.copyfile(game/'data.pack',root/'data.pack')
            example=root/'mods/test'
            example.mkdir()
            (example/'mod.toml').write_text('[[site_edit]]\nfile="machines/dirtbike.toml"\nfind="mass = 190"\nreplace="mass = 180"\n')
        result = subprocess.run([root/'dirttown.exe','--version'],cwd=root,capture_output=True,timeout=25,
                               env={**os.environ,'APPDATA':str(root/'profile'),'LOCALAPPDATA':str(root/'local')})
        log=(root/'mods/modloader.log').read_text(encoding="utf-8",errors="replace")
        print(name, result.returncode, [s for s in log.splitlines() if s.startswith(('Plan:','kit: game ','spawner: on','Files and official','luau: math.abs','Unsupported build'))])
        assert result.returncode==0 and 'startup stopped' not in log and 'CRASH:' not in log, log[-1200:]
        if args.expect:
            assert any(line.startswith('game: Dirt Town ') and args.expect in line.split(',')[0].split()
                       for line in log.splitlines()), log[:400]
        assert 'on screen: "Mod Loader ' in log and 'no loader line' not in log, log
        assert ('F10 menu off' in log)==(name not in ('default','spawner','all')), log
        if name in ('core','data'):
            assert 'Gameplay integration inactive' in log and 'kit: game ' not in log
            if name == 'data':
                assert 'file reader hooked' in log and 'mass = 180' in (root/'mods/.cache/machines/dirtbike.toml').read_text()
                if 'Dirt Town 0.2.0 d92831bb5c11' in log:
                    assert 'file reader hooked at dirttown.exe+0x12768f0' in log, log
        else:
            assert 'Unsupported build' not in log and 'kit: game ' in log
            assert ('spawner: on' in log)==(name in ('default','spawner','all'))
            assert ('API found and checked' in log)==(name in ('script','all'))

            if name in ('default','spawner','all'):
                assert 'catalog yes with' in log and 'send back yes, owned list yes' in log, log
                if any(id in log for id in ('8bc760ee0dcf','c0b48cb517ec','778e4f870e24','b9b1e6c63227','d92831bb5c11')):
                    assert 'delivery prices: yes' in log and 'not what was expected' not in log, log
            if name in ('script','all'):
                assert 'luau: world.info: 10 of 10' in log, log
                if 'Dirt Town 0.2.0 2d4db417ddf2' in log:
                    assert 'simulators site+0x156F8, spawn beside game+0xD558A0' in log, log
                    assert 'get cell +0x8ECBF0, set cell +0x906630, grid fields +0x0' in log, log
                if 'Dirt Town 0.2.0 a6b08be93651' in log:
                    assert 'simulators site+0x158B8, spawn beside game+0xD65120' in log, log
                    assert 'get cell +0x8FA430, set cell +0x913E70, grid fields +0x0' in log, log
                if 'Dirt Town 0.2.0 6b14b4017d86' in log:
                    assert 'simulators site+0x15958, spawn beside game+0xD70B20' in log, log
                    assert 'get cell +0x9045B0, set cell +0x91DFF0, grid fields +0x0' in log, log
                if 'Dirt Town 0.2.0 8bc760ee0dcf' in log:
                    assert 'simulators site+0x15C18, spawn beside game+0xD52C60' in log, log
                    assert 'get cell +0x8F9FB0, set cell +0x914620, grid fields +0x0' in log, log
                    assert 'terrain water: set depth game+0x914CD0, depths at grid+0x1E0' in log, log
                if 'Dirt Town 0.2.0 c0b48cb517ec' in log:
                    assert 'get cell +0x8D5B70, set cell +0x8F01E0, grid fields +0x0' in log, log
                    assert 'terrain water: set depth game+0x8F0890, depths at grid+0x1E0' in log, log
                    assert 'tasks at site+0x56A0, state at site+0x145D0' in log, log
                    assert 'done records site+0x1D28' in log, log
                if '8bc760ee0dcf' in log.split(',')[0]:
                    assert 'trees at site+0x10960, 0x2E0 each, body +0x2C4, physics site+0x4A40, removal game+0x1218FE0' in log, log
                elif 'c0b48cb517ec' in log.split(',')[0]:
                    assert 'trees at site+0xF0A0, 0x300 each, body +0x2E4, physics site+0x4260, removal game+0x11A5370 (with a reason)' in log, log
                elif '778e4f870e24' in log.split(',')[0]:
                    assert 'trees at site+0xDA70, 0x300 each, body +0x2E4, physics site+0x2D10, removal game+0x11D5570 (with a reason)' in log, log
                elif 'b9b1e6c63227' in log.split(',')[0]:
                    assert 'trees at site+0xD9F8, 0x300 each, body +0x2E4, physics site+0x2C20, removal game+0x11D1950 (with a reason)' in log, log
                elif 'd92831bb5c11' in log.split(',')[0]:
                    assert 'trees at site+0xDA38, 0x300 each, body +0x2E4, physics site+0x2C60, removal game+0x1108190 (with a reason)' in log, log
                else:
                    assert 'world.logs is off' in log, log
                if 'Dirt Town 0.2.0 778e4f870e24' in log:
                    assert 'money at site+0xE058->0x68' in log and 'falling flag +0x808->0xEC' in log, log
                    assert 'rain +0x808->0x0, snowfall +0x7AC, wetness +0x808->0x4, season +0x808->0x1C' in log and 'NOT all found' not in log, log
                    assert 'get cell +0x8DD630, set cell +0x8F7CA0, grid fields +0x0' in log, log
                    assert 'terrain water: set depth game+0x8F8350, depths at grid+0x1E0' in log, log
                    assert 'tasks at site+0x4150, state at site+0xB28->0x1E0' in log, log
                    assert 'world.complete_job: game+0xF40530, done records site+0xB28->0x128' in log, log
                    assert 'world.remove: game+0x1043080' in log, log
                if 'Dirt Town 0.2.0 b9b1e6c63227' in log:
                    assert 'money at site+0xDFD8->0x68' in log and 'falling flag +0x7B8->0xEC' in log, log
                    assert 'rain +0x7B8->0x0, snowfall +0x7A8->0x4, wetness +0x7B8->0x4, season +0x7B8->0x1C' in log and 'NOT all found' not in log, log
                    assert 'get cell +0x8F4770, set cell +0x90E2E0, grid fields +0x0' in log, log
                    assert 'tasks at site+0x40A8, state at site+0xAC8->0x1E0' in log, log
                    assert 'world.complete_job: game+0xF3DBF0, done records site+0xAC8->0x128' in log, log
                    assert 'world.remove: game+0x103FC30' in log, log
                    assert 'terrain water: set depth game+0x90E990, depths at grid+0x1E0' in log, log
                if 'Dirt Town 0.2.0 d92831bb5c11' in log:
                    assert 'money at site+0xE018->0x68' in log and 'falling flag +0x7D0->0xEC' in log, log
                    assert 'rain +0x7D0->0x0, snowfall +0x7C0->0x4, wetness +0x7D0->0x4, season +0x7D0->0x1C' in log and 'NOT all found' not in log, log
                    assert 'height at machine+0x22F8, material at +0x2CD0, names at +0x2CB0' in log and 'terrain is off' not in log, log
                    assert 'get cell +0x8B6410, set cell +0x8B6C00, grid fields +0x0' in log, log
                    assert 'tasks at site+0x40E8, state at site+0xAE8->0x1E0' in log, log
                    assert 'world.complete_job: game+0xE9C250, done records site+0xAE8->0x128' in log, log
                    assert 'world.remove: game+0xF8B510' in log, log
                    assert 'terrain water: set depth game+0x8B78F0, depths at grid+0x1C8' in log, log
            if 'Dirt Town 0.2.0 778e4f870e24' in log:
                assert 'not verified' not in log and 'not what was expected' not in log, log
                assert 'catalog yes with 34 stock rows' in log, log
                assert 'simulators site+0x11B38, spawn beside game+0xDDED70' in log, log
            if 'Dirt Town 0.2.0 b9b1e6c63227' in log:
                assert 'not verified' not in log and 'not what was expected' not in log, log
                assert 'catalog yes with 34 stock rows' in log, log
                assert 'simulators site+0x11AB8, spawn beside game+0xDE4730' in log, log
            if 'Dirt Town 0.2.0 d92831bb5c11' in log:
                assert 'not verified' not in log and 'not what was expected' not in log, log
                assert 'catalog yes with 34 stock rows' in log, log
                assert 'simulators site+0x11B18, spawn beside game+0xD697F0' in log, log
            if 'Dirt Town 0.2.0 c0b48cb517ec' in log:
                assert 'local station insertion not verified' not in log, log
                assert 'catalog yes with 34 stock rows' in log, log
                assert 'simulators site+0x13A78, spawn beside game+0xCE7870' in log, log
            if name in ('dev','all'):
                assert 'spawner' in log, log
            if name == 'all':
                assert 'tick draw_item frame spawner cab_screen camera' in log, log
