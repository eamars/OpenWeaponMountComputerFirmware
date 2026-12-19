"""Builds station_sim (the station's match screens on a PC) and renders match files to PNG pictures.

    python tools/station_sim/station_sim.py [--rifle NAME] [--resolver] [--out DIR] FILE.json...

The screens are station/components/match, the code the station's firmware runs, built here with Visual Studio's C
compiler, CMake and Ninja against LVGL from managed_components and cJSON from the registry's espressif/cjson
(--cjson DIR until the station's own build has fetched it). The fonts are made with lv_font_conv from LVGL's
Montserrat Medium, wider than the station's IBM Plex Sans Condensed: a word that fits here fits on the station.
Pictures go to logs/station_sim/ (not tracked). Python from the venv at the repo root.
"""
import argparse
import os
import pathlib
import subprocess
import sys

HERE = pathlib.Path(__file__).resolve().parent
REPO = HERE.parents[1]
BUILD = REPO / "build_station_sim"
VCVARS = pathlib.Path(r"C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat")
VS_CMAKE = VCVARS.parents[3] / "Common7/IDE/CommonExtensions/Microsoft/CMake"
NINJA = pathlib.Path(r"C:\workspace\esp\tools\tools\ninja")
FONT_TTF = REPO / "managed_components/lvgl__lvgl/examples/xml_project/fonts/Montserrat-Medium.ttf"
FONT_SIZES = (24, 32, 40, 48)
SYMBOLS = "•×→←↑↓≈°–—…·‘’“”"


def fonts():
    """The renderer's fonts, made once with lv_font_conv (already used for the unit's fonts)."""
    out = HERE / "fonts"
    out.mkdir(exist_ok=True)
    for size in FONT_SIZES:
        target = out / f"station_font_{size}.c"
        if target.exists():
            continue
        subprocess.run(["npx", "--no-install", "lv_font_conv", "--font", str(FONT_TTF), "-r", "0x20-0x7E",
                        "-r", "0xA0-0xFF", "--symbols", SYMBOLS, "--size", str(size), "--bpp", "4", "--format", "lvgl",
                        "--no-compress", "--lv-include", "lvgl.h", "--lv-font-name", f"station_font_{size}",
                        "-o", str(target)], check=True, shell=True)


def build(cjson):
    ninja = next(NINJA.glob("*/ninja.exe"), None) if NINJA.exists() else None
    cmake = VS_CMAKE / "CMake/bin/cmake.exe"
    args = [f'"{cmake}"', "-S", f'"{HERE}"', "-B", f'"{BUILD}"', "-G", "Ninja", "-DCMAKE_BUILD_TYPE=Release",
            "-DCMAKE_C_COMPILER=cl"]
    if ninja:
        args.append(f'-DCMAKE_MAKE_PROGRAM="{ninja}"')
    if cjson:
        args.append(f'-DCJSON_DIR="{cjson}"')
    script = f'call "{VCVARS}" >nul && {" ".join(args)} >nul && "{cmake}" --build "{BUILD}"'
    result = subprocess.run(script, shell=True, capture_output=True, text=True)
    if result.returncode:
        sys.stdout.write(result.stdout[-6000:] + result.stderr[-3000:])
        sys.exit("station_sim: the build failed")
    warnings = [l for l in result.stdout.splitlines() if "warning" in l and "station" in l.replace("\\", "/")]
    for line in warnings:
        print(line)
    return BUILD / "station_sim.exe"


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("files", nargs="+")
    ap.add_argument("--rifle")
    ap.add_argument("--resolver", action="store_true")
    ap.add_argument("--cjson", help="a folder with cJSON.c (espressif/cjson), until station/ has fetched its own")
    ap.add_argument("--out", type=pathlib.Path, default=REPO / "logs/station_sim")
    args = ap.parse_args()
    fonts()
    exe = build(args.cjson)
    args.out.mkdir(parents=True, exist_ok=True)
    cmd = [str(exe), str(args.out)]
    if args.rifle:
        cmd += ["--rifle", args.rifle]
    if args.resolver:
        cmd.append("--resolver")
    cmd += args.files
    sys.exit(subprocess.run(cmd).returncode)


if __name__ == "__main__":
    main()
