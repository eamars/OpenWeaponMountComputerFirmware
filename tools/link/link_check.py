"""Builds link_check and holds the link's shared part (components/owmc_link) to link.md's own examples, on this PC.

    python tools/link/link_check.py

Every message in link.md is given to it, so the document and the code can't part. Visual Studio's C compiler, CMake and
Ninja, as tools/sim. Python from the venv at the repo root.
"""
import json
import pathlib
import re
import subprocess
import sys

HERE = pathlib.Path(__file__).resolve().parent
REPO = HERE.parents[1]
sys.path.insert(0, str(REPO / "tools" / "sim"))
from sim import CMAKE, NINJA, VCVARS                                             # noqa: E402

DOC = REPO / "docs/developments_plans/ADR-035-planning_station/link.md"
BUILD = REPO / "build_link"


def examples():
    """Each whole message in link.md: in its table and its sentences, in its blocks (one over several lines joined), in its
    conversations."""
    text = DOC.read_text(encoding="utf-8")
    found, decoder = [], json.JSONDecoder()
    for m in re.finditer(r'\{"(?:hello|want|tell|ask|ok|no)"', text):
        try:
            value, _ = decoder.raw_decode(text[m.start():])
        except json.JSONDecodeError:
            continue                    # one written short, with "..."
        found.append(json.dumps(value, ensure_ascii=False, separators=(",", ":")))
    return found


def main():
    ninja = next(NINJA.glob("*/ninja.exe"), None) if NINJA.exists() else None
    args = [f'"{CMAKE}"', "-S", f'"{HERE}"', "-B", f'"{BUILD}"', "-G", "Ninja", "-DCMAKE_BUILD_TYPE=RelWithDebInfo",
            "-DCMAKE_C_COMPILER=cl", '-DCMAKE_C_FLAGS="/fsanitize=address"']
    if ninja:
        args.append(f'-DCMAKE_MAKE_PROGRAM="{ninja}"')
    exe = BUILD / "link_check.exe"
    script = f'call "{VCVARS}" >nul && {" ".join(args)} >nul && "{CMAKE}" --build "{BUILD}"'
    built = subprocess.run(script, shell=True, capture_output=True, text=True)
    warned = [line for line in built.stdout.splitlines() if "warning" in line or "error" in line]
    print("\n".join(warned))
    if built.returncode:
        sys.exit("link_check: the build failed\n" + built.stdout[-3000:] + built.stderr[-1500:])
    lines = "\n".join(examples()) + "\n"
    run = subprocess.run(f'call "{VCVARS}" >nul && "{exe}"', shell=True, input=lines.encode(), capture_output=True)
    print(run.stdout.decode(errors="replace") + run.stderr.decode(errors="replace")[:3000])
    sys.exit(run.returncode)


if __name__ == "__main__":
    main()
