"""Builds compass_check and holds the station's compass (ADR-038) to the simulation it was planned on, on this PC.

    python tools/compass/compass_check.py

The station's own code: its fit and its bearings against compass_sim.py's, the same readings given to both; then the
calibration's routine, the GNSS module's receiver and barometer (ADR-039), the module there, missing, half there and pulled out, and the wind's rule. Visual Studio's C
compiler, CMake and Ninja, as tools/sim. Python from the venv at the repo root.
"""
import pathlib
import subprocess
import sys

import numpy as np

HERE = pathlib.Path(__file__).resolve().parent
REPO = HERE.parents[1]
sys.path.insert(0, str(REPO / "tools" / "sim"))
sys.path.insert(0, str(REPO / "docs/developments_plans/ADR-038-station_compass"))
from sim import CMAKE, NINJA, VCVARS                                             # noqa: E402
import compass_sim as cs                                                         # noqa: E402

BUILD = REPO / "build_compass"
EXE = BUILD / "compass_check.exe"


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
        sys.exit("compass_check: the build failed\n" + built.stdout[-3000:] + built.stderr[-1500:])


def run(what, rows=None):
    text = "" if rows is None else "\n".join(" ".join(f"{x:.6f}" for x in r) for r in rows) + "\n"
    r = subprocess.run(f'call "{VCVARS}" >nul && "{EXE}" {what}', shell=True, input=text.encode(), capture_output=True)
    return r.returncode, r.stdout.decode(errors="replace"), r.stderr.decode(errors="replace")[:3000]


def fits(n=40):
    """The same readings fitted by both: the calibrations, and the headings that come of the station's."""
    apart, sims, ours = 0, [], []
    for i in range(n):
        place = ("Auckland", "Christchurch", "Kaitaia", "Invercargill")[i % 4]
        m = cs.measured(cs.three_turns(), cs.world_field(place), cs.soft_iron(), cs.OFFSET, cs.NOISE)
        want = cs.fit_ellipsoid(m)
        w = [float(x) for x in run("fit", m)[1].split()]
        o, s = np.array(w[:3]), w[3:9]
        shape = np.array([[s[0], s[3], s[4]], [s[3], s[1], s[5]], [s[4], s[5], s[2]]])
        apart = max(apart, np.abs(o - want[0]).max(), np.abs((shape - want[1]) * 50).max(), abs(w[10] - cs.spread(m, want)[0]))
        sims.append(cs.errors(want, place))
        ours.append(cs.errors((o, shape), place))
    a, b = (np.sqrt((np.concatenate(e) ** 2).mean()) for e in (sims, ours))
    ok = apart < 0.05 and abs(a - b) < 0.02
    print(f"{'ok  ' if ok else 'FAIL'} the fit: {n} calibrations, at most {apart:.3f} uT from the simulation's; "
          f"headings {b:.2f} degrees RMS, the simulation's {a:.2f}")
    return not ok


def bearings():
    b = cs.world_field("Auckland")
    rows, want = [], []
    for h, i, r in cs.LOOKS:
        at = cs.upright(h, i, r)
        rows.append(np.concatenate([at.T @ b, at.T @ [0, 0, 1.0]]))
        want.append(h)
    got = np.array([float(x) for x in run("bearing", rows)[1].split()])
    worst = np.abs(cs.apart(got, np.array(want, float))).max()
    print(f"{'ok  ' if worst < 0.01 else 'FAIL'} the bearing: {len(want)} ways held, at most {worst:.4f} degrees off")
    return worst >= 0.01


if __name__ == "__main__":
    build()
    failed = [fits(), bearings()]
    code, out, err = run("rules")
    print(out + err)
    sys.exit(1 if any(failed) or code else 0)
