"""Render the user manual's boards into docs/user_manual/build (not tracked): each board's HTML page and its PNG.

    python docs/user_manual/tools/build.py [board ...] [--canvas DIR]

    board      a board's file name, e.g. 3.4_dope_card (default: every board)
    --canvas   also write each board as a .dc.html for the design canvas into DIR, with sizes.json (their heights)

Every screen is drawn in HTML (screens.py), so a board is one page with no images. The rendered boards are not kept
in the repo: render them when you need them, so they always match these scripts. The PNG is taken with headless
Chrome: set OWMC_CHROME to its path if it is not found. Python from the venv at the repo root (it needs pillow)."""
import argparse
import importlib
import json
import os
import pathlib
import shutil
import subprocess
import sys

from PIL import Image

import boards
import layout
import parts

HERE = pathlib.Path(__file__).parent
OUT = HERE.parent / "build"     # ignored by the repo's .gitignore
COMPASS = ["compass10", "compass11", "compass12", "compass13"]
# The canvas's file for each board, in the manual's order (00 is the design rules, outside the manual). The canvas
# keeps these names, so keep them
CANVAS_NAMES = {"00_buttons": "Buttons", "0.1_at_a_glance": "Glance", "1.1_setting_up": "Setup",
                "2.1_compass": "Main", "2.2_compass_start": "Start", "2.3_compass_moves": "Moves",
                "2.4_compass_end": "End", "2.5_on_the_rifle": "Rifle", "3.1_level": "Level",
                "3.2_foregrounds": "Foregrounds", "3.3_kestrel_stream": "Stream", "3.4_dope_card": "Dope",
                "3.5_timer": "Timer", "3.6_settings": "Settings", "4.1_when_something_goes_wrong": "Trouble",
                "5.1_updating": "Updating", "6.1_developers": "Developers"}
BACKGROUND = (22, 22, 24)       # the board's background, #161618: where it ends is the board's height


def all_boards():
    guide = importlib.import_module("guide00")
    out = [(guide.FILE, guide.TITLE, guide.INNER)]
    out += [(b["file"], b["title"], b["inner"]) for b in boards.BOARDS]
    for name in COMPASS:
        mod = importlib.import_module(name)
        out.append((mod.FILE, mod.TITLE, mod.INNER))
    order = list(CANVAS_NAMES)
    return sorted(out, key=lambda b: order.index(b[0]))


def find_chrome():
    candidates = [os.environ.get("OWMC_CHROME"),
                  r"C:\Program Files\Google\Chrome\Application\chrome.exe",
                  r"C:\Program Files (x86)\Google\Chrome\Application\chrome.exe",
                  "/Applications/Google Chrome.app/Contents/MacOS/Google Chrome",
                  shutil.which("google-chrome"), shutil.which("chromium"), shutil.which("chromium-browser")]
    for c in candidates:
        if c and pathlib.Path(c).exists():
            return c
    sys.exit("Chrome not found: set OWMC_CHROME to its path")


def page_html(title, root):
    return ("<!doctype html>\n<html lang=\"en\">\n<head>\n<meta charset=\"utf-8\">\n"
            f"<title>{title}</title>\n{parts.FONTS}\n<style>\n{layout.CSS}\n</style>\n</head>\n<body>\n"
            f"{root}\n</body>\n</html>\n")


def canvas_html(title, root, height):
    props = json.dumps({"$preview": {"width": 1360, "height": height}})
    return ("<!doctype html>\n<html lang=\"en\">\n<head>\n<meta charset=\"utf-8\">\n"
            f"<title>{title}</title>\n<script src=\"./support.js\"></script>\n</head>\n<body>\n<x-dc>\n<helmet>\n"
            f"{parts.FONTS}\n<style>\n{layout.CSS}\n</style>\n</helmet>\n{root}\n</x-dc>\n"
            f"<script type=\"text/x-dc\" data-dc-script data-props='{props}'>\n"
            "class Component extends DCLogic {\n  renderVals() {\n    return {};\n  }\n}\n</script>\n</body>\n</html>\n")


def shoot(chrome, html_path, png_path, height, width=1360):
    subprocess.run([chrome, "--headless=new", "--disable-gpu", "--hide-scrollbars", "--virtual-time-budget=8000",
                    "--allow-file-access-from-files", f"--screenshot={png_path}", f"--window-size={width},{height}",
                    html_path.resolve().as_uri()], check=True, capture_output=True)


def measure(png_path):
    img = Image.open(png_path).convert("RGB")
    for y in range(img.height - 1, -1, -1):
        if img.getpixel((2, y)) == BACKGROUND:
            return y + 1
    raise RuntimeError(f"{png_path}: no board found")


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("boards", nargs="*", help="board file names (default: all)")
    ap.add_argument("--canvas", type=pathlib.Path, help="also write the canvas's .dc.html files here")
    args = ap.parse_args()

    chrome = find_chrome()
    known = all_boards()
    unknown = set(args.boards) - {f for f, _, _ in known}
    if unknown:
        sys.exit(f"no such board: {', '.join(sorted(unknown))}")
    OUT.mkdir(exist_ok=True)
    sizes = {}
    for file, title, inner in known:
        if args.boards and file not in args.boards:
            continue
        html = OUT / f"{file}.html"
        png = OUT / f"{file}.png"
        # First at a tall window to find the board's height, then again at that height
        html.write_text(page_html(title, parts.page(title, "auto", inner)), encoding="utf-8")
        shoot(chrome, html, png, 4200)
        height = measure(png)
        root = parts.page(title, f"{height}px", inner)
        html.write_text(page_html(title, root), encoding="utf-8")
        shoot(chrome, html, png, height)
        if args.canvas:
            args.canvas.mkdir(parents=True, exist_ok=True)
            (args.canvas / f"{CANVAS_NAMES[file]}.dc.html").write_text(canvas_html(title, root, height),
                                                                         encoding="utf-8")
        sizes[file] = height
        print(file, height)
    if args.canvas:
        (args.canvas / "sizes.json").write_text(json.dumps(sizes, indent=1))


if __name__ == "__main__":
    main()
