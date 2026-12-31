#!/usr/bin/env python3
"""check_images.py: check that each firmware build is labelled for its Maestro.

Updates over CAN match an image on the node name in its app descriptor, so a
build with the wrong one could go onto the wrong board. This reads the
descriptor out of every built image and checks the node name, the version
(src/version.h) and the size.

    python3 scripts/firmware/check_images.py          # after `pio run`
"""

import os
import re
import struct
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))

# PlatformIO environment: node name. Written out here, not read from the
# source, so a mistake there is caught.
NAMES = {
    "micro6": "com.punderworks.maestrocan.micro6",
    "mini12": "com.punderworks.maestrocan.mini12",
    "mini18": "com.punderworks.maestrocan.mini18",
    "mini24": "com.punderworks.maestrocan.mini24",
}
MAGIC = b"PWAppDsc"
OFFSET = 0xC0  # kAppDescriptorOffset, src/core/memory_map.h
MAX_SIZE = 0x1F000  # kAppMaxSize, src/core/memory_map.h
LAYOUT = struct.Struct("<8s8BI12x48s")


def problems(image, name, version):
    """What's wrong with an image that should be `name` at `version`, as a list."""
    found = []
    if len(image) > MAX_SIZE:
        found.append("%d bytes, over the %d that fit" % (len(image), MAX_SIZE))
    if image.count(MAGIC) != 1:
        found.append("%d app descriptors, not 1" % image.count(MAGIC))
    if image[OFFSET:OFFSET + 8] != MAGIC or len(image) < OFFSET + LAYOUT.size:
        return found + ["no app descriptor at 0x%X" % OFFSET]
    fields = LAYOUT.unpack_from(image, OFFSET)
    board = fields[10].split(b"\0")[0].decode("ascii", "replace")
    if board != name:
        found.append("built for %s, not %s" % (board, name))
    if fields[5:8] != tuple(version):
        found.append("version %d.%d.%d, not %d.%d.%d" % (fields[5:8] + tuple(version)))
    return found


def read_version(text):
    return tuple(int(re.search(r"#define FIRMWARE_%s (\d+)" % part, text).group(1))
                 for part in ("MAJOR", "MINOR", "PATCH"))


def main():
    with open(os.path.join(ROOT, "src", "version.h")) as f:
        version = read_version(f.read())
    bad = False
    for env, name in NAMES.items():
        path = os.path.join(ROOT, ".pio", "build", env, "firmware.bin")
        try:
            with open(path, "rb") as f:
                image = f.read()
        except OSError as e:
            found, image = [str(e)], b""
        else:
            found = problems(image, name, version)
        bad = bad or bool(found)
        print("%s: %s" % (env, "; ".join(found) or "ok, %s, %d bytes" % (name, len(image))))
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
