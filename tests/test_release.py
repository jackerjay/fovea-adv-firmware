"""Rehearse release creation using disposable keys and synthetic application bytes."""
import hashlib
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from firmware import channel, release


def keypair(path):
    subprocess.run(["openssl", "ecparam", "-name", "prime256v1", "-genkey", "-noout", "-out", path],
                   capture_output=True, check=True)
    return release.public_key(path)


class Releases(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.work = Path(temp.name)
        self.repo = self.work / "repo"
        self.key = self.work / "test.pem"
        self.public = keypair(self.key)
        self.note = self.work / "note"
        self.note.write_text("Device notes\n")
        self.package = self.build(20)

    def build(self, build, extra=b""):
        version = f"0.5.{build}"
        blob = bytearray(512)
        blob[0], blob[12], blob[23] = 0xe9, 9, 1
        blob.extend(bytes([1,16,1,4,0,5,build,0]) + build.to_bytes(4,"little") + self.public + extra)
        blob.extend(hashlib.sha256(blob).digest())
        (self.work/"DotADV.ino.bin").write_bytes(blob)
        (self.work/"DotADV").mkdir(exist_ok=True)
        (self.work/"DotADV/Version.hpp").write_text(
            f'constexpr char firmwareVersion[]="{version}";\nconstexpr uint32_t firmwareBuild={build};\n')
        with patch.object(release, "ROOT", self.work), patch.object(release, "LAYOUT", {}):
            release.package(self.work, self.work, self.key)
        return self.work/"firmware"/f"{version}-{build}"/f"Fovea-ADV-{version}.fadv"

    def test_public_ci_header(self):
        der = self.work / "key.der"
        der.write_bytes(self.public)
        target = self.work / "headers"
        release.header(target, None, der)
        self.assertEqual((target / "release.der").read_bytes(), self.public)
        self.assertIn("#define FOVEA_OTA_KEY", (target / "ReleasePublic.hpp").read_text())
        with self.assertRaises(ValueError):
            release.header(target, self.key, self.work / "test.pem")
        der.write_bytes(keypair(self.work / "other.pem"))
        with self.assertRaises(ValueError):
            release.header(target, self.key, der)
        release.header(target, None)
        self.assertNotIn("FOVEA_OTA_KEY", (target / "ReleasePublic.hpp").read_text())

    def stage(self, file=None, name="preview"):
        return channel.stage(self.repo, name, file or self.package, self.note, self.key, self.public)

    def check(self):
        return channel.check(self.repo, "preview", self.public)

    def test_publish_idempotent_no_private_material_and_promote(self):
        old = self.package.read_bytes()
        self.assertEqual(self.build(20).read_bytes(), old)
        record = self.stage()
        head = (self.repo/"preview.json").read_bytes()
        self.assertEqual(self.stage(), record)
        self.assertEqual((self.repo/"preview.json").read_bytes(), head)
        self.assertEqual(self.check(), record)
        self.stage(name="tested")
        self.assertEqual(channel.check(self.repo, "tested", self.public)["build"], 20)
        names = sorted(p.name for p in self.repo.rglob("*") if p.is_file())
        self.assertEqual(names, sorted(["preview.json", "tested.json", channel.NOTES, channel.FONT,
                                       self.package.name, self.package.stem+".zip"]))
        page = channel.index(self.repo, self.public)
        self.assertIn("[Release](tested.json)", page.read_text())
        self.assertIn("[Preview](preview.json)", page.read_text())
        page.write_text("Custom README")
        with self.assertRaises(ValueError):
            channel.index(self.repo, self.public)
        self.assertEqual(page.read_text(), "Custom README")

    def test_immutable_same_build_and_rollback(self):
        original = self.stage()
        with self.assertRaises(ValueError):
            self.build(20, b"different firmware")
        with self.assertRaises(ValueError):
            self.stage(self.build(19))
        self.assertEqual(self.check(), original)
        self.assertEqual(self.stage(self.build(21))["build"], 21)
        self.assertTrue((self.repo/channel.paths(original)[0]/self.package.name).exists())

    def test_interrupted_channel_write_keeps_old_head(self):
        original = self.stage()
        other = self.build(21)
        with patch.object(channel, "atomic_write", side_effect=OSError("interrupted")):
            with self.assertRaises(OSError):
                self.stage(other)
        self.assertEqual(self.check(), original)
        self.assertEqual(self.stage(other)["build"], 21)

    def test_manifest_wrong_channel_key_and_damaged_files(self):
        record = self.stage()
        head = self.repo/"preview.json"
        data = json.loads(head.read_bytes())
        with self.assertRaises(ValueError):
            channel.check(self.repo, "preview", keypair(self.work/"other.pem"))
        (self.repo/"tested.json").write_bytes(head.read_bytes())
        with self.assertRaises(ValueError):
            channel.check(self.repo, "tested", self.public)
        folder = self.repo/channel.paths(record)[0]
        for item in folder.iterdir():
            with self.subTest(filename=item.name):
                saved = item.read_bytes()
                item.write_bytes(saved[:-1]+bytes([saved[-1]^1]))
                with self.assertRaises(ValueError):
                    self.check()
                item.write_bytes(saved)
        data["signed"]["build"] += 1
        head.write_bytes(channel.canonical(data)+b"\n")
        with self.assertRaises(ValueError):
            self.check()

    def test_reject_untrusted_source_before_publishing(self):
        with self.assertRaises(ValueError):
            self.stage(self.package.parent/"application.bin")
        with self.assertRaises(ValueError):
            channel.stage(self.repo, "tested", self.package, self.note, self.key, keypair(self.work/"other.pem"))
        raw = bytearray(self.package.read_bytes())
        for i in (0, 48, 60, 127, 180, -1):
            damaged = bytearray(raw)
            damaged[i] ^= 1
            self.package.write_bytes(damaged)
            with self.assertRaises(ValueError):
                self.stage()
        self.assertFalse(self.repo.exists())
