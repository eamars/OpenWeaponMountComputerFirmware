"""One file for the station's first flash over USB (ADR-035): its bootloader, partition table, slot table and firmware,
the loader for the flash's end, and flash_args with every address:

    esptool --chip esp32p4 write-flash @flash_args      in the unpacked folder

    python scripts/station_flash_zip.py OUT.zip         from devices/station/build and devices/station/loader/build
"""
import pathlib
import sys
import zipfile

STATION = pathlib.Path(__file__).resolve().parents[1] / "devices" / "station"


def parts(build):
    """flash_args' options, and each (address, file) after them."""
    lines = (build / "flash_args").read_text(encoding="utf-8").split("\n")
    return lines[0].strip(), [line.split() for line in lines[1:] if line.strip()]


def main():
    station, loader = STATION / "build", STATION / "loader" / "build"
    options, own = parts(station)
    files = [(at, station / f, f) for at, f in own]
    # the loader's own bootloader is never written: the station's starts both
    files += [(at, loader / f, f"loader/{f}") for at, f in parts(loader)[1] if not f.startswith("bootloader/")]
    end = 0
    for at, path, name in sorted(files, key=lambda f: int(f[0], 16)):
        if int(at, 16) < end:
            sys.exit(f"{name} at {at} lies on the file before it")
        end = int(at, 16) + path.stat().st_size
    with zipfile.ZipFile(sys.argv[1], "w", zipfile.ZIP_DEFLATED) as z:
        for _, path, name in files:
            z.write(path, name)
        z.writestr("flash_args", "\n".join([options] + [f"{at} {name}" for at, _, name in files]) + "\n")
    for at, _, name in files:
        print(at, name)


if __name__ == "__main__":
    main()
