"""Tests for installer_manifest.py: python3 -m unittest discover -s scripts -p 'test_installer_manifest.py'"""

import contextlib
import hashlib
import io
import json
import struct
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import installer_manifest as im  # noqa: E402

NAMES = im.check_images.NAMES
HEADER = """#pragma once
#define FIRMWARE_MAJOR 1
#define FIRMWARE_MINOR 12
#define FIRMWARE_PATCH 3
"""


def bootloader(size):
    return struct.pack("<II", 0x20007700, 0x080000C1).ljust(0x100, b"\0") + NAMES[size].encode() + b"\0"


def app(size, version=(1, 12, 3), stamp=b"PMTS"):
    desc = b"PWAppDsc" + bytes([1, 1, 0, 0]) + bytes(version) + bytes(1) + struct.pack("<I8x", 0xABCD) + stamp
    desc += NAMES[size].encode().ljust(48, b"\0")
    return (struct.pack("<II", 0x20007700, 0x080080C1).ljust(0xC0, b"\0") + desc).ljust(1024, b"\xff")


def builds():
    return {size: (bootloader(size), app(size)) for size in NAMES}


class VersionTest(unittest.TestCase):
    def test_reads_the_version(self):
        self.assertEqual(im.firmware_version(HEADER), "1.12.3")

    def test_the_repo_header_has_a_version(self):
        self.assertRegex(im.firmware_version((im.ROOT / "src" / "version.h").read_text()), r"^\d+\.\d+\.\d+$")

    def test_missing_part(self):
        with self.assertRaisesRegex(ValueError, "FIRMWARE_PATCH"):
            im.firmware_version(HEADER.replace("FIRMWARE_PATCH", "X"))


class PackageTest(unittest.TestCase):
    def refuses(self, message, size="mini18", tag="v1.12.3", **change):
        b = builds()
        b[size] = (change.get("boot", b[size][0]), change.get("app", b[size][1]))
        with self.assertRaisesRegex(ValueError, message):
            im.package(b, "1.12.3", tag, "")

    def test_every_size_is_listed_with_its_own_images(self):
        manifest, files = im.package(builds(), "1.12.3", "v1.12.3", "https://example.invalid/r")
        self.assertEqual({k: manifest[k] for k in ("version", "tag", "release_url")},
                         {"version": "1.12.3", "tag": "v1.12.3", "release_url": "https://example.invalid/r"})
        self.assertEqual(list(manifest["images"]), ["micro6", "mini12", "mini18", "mini24"])
        self.assertEqual(len(files), 8)
        for size, entry in manifest["images"].items():
            self.assertEqual(entry["file"], f"1.12.3/maestrocan-{size}-1.12.3-full.bin")
            self.assertEqual(entry["app"]["file"], f"1.12.3/maestrocan-{size}-1.12.3-app.bin")
            for e in (entry, entry["app"]):
                data = files[e["file"]]
                self.assertEqual((e["size"], e["sha256"]), (len(data), hashlib.sha256(data).hexdigest()))
            self.assertEqual(files[entry["app"]["file"]], app(size))
            self.assertEqual(files[entry["file"]][0x8000:], app(size))

    def test_tag_must_match(self):
        self.refuses("expected v1.12.3", tag="v1.12.4")

    def test_an_image_for_another_maestro_is_refused(self):
        self.refuses("mini18: built for .*mini24", app=app("mini24"))
        self.refuses("^mini18: ", boot=bootloader("mini24"))

    def test_an_old_or_unstamped_build_is_refused(self):
        self.refuses("version 1.12.2, not 1.12.3", app=app("mini18", (1, 12, 2)))
        self.refuses("mini18: application isn't stamped", app=app("mini18", stamp=bytes(4)))

    def test_all_four_are_needed(self):
        b = builds()
        del b["micro6"]
        with self.assertRaisesRegex(ValueError, "need a build for each"):
            im.package(b, "1.12.3", "v1.12.3", "")


class MainTest(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.tmp = Path(tmp.name)
        self.out = self.tmp / "site"
        (self.tmp / "version.h").write_text(HEADER)
        for size, images in builds().items():
            for env, data in zip((f"boot-{size}", size), images):
                (self.tmp / env).mkdir()
                (self.tmp / env / "firmware.bin").write_bytes(data)

    def run_main(self, *args):
        with contextlib.redirect_stdout(io.StringIO()), contextlib.redirect_stderr(io.StringIO()):
            return im.main(["--out", str(self.out), *map(str, args)])

    def package(self, tag="v1.12.3"):
        return self.run_main("--build", self.tmp, "--version-header", self.tmp / "version.h", "--tag", tag)

    def test_writes_manifest_and_images(self):
        self.assertEqual(self.package(), 0)
        for entry in json.loads((self.out / "manifest.json").read_text())["images"].values():
            for e in (entry, entry["app"]):
                self.assertEqual(hashlib.sha256((self.out / e["file"]).read_bytes()).hexdigest(), e["sha256"])

    def test_none(self):
        self.assertEqual(self.run_main("--none"), 0)
        self.assertEqual(json.loads((self.out / "manifest.json").read_text()), {"version": None})

    def test_a_bad_tag_or_missing_build_fails_and_writes_nothing(self):
        self.assertEqual(self.package("v9.9.9"), 1)
        (self.tmp / "mini24" / "firmware.bin").unlink()
        self.assertEqual(self.package(), 1)
        self.assertFalse(self.out.exists())

    def test_needs_inputs(self):
        with self.assertRaises(SystemExit):
            self.run_main("--tag", "v1.12.3")


if __name__ == "__main__":
    unittest.main()
