"""Assemble the Windows runtime and the separate author kit from explicit inputs."""
import argparse
import hashlib
from pathlib import Path
import tempfile
import zipfile

ROOT = Path(__file__).resolve().parents[1]
BUILD = ROOT / "build/v4"
RELEASE = "4.1.9"
IMGUI = "third_party/imgui-1.92.9-docking"


def bundles():
    dll = (BUILD / "version.dll").read_bytes()
    version = RELEASE.partition("-")[0]
    if (b"DT-MOD-LOADER-VERSION=" + version.encode() + b";" not in dll
            or RELEASE.encode("utf-16-le") not in dll):
        raise ValueError("Unexpected loader build. Run build.bat and check RELEASE.")
    readme = (ROOT / "INSTALL.txt").read_bytes().replace(b"\r\n", b"\n").replace(b"\n", b"\r\n")
    player = {
        "version.dll": dll,
        "Dirt Town Mod Loader - README.txt": readme,
        "licenses/Dirt Town Mod Loader.txt": (ROOT / "LICENSE").read_bytes(),
        "licenses/Dear ImGui.txt": (ROOT / IMGUI / "LICENSE.txt").read_bytes(),
    }
    sources = [
        "README.md", "INSTALL.txt", "LICENSE", "tools/README.md", "tools/vsenv.bat",
        "tools/dt_check.py", "tools/dt_files.py", "tools/dt_glb.py",
        "tools/dt_mesh.py", "tools/dt_walk.py",
        "sdk/camera.h", "sdk/imconfig_game.h", "sdk/modloader.h", "sdk/paper.h",
        "examples/code_mod/README.md", "examples/code_mod/mod/mod.toml",
        "examples/code_mod/src/hello.cpp", "examples/data_mod/README.md",
        "examples/data_mod/mod.toml", "examples/data_mod/ui/machines/dozer.jpg",
    ]
    sources.extend("docs/" + p.name for p in (ROOT / "docs").glob("*.md"))
    sdk = {path: (ROOT / path).read_bytes() for path in sources}
    return {f"DirtTownModLoader_{RELEASE}.zip": player,
            f"DirtTownModLoader_SDK_{RELEASE}.zip": sdk}


def package(out, check=None):
    filesets = bundles()
    for files in filesets.values():
        if check:
            check(files)
    out.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=out) as tmp:
        for name, files in filesets.items():
            path = Path(tmp) / name
            with zipfile.ZipFile(path, "w") as archive:
                for rel, data in sorted(files.items()):
                    archive.writestr(zipfile.ZipInfo(rel), data, zipfile.ZIP_DEFLATED, 9)
            with zipfile.ZipFile(path) as archive:
                if set(archive.namelist()) != files.keys() or archive.testzip() is not None:
                    raise RuntimeError(f"Archive verification failed for {name}")
        sums = ""
        for name in filesets:
            path = (Path(tmp) / name).replace(out / name)
            digest = hashlib.sha256(path.read_bytes()).hexdigest()
            sums += f"{digest}  {name}\n"
            print(name, path.stat().st_size, digest)
        (out / f"DirtTownModLoader_{RELEASE}.sha256").write_text(sums, newline="\n")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--out", type=Path, default=BUILD / "release")
    package(parser.parse_args().out)
