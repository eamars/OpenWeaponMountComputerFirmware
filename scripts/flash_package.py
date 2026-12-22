"""A device's files for a first flash over USB, in one zip: what its build's flash_args names, and flash_args with the
names they have in the zip.

    python scripts/flash_package.py devices/timer/build out.zip [--with devices/timer/main/skins/README.md skins/README.md]
    python scripts/flash_package.py devices/station/build out.zip --beside devices/station/loader/build loader

Unzipped, in its folder: `esptool --chip esp32s3 write-flash @flash_args` (with -p <port>)."""
import argparse
import sys
import zipfile
from pathlib import Path


def parts(build, folder=""):
    """flash_args' options, and each (address, file, name in the zip) after them."""
    options, *lines = (build / "flash_args").read_text(encoding="utf-8").split("\n")
    files = []
    for line in filter(None, lines):
        address, path = line.split(maxsplit=1)
        name = path if not path.startswith(("..", "/")) and ":" not in path else "/".join(Path(path).parts[-2:])
        files.append((address, build / path, folder + name))
    return options, files


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("build", type=Path, help="the device's build folder")
    ap.add_argument("out", type=Path)
    ap.add_argument("--beside", nargs=2, action="append", default=[], metavar=("BUILD", "FOLDER"),
                    help="another project's build in the same flash (the station's loader), in a folder of the zip; its "
                         "bootloader is left out, the device's own starts both")
    ap.add_argument("--with", dest="extra", nargs=2, action="append", default=[], metavar=("FILE", "NAME"),
                    help="one more file, and its name in the zip")
    args = ap.parse_args()
    options, files = parts(args.build)
    for build, folder in args.beside:
        files += [f for f in parts(Path(build), folder + "/")[1] if "/bootloader/" not in f[2]]
    end = 0
    for address, path, name in sorted(files, key=lambda f: int(f[0], 16)):
        if int(address, 16) < end:
            sys.exit(f"{name} at {address} lies on the file before it")
        end = int(address, 16) + path.stat().st_size
    out = [options] + [f"{address} {name}" for address, _, name in files]
    with zipfile.ZipFile(args.out, "w", zipfile.ZIP_DEFLATED) as z:
        for _, path, name in files:
            z.write(path, name)
        z.writestr("flash_args", "\n".join(out) + "\n")
        for file, name in args.extra:
            z.write(file, name)
    print(f"{args.out}: {args.out.stat().st_size} bytes\n" + "\n".join(out))


if __name__ == "__main__":
    main()
