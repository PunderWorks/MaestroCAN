"""Tests for check_images.py."""

import os
import struct
import sys
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import check_images  # noqa: E402

NAME = "com.punderworks.maestrocan.mini12"


def image(name=NAME, version=(1, 2, 3), offset=0xC0, size=4096):
    desc = b"PWAppDsc" + bytes([1, 1, 0, 0]) + bytes(version) + bytes(1) + struct.pack("<I12x", 0xABCD)
    desc += name.encode().ljust(48, b"\0")
    assert len(desc) == 80
    return (bytes(offset) + desc).ljust(size, b"\xff")


class CheckImagesTest(unittest.TestCase):
    def check(self, data):
        return check_images.problems(data, NAME, (1, 2, 3))

    def test_good_image(self):
        self.assertEqual(self.check(image()), [])

    def test_wrong_maestro(self):
        self.assertEqual(self.check(image("com.punderworks.maestrocan.mini24")),
                         ["built for com.punderworks.maestrocan.mini24, not " + NAME])

    def test_wrong_version(self):
        self.assertEqual(self.check(image(version=(1, 2, 4))), ["version 1.2.4, not 1.2.3"])

    def test_descriptor_missing_or_elsewhere(self):
        self.assertIn("no app descriptor at 0xC0", self.check(bytes(4096)))
        self.assertEqual(self.check(image(offset=0x200)), ["no app descriptor at 0xC0"])
        self.assertIn("no app descriptor at 0xC0", self.check(image()[:0xD0]))

    def test_two_descriptors(self):
        self.assertEqual(self.check(image() + image()), ["2 app descriptors, not 1"])

    def test_too_big(self):
        self.assertEqual(len(self.check(image(size=0x17001))), 1)

    def test_bootloader(self):
        good = b"\0" * 100 + NAME.encode() + b"\0"
        self.assertEqual(check_images.bootloader_problems(good, NAME), [])
        self.assertEqual(len(check_images.bootloader_problems(good, NAME[:-2] + "24")), 1)
        self.assertEqual(len(check_images.bootloader_problems(bytes(100), NAME)), 1)
        self.assertEqual(check_images.bootloader_problems(good + b"PWAppDsc", NAME), ["has an app descriptor"])
        self.assertEqual(len(check_images.bootloader_problems(good.ljust(0x8001, b"x"), NAME)), 1)

    def test_every_build_has_its_own_name(self):
        self.assertEqual(len(set(check_images.NAMES.values())), 4)

    def test_reads_the_version(self):
        text = "#define FIRMWARE_MAJOR 1\n#define FIRMWARE_MINOR 20\n#define FIRMWARE_PATCH 3\n"
        self.assertEqual(check_images.read_version(text), (1, 20, 3))


if __name__ == "__main__":
    unittest.main()
