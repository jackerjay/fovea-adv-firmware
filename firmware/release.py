"""Package the Cardputer ADV application independently of the Mac source tree."""
import base64
import hashlib
import json
import os
from pathlib import Path
import re
import struct
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parent
ENVELOPE = struct.Struct("<8sII32s3Bx")
MAGIC = b"FADV8M01"  # Cardputer ADV / default_8MB / application package v1
SLOT = 0x330000
LAYOUT = {
    "DotADV.ino.bootloader.bin": "ac49562618058b86de5cb847ad0820731140d10ebb28753d3387a6849c90121b",
    "DotADV.ino.partitions.bin": "1d9cca96de0fe07ad7fc0648b9878ddecd9ce565e38b589ad20fea698ed4c80c",
    "boot_app0.bin": "f94c5d786a7a8fab06ac5d10e33bf37711a6697636dc037559ea19cc410a17f0",
}


def public_key(key):
    raw = subprocess.check_output(["openssl", "ec", "-in", key, "-pubout", "-outform", "DER"])
    if len(raw) != 91 or raw[:27] != bytes.fromhex("3059301306072a8648ce3d020106082a8648ce3d03010703420004"):
        raise ValueError("Expected a P-256 signing key")
    return raw


def sha(data):
    return hashlib.sha256(data).hexdigest()


def require(ok, message):
    if not ok:
        raise ValueError(message)


def verify(public, message, signature):
    require(len(public) == 91 and 8 <= len(signature) <= 72, "Invalid key or signature")
    with tempfile.TemporaryDirectory() as temp:
        key = Path(temp)/"trusted.pem"
        sig = Path(temp)/"signature.der"
        key.write_bytes(b"-----BEGIN PUBLIC KEY-----\n" + base64.encodebytes(public) +
                        b"-----END PUBLIC KEY-----\n")
        sig.write_bytes(signature)
        result = subprocess.run(["openssl", "dgst", "-sha256", "-verify", key, "-signature", sig],
                                input=message, capture_output=True)
        require(result.returncode == 0, "Signature rejected")


def inspect_packet(raw, public):
    require(384 < len(raw) <= SLOT+128, "Invalid package length")
    magic, build, size, digest, *parts = ENVELOPE.unpack_from(raw)
    end = 53 + raw[52]
    require(magic == MAGIC and build and raw[51] == 0 and 61 <= end <= 125
            and not any(raw[end:128]), "Invalid package header")
    verify(public, raw[:52], raw[53:end])
    app = raw[128:]
    info = bytes((1, 16, 1, 4, *parts, 0)) + build.to_bytes(4, "little")
    require(len(app) == size and hashlib.sha256(app).digest() == digest and app[0] == 0xe9
            and app[12:14] == b"\x09\0" and app[23] == 1
            and hashlib.sha256(app[:-32]).digest() == app[-32:]
            and public in app and info in app, "Image or updater mismatch")
    version = ".".join(map(str, parts))
    return dict(version=version, build=build, board="Cardputer-ADV", layout="default_8MB",
                protocol=1, keyID=sha(public)[:16], size=size, sha256=digest.hex(),
                package=f"Fovea-ADV-{version}.fadv", packageSHA256=sha(raw))


def header(directory, key, verifier=None):
    # A build without a verification key cannot accept direct updates.
    # CI gets only public DER. It can compile an updater but cannot authorize installation.
    directory.mkdir(exist_ok=True, parents=True)
    pub = public_key(key) if key else b""
    if verifier:
        raw = Path(verifier).read_bytes()
        require(len(raw) == 91 and raw[:27] == bytes.fromhex("3059301306072a8648ce3d020106082a8648ce3d03010703420004"),
                "Expected a P-256 verification key")
        require(not pub or pub == raw, "Mismatched signer and verifier")
        pub = raw
    (directory / "release.der").write_bytes(pub)
    (directory / "ReleasePublic.hpp").write_text(
        "#pragma once\n" + ("#define FOVEA_OTA_KEY {" + ",".join(map(str, pub)) + "}\n" if pub else ""))


def package(source, out, key):
    for name, checksum in LAYOUT.items():
        if hashlib.sha256((source / name).read_bytes()).hexdigest() != checksum:
            raise ValueError("Unrecognized layout: " + name)
    cfg = (ROOT / "DotADV/Version.hpp").read_text()
    version = re.search(r'firmwareVersion\[\]="([0-9.]+)"', cfg)[1]
    build = int(re.search(r'firmwareBuild=(\d+)', cfg)[1])
    parts = bytes(map(int, version.split(".")))
    info = bytes([1, 16, 1, 4]) + parts + b"\x00" + struct.pack("<I", build)
    app = (source / "DotADV.ino.bin").read_bytes()
    if (not 256 < len(app) <= SLOT or app[0] != 0xe9 or app[12:14] != b"\x09\x00"
            or app[23] != 1 or hashlib.sha256(app[:-32]).digest() != app[-32:] or info not in app):
        raise ValueError("Invalid ESP32-S3 application or version")
    sha = hashlib.sha256(app).digest()
    target = out / ("firmware" if key else "firmware-dev") / f"{version}-{build}"
    target.parent.mkdir(parents=True, exist_ok=True)
    meta = dict(version=version, build=build, board="Cardputer-ADV", layout="default_8MB",
                size=len(app), sha256=sha.hex(), type="application", signed=False)
    if key:
        pub = public_key(key)
        if pub not in app:
            raise ValueError("Signing key mismatch or receiver was not compiled")
        name = f"Fovea-ADV-{version}.fadv"
        if target.exists():
            # ECDSA signatures can vary across runs. Never overwrite a build
            # already installed on a device or referenced by a signed channel.
            existing = (target/name).read_bytes()
            previous = inspect_packet(existing, pub)
            require(existing[128:] == app and (target/"application.bin").read_bytes() == app
                    and previous["version"] == version and previous["build"] == build
                    and json.loads((target/"manifest.json").read_text()) ==
                        dict(previous, signed=True, type="application"),
                    "Existing signed build differs. Increment firmwareBuild.")
            print(target, "unchanged signed package", len(app), sha.hex())
            return
        body = ENVELOPE.pack(MAGIC, build, len(app), sha, *parts)
        signature = subprocess.check_output(["openssl", "dgst", "-sha256", "-sign", key], input=body)
        if not 8 <= len(signature) <= 72:
            raise ValueError("Expected P-256 signature")
        packet = (body + bytes([len(signature)]) + signature).ljust(128, b"\0") + app
        meta.update(inspect_packet(packet, pub), signed=True)
        with tempfile.TemporaryDirectory(dir=target.parent) as tmp:
            staged = Path(tmp)/target.name
            staged.mkdir()
            (staged/name).write_bytes(packet)
            (staged/"application.bin").write_bytes(app)
            (staged/"manifest.json").write_text(json.dumps(meta, indent=2) + "\n")
            staged.rename(target)
    else:
        target.mkdir(exist_ok=True)
        (target/"application.bin").write_bytes(app)
        (target/"manifest.json").write_text(json.dumps(meta, indent=2) + "\n")
    print(target, len(app), sha.hex())


if __name__ == "__main__":
    signing = os.environ.get("FOVEA_SIGNING_KEY")
    if sys.argv[1] == "header":
        header(Path(sys.argv[2]), signing, os.environ.get("FOVEA_VERIFY_KEY"))
    elif sys.argv[1] == "package":
        package(Path(sys.argv[2]), Path(sys.argv[3]), signing)
    else:
        raise SystemExit("usage: release.py header DIRECTORY | package BUILD OUTPUTS")
