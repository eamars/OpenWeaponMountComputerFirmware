"""Builds xero_check and runs the station's code for the Garmin Xero (ADR-040) on this PC, with no Xero.

    python tools/xero/xero_check.py

Made-up sessions read (1 shot to 1400, one with a shot deleted, damaged ones), and the protocol against a pretend Xero:
50 sessions listed and read, one refused, one damaged, the Xero switched off at any moment. The pretend Xero fails the check
when it is asked for anything but the list and a session. Visual Studio's C compiler, CMake and Ninja, as tools/sim. Python
from the venv at the repo root.
"""
import pathlib
import subprocess
import sys

HERE = pathlib.Path(__file__).resolve().parent
REPO = HERE.parents[1]
sys.path.insert(0, str(REPO / "tools" / "sim"))
from sim import CMAKE, NINJA, VCVARS                                             # noqa: E402

BUILD = REPO / "build_xero"
EXE = BUILD / "xero_check.exe"


def build():
    ninja = next(NINJA.glob("*/ninja.exe"), None) if NINJA.exists() else None
    args = [f'"{CMAKE}"', "-S", f'"{HERE}"', "-B", f'"{BUILD}"', "-G", "Ninja", "-DCMAKE_BUILD_TYPE=RelWithDebInfo",
            "-DCMAKE_C_COMPILER=cl", '-DCMAKE_C_FLAGS="/fsanitize=address"']
    if ninja:
        args.append(f'-DCMAKE_MAKE_PROGRAM="{ninja}"')
    script = f'call "{VCVARS}" >nul && {" ".join(args)} >nul && "{CMAKE}" --build "{BUILD}"'
    built = subprocess.run(script, shell=True, capture_output=True, text=True)
    print("\n".join(line for line in built.stdout.splitlines() if "warning" in line or "error" in line))
    if built.returncode:
        sys.exit("xero_check: the build failed\n" + built.stdout[-3000:] + built.stderr[-1500:])


if __name__ == "__main__":
    build()
    r = subprocess.run(f'call "{VCVARS}" >nul && "{EXE}"', shell=True, capture_output=True)
    print(r.stdout.decode(errors="replace") + r.stderr.decode(errors="replace")[:3000])
    sys.exit(1 if r.returncode else 0)
