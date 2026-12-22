"""A device's files for a first flash over USB, in one zip: what its build's flash_args names, and flash_args with the
names they have in the zip.

    python scripts/flash_package.py devices/timer/build out.zip [--with devices/timer/main/skins/README.md skins/README.md]

Unzipped, in its folder: `esptool --chip esp32s3 write-flash @flash_args` (with -p <port>)."""
import argparse
import zipfile
from pathlib import Path


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("build", type=Path, help="the device's build folder")
    ap.add_argument("out", type=Path)
    ap.add_argument("--with", dest="extra", nargs=2, action="append", default=[], metavar=("FILE", "NAME"),
                    help="one more file, and its name in the zip")
    args = ap.parse_args()
    options, *lines = (args.build / "flash_args").read_text(encoding="utf-8").split("\n")
    out = [options]
    with zipfile.ZipFile(args.out, "w", zipfile.ZIP_DEFLATED) as z:
        for line in filter(None, lines):
            address, path = line.split(maxsplit=1)
            name = path if not path.startswith(("..", "/")) and ":" not in path else "/".join(Path(path).parts[-2:])
            z.write(args.build / path, name)
            out.append(f"{address} {name}")
        z.writestr("flash_args", "\n".join(out) + "\n")
        for file, name in args.extra:
            z.write(file, name)
    print(f"{args.out}: {args.out.stat().st_size} bytes\n" + "\n".join(out))


if __name__ == "__main__":
    main()
