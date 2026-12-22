"""The radio's identity, from its code alone: two builds of the same sources have the same one, whenever and wherever
they were built, so the station puts a radio on its C6 only when the radio changed.

    python radio_id.py RADIO.bin OUT.c
"""
import hashlib
import pathlib
import sys

HEADERS = 24 + 8        # the image's and its first segment's; the app's description follows them
DESCRIPTION = 256       # its version, build time and ELF hash (esp_app_desc_t)
HASH = 32               # the image's own, at its end


def main():
    image = bytearray(pathlib.Path(sys.argv[1]).read_bytes())
    if image[0] != 0xE9 or image[HEADERS:HEADERS + 4] != bytes.fromhex("3254cdab"):
        sys.exit(f"{sys.argv[1]} is not an application's image")
    image[HEADERS:HEADERS + DESCRIPTION] = bytes(DESCRIPTION)
    image = image[:-HASH - 1]                       # and the checksum before it
    name = hashlib.sha256(image).hexdigest()[:16]
    pathlib.Path(sys.argv[2]).write_text(f'#include "radio_image.h"\n\nconst char radio_id[17] = "{name}";\n',
                                         encoding="utf-8")
    print(f"the radio's identity: {name}")


if __name__ == "__main__":
    main()
