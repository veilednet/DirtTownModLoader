"""Local check: code mods can hook the camera call while the loader's camera event uses it. --version opens no site.
Build the fixture first, in a MSVC prompt: cl /EHsc /std:c++20 /MT /LD /Isdk /Fobuild\\v4\\ /Febuild\\v4\\shared_hook.dll tests\\shared_hook.cpp"""
import argparse, os, re, shutil, subprocess, tempfile
from pathlib import Path
loader = Path(__file__).resolve().parents[1]
build = loader/'build/v4'
game = loader.parents[1]
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--exe', type=Path, required=True, help='Executable of a supported game build')
parser.add_argument('--dll', type=Path, default=build/'version.dll', help='Loader to test')
parser.add_argument('--id', required=True, help='Its game build ID')
args = parser.parse_args()
# the row of this build in kit.cpp: ... hudSite, hudFn, lateSite, lateFn, "before", reg, mouse, "bytes", len,
# cabCall, cabDraw, camCall, camFn
row = re.search(r'\{ "%s", \d+,(.*?)\n    \}' % args.id, (loader/'src/kit.cpp').read_text(encoding='utf-8') + '\n    }', re.S).group(1)
h = '(0x[0-9A-Fa-f]+)'
hud = re.search(rf'{h}, {h}, {h}, {h}, "[0-9a-f]+", \d', row).groups()
cam = re.search(rf'"[0-9a-f]+", \d+,\s*{h}, {h}, {h}, {h},', row).groups()
env = {'HOOK_SITE': cam[2], 'HOOK_FN': cam[3], 'HOOK_REFUSED': hud[0], 'HOOK_REFUSED_FN': hud[1]}
with tempfile.TemporaryDirectory(dir=build, prefix='hook-') as tmp:
    root = Path(tmp)
    if (args.exe.parent/'steam_api64.dll').is_file():
        game = args.exe.parent
    shutil.copyfile(game/'steam_api64.dll', root/'steam_api64.dll')
    shutil.copyfile(args.exe, root/'dirttown.exe')
    shutil.copyfile(args.dll, root/'version.dll')
    (root/'profile/Dirt Town/123/mods').mkdir(parents=True)
    (root/'profile/Dirt Town/123/sites').mkdir()
    (root/'mod_configs').mkdir()
    mod = root/'mods/shared_hook'
    mod.mkdir(parents=True)
    (mod/'mod.toml').write_text('events = ["camera", "camera_view"]\n')
    shutil.copyfile(build/'shared_hook.dll', mod/'shared_hook.dll')
    result = subprocess.run([root/'dirttown.exe', '--version'], cwd=root, capture_output=True, timeout=25,
                            env={**os.environ, **env, 'APPDATA': str(root/'profile'), 'LOCALAPPDATA': str(root/'local')})
    log = (root/'mods/modloader.log').read_text(encoding='utf-8', errors='replace')
    lines = [s for s in log.splitlines() if s.startswith('shared_hook:')]
    print(args.id, result.returncode, lines[-1] if lines else log[-600:])
    assert "event 1, wrong target 0, hooks 1 1, loader's HUD call 0" in log, log
    checked = args.id in ('8bc760ee0dcf', 'd92831bb5c11')
    assert ('view 1 order baevoAB' if checked else 'view 0 order baeAB') in log, log
    if checked:
        assert 'free camera passed' in log, lines
    assert 'order baeAB, event saw 4, returned 704' in log and 'CRASH:' not in log, log
