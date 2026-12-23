"""Builds tools/sim and shows a device's screens on this PC: the station's (ADR-035) or the timer's (ADR-036), in a
window or drawn to PNG files.

    python tools/sim/sim.py                         the station in a 1280 x 720 window
    python tools/sim/sim.py --snap match stage/3    those pages as PNG files in logs/sim/ (pages by their path)
    python tools/sim/sim.py --device timer          the timer in a round window: b blue (held 1 s, a hold), y yellow,
                                                    s a shot heard, t the timer (IPSC, PRS)
    python tools/sim/sim.py --device timer --snap ipsc_running=b,beep,@1380,@1610
                                                    each script played from a fresh start and drawn to
                                                    logs/sim/timer/<name>.png (the steps: tools/sim/timer/sim_main.c)

The screens are the station's own sources (devices/station/main/ui and main/services), built with Visual Studio's C
compiler, CMake and Ninja against the LVGL and cJSON the station's build fetched (run `idf.py set-target esp32p4`
in devices/station once) and SDL2's Visual Studio package (OWMC_SDL2_DIR, or --sdl2). The card is tools/sim/card (made by
make_card.py from the boards' match, made when missing; card_targets is 35.3's, card_changed 35.7's, card_extremes 35.9's,
card_matchbook 35.32's: run
station_sim with --card tools/sim/card_extremes --match forty_stages), the world (clock, links, battery, wind) tools/sim/world.json.
Python from the venv at the repo root.
"""
import argparse
import os
import pathlib
import shutil
import subprocess
import sys

HERE = pathlib.Path(__file__).resolve().parent
REPO = HERE.parents[1]
BUILD = REPO / "build_sim"
VCVARS = pathlib.Path(r"C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat")
CMAKE = VCVARS.parents[3] / "Common7/IDE/CommonExtensions/Microsoft/CMake/CMake/bin/cmake.exe"
NINJA = pathlib.Path(r"C:\workspace\esp\tools\tools\ninja")


def build(sdl2):
    ninja = next(NINJA.glob("*/ninja.exe"), None) if NINJA.exists() else None
    args = [f'"{CMAKE}"', "-S", f'"{HERE}"', "-B", f'"{BUILD}"', "-G", "Ninja", "-DCMAKE_BUILD_TYPE=Release",
            "-DCMAKE_C_COMPILER=cl", f'-DSDL2_DIR="{sdl2}"']
    if ninja:
        args.append(f'-DCMAKE_MAKE_PROGRAM="{ninja}"')
    script = f'call "{VCVARS}" >nul && {" ".join(args)} >nul && "{CMAKE}" --build "{BUILD}"'
    result = subprocess.run(script, shell=True, capture_output=True, text=True)
    def ours_(line):  # our code: the station's and the sim's own, not the LVGL and cJSON fetched into managed_components
        p = line.replace("\\", "/")
        return (("devices/station/" in p or "devices/timer/" in p or "components/" in p or "tools/sim" in p)
                and "managed_components" not in p)
    ours = [l for l in result.stdout.splitlines() if ("warning" in l or "error" in l) and ours_(l)]
    for line in ours:
        print(line)
    if result.returncode:
        sys.stdout.write(result.stdout[-6000:] + result.stderr[-3000:])
        sys.exit("sim: the build failed")
    return BUILD


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--device", choices=("station", "timer"), default="station")
    ap.add_argument("--snap", nargs="+", metavar="PAGE", help="draw these pages to PNG instead of opening a window")
    ap.add_argument("--out", type=pathlib.Path, default=REPO / "logs" / "sim")
    ap.add_argument("--card", type=pathlib.Path, default=HERE / "card")
    ap.add_argument("--world", type=pathlib.Path, default=HERE / "world.json")
    ap.add_argument("--sdl2", default=os.environ.get("OWMC_SDL2_DIR", r"C:\workspace\third_party\SDL2-2.32.10"))
    args = ap.parse_args()
    if args.device == "timer":
        exe = build(args.sdl2) / "timer_sim.exe"
        if args.snap:
            out = args.out / "timer"
            out.mkdir(parents=True, exist_ok=True)
            sys.exit(subprocess.run([str(exe), "--snap", str(out)] + args.snap).returncode)
        subprocess.Popen([str(exe)])
        return
    cards = ("card", "card_targets", "card_changed", "card_extremes", "card_ipsc", "card_matchbook")
    if args.snap:           # snaps start from the same cards each run: a snap's keys may write to them ({pull})
        for c in cards:
            shutil.rmtree(HERE / c, ignore_errors=True)
    if not all((HERE / c).exists() for c in cards):
        subprocess.run([sys.executable, str(HERE / "make_card.py")], check=True)
    exe = build(args.sdl2) / "station_sim.exe"
    cmd = [str(exe), "--card", str(args.card), "--world", str(args.world)]
    if args.snap:
        args.out.mkdir(parents=True, exist_ok=True)
        sys.exit(subprocess.run(cmd + ["--snap", str(args.out)] + args.snap).returncode)
    subprocess.Popen(cmd)


if __name__ == "__main__":
    main()
