"""Build the portable Windows x64 application with Zig's bundled MinGW."""
import argparse
import os
from pathlib import Path
import plistlib
import shutil
from string import Template
import struct
import subprocess
import sys
import zipfile

ROOT = Path(__file__).resolve().parents[1]
EXE = ROOT / "build" / "SeaWindow.exe"


def run(*args):
    subprocess.run(args, cwd=ROOT, check=True)


def resources():
    # Keep Explorer, the manifest and the Mac bundle on the same release.
    version = plistlib.loads((ROOT / "Info.plist").read_bytes())["CFBundleShortVersionString"]
    parts = version.split(".")
    if not (1 <= len(parts) <= 4 and all(p.isdecimal() and int(p) < 65536 for p in parts)):
        raise ValueError("Expected a numeric release version")
    full = ".".join(parts + ["0"] * (4 - len(parts)))
    for name in ("SeaWindow.rc", "SeaWindow.manifest"):
        source = ROOT / "windows" / (name + ".in")
        data = Template(source.read_text(encoding="utf-8")).substitute(
            version=version, full=full, numbers=full.replace(".", ","))
        (ROOT / "build" / name).write_text(data, encoding="utf-8")
    return full


def verify_gui(full):
    data = EXE.read_bytes()
    pe = struct.unpack_from("<I", data, 0x3C)[0]
    machine = struct.unpack_from("<H", data, pe + 4)[0]
    subsystem = struct.unpack_from("<H", data, pe + 24 + 68)[0]
    if data[pe:pe+4] != b"PE\0\0" or machine != 0x8664 or subsystem != 2:
        raise ValueError("Expected a Windows x64 GUI executable")
    if b"asInvoker" not in data or b"\x89PNG\r\n\x1a\n" not in data:
        raise ValueError("Missing manifest or icon resource")
    if full.encode("utf-16le") not in data or full.encode("ascii") not in data:
        raise ValueError("Missing Windows version metadata")
    guide = EXE.with_name("SeaWindow-Guide.html").read_bytes()
    if guide not in data or not guide.startswith(b"<!DOCTYPE html>"):
        raise ValueError("Missing offline guide")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--test", action="store_true", help="Build tests and run on Windows")
    parser.add_argument("--rc", help="Use a standalone rc-compatible resource compiler")
    options = parser.parse_args()
    run(sys.executable, "-B", "bake.py", "--share")
    run(sys.executable, "-B", "export_guide.py")
    full = resources()
    rc = [options.rc] if options.rc else ["zig", "rc"]
    # Keep RC inputs together. Some resource compilers convert include paths
    # to Windows separators even when cross-compiling on a POSIX host.
    if options.rc and Path(options.rc).is_file():
        rc = [str(Path(options.rc).resolve())]
    shutil.copyfile(ROOT / "windows" / "SeaWindow.ico", EXE.parent / "SeaWindow.ico")
    subprocess.run([*rc, "/foSeaWindow.res", "SeaWindow.rc"], cwd=EXE.parent, check=True)
    cc = ["zig", "cc", "-target", "x86_64-windows-gnu", "-std=c11", "-O2", "-s",
          "-Wall", "-Wextra", "-Wno-unused-parameter", "-Ibuild", "-Isea"]
    renderer = ["Engine.c", "windows/Raster.c"]
    run(*cc, *renderer, "ShoalClock.c", "Music.c", "MusicMode.c", "windows/MusicInput.c",
        "windows/App.c", "build/SeaWindow.res", "-Wl,--subsystem,windows",
        "-luser32", "-lcomctl32", "-lgdi32", "-lole32", "-lshell32", "-ladvapi32", "-o", "build/SeaWindow.exe")
    verify_gui(full)
    link = EXE.with_name("SeaLink.exe")
    subprocess.run(["go", "build", "-trimpath", "-buildvcs=false", "-ldflags=-s -w", "-o", str(link), "."],
                   cwd=ROOT / "link", env=dict(os.environ, GOOS="windows", GOARCH="amd64", CGO_ENABLED="0"), check=True)
    if options.test:
        # Engine tests use assert for test actions. Music tests use a fake playback device.
        for name, sources in (("crab-tests", ["CrabTests.c", "windows/Raster.c"]),
                              ("species-tests", ["-DHOST", "SpeciesTests.c"]),
                              ("music-tests", ["MusicTests.c", "Music.c", "MusicMode.c", "Engine.c"]),
                              ("test-raster", [*renderer, "windows/TestRaster.c"])):
            test = EXE.with_name(name + ".exe")
            run(*cc, "-O0", "-UNDEBUG", *sources, "-o", str(test))
            if os.name == "nt":
                run(str(test))
        if os.name == "nt":
            run(str(EXE), "--self-test")
            print("PASS: hidden Win32 window, crab portraits, offline guide, sightings, feeding, resize, click-through")
        else:
            print("Cross-compiled only. Run --test on Windows for native verification.")
    archive = EXE.with_name("SeaWindow-Windows-x64.zip")
    with zipfile.ZipFile(archive, "w", zipfile.ZIP_DEFLATED) as bundle:
        bundle.write(EXE, EXE.name)
        bundle.write(link, link.name)
    print(archive)


if __name__ == "__main__":
    main()
