#!/usr/bin/env python3
"""Packages a firmware build for the web installer (installer/).

For each Maestro size, writes <out>/<version>/maestrocan-<size>-<version>-full.bin
(the CAN bootloader and the application merged: what the installer writes from
0x08000000) and ...-app.bin (the stamped application alone: what Amidala sends
for an update over CAN), and <out>/manifest.json listing them. The page reads
the manifest, downloads the chosen size's full image, and checks its size and
SHA-256 before writing it. With --none it writes a manifest with no firmware,
and the page says nothing has been released yet.

The images come from a PlatformIO build folder. Each must carry its own
Maestro's node name and the version in src/version.h, and the release tag must
be v<version>, so the page never offers an image that isn't what it says.
"""

import argparse
import hashlib
import json
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "scripts" / "firmware"))
import check_images  # noqa: E402
import merge_image  # noqa: E402


def firmware_version(version_header: str) -> str:
    parts = []
    for name in ("MAJOR", "MINOR", "PATCH"):
        m = re.search(rf"^#define\s+FIRMWARE_{name}\s+(\d+)\b", version_header, re.M)
        if not m:
            raise ValueError(f"FIRMWARE_{name} not found in version.h")
        parts.append(m.group(1))
    return ".".join(parts)


def _entry(data: bytes, file: str) -> dict:
    return {"file": file, "size": len(data), "sha256": hashlib.sha256(data).hexdigest()}


def package(builds: dict, version: str, tag: str, release_url: str):
    """(manifest, {file: bytes}) for `builds`, {size: (bootloader, application)}."""
    if tag != f"v{version}":
        raise ValueError(f"release tag {tag} doesn't match firmware version {version} (expected v{version})")
    if set(builds) != set(check_images.NAMES):
        raise ValueError(f"need a build for each of {', '.join(check_images.NAMES)}")
    images, files = {}, {}
    for size, (boot, app) in builds.items():
        name = check_images.NAMES[size]
        found = check_images.problems(app, name, tuple(int(p) for p in version.split(".")))
        found += check_images.bootloader_problems(boot, name)
        if found:
            raise ValueError(f"{size}: {'; '.join(found)}")
        try:
            full = merge_image.merge(boot, app)
        except merge_image.MergeError as e:
            raise ValueError(f"{size}: {e}") from e
        base = f"{version}/maestrocan-{size}-{version}"
        files[f"{base}-full.bin"], files[f"{base}-app.bin"] = full, app
        images[size] = {**_entry(full, f"{base}-full.bin"), "app": _entry(app, f"{base}-app.bin")}
    return {"version": version, "tag": tag, "release_url": release_url, "images": images}, files


def main(argv=None) -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--out", required=True, type=Path, help="site folder for manifest.json and the images")
    ap.add_argument("--none", action="store_true", help="no release yet: write an empty manifest")
    ap.add_argument("--build", type=Path, help="the PlatformIO build folder, .pio/build")
    ap.add_argument("--version-header", type=Path, help="the release's src/version.h")
    ap.add_argument("--tag", help="the release tag, v<version>")
    ap.add_argument("--release-url", default="", help="the release's page")
    args = ap.parse_args(argv)

    files = {}
    if args.none:
        manifest = {"version": None}
    else:
        if not (args.build and args.version_header and args.tag):
            ap.error("--build, --version-header and --tag are required without --none")
        try:
            builds = {size: tuple((args.build / env / "firmware.bin").read_bytes() for env in (f"boot-{size}", size))
                      for size in check_images.NAMES}
            manifest, files = package(builds, firmware_version(args.version_header.read_text()), args.tag, args.release_url)
        except (OSError, ValueError) as e:
            print(f"error: {e}", file=sys.stderr)
            return 1
    args.out.mkdir(parents=True, exist_ok=True)
    for file, data in files.items():
        (args.out / file).parent.mkdir(exist_ok=True)
        (args.out / file).write_bytes(data)
    (args.out / "manifest.json").write_text(json.dumps(manifest, indent=2) + "\n")
    print(json.dumps(manifest, indent=2))
    return 0


if __name__ == "__main__":
    sys.exit(main())
