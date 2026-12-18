# Developing Fovea ADV firmware

[Product overview](../README.md) · [Release history](../CHANGELOG.md) · [Publishing notes in Chinese](PUBLISHING.zh-CN.md)

The firmware targets the **8 MB M5Stack Cardputer ADV**. The Mac source tree is optional.

## Choose the right package

| Goal | What you need |
| --- | --- |
| Update a working Fovea ADV | A [signed application update](https://github.com/jackerjay/fovea-adv-firmware/releases) with a higher build number and the same verification key. |
| Install on factory hardware or recover an unbootable device | A complete, verified image set for the board and partition layout. The standard Mac preview omits these images. |
| Test a source change | A development build from this repository. CI produces unsigned binaries for review and signing. |

Never flash an `.fadv` file at offset zero. It contains a signed header and one application image. It cannot provide the bootloader or partition table.

## Build the firmware

Install Arduino CLI 1.6.0, Python 3.11 or later and OpenSSL. Put `arduino-cli` on your PATH or under `.tools/bin`. Run these commands at the repository root.

```sh
FOVEA_VERIFY_KEY=firmware/release.der sh scripts/arduino.sh setup
python3 -m unittest discover -s tests -p 'test_release.py'
python3 scripts/tiles.py --check
```

The setup step installs the pinned board core and libraries and compiles the firmware. Subsequent builds can omit `setup`. The public key enables signature verification on the device. Without a verification key or signing key, the development build disables the USB updater. The build script leaves the device untouched.

The [workflow](../.github/workflows/firmware.yml) records the source commit and binary checksums. On macOS, `sh scripts/check_firmware.sh` runs additional host checks. To rebuild the artwork, use `python3 scripts/tiles.py` with Playwright and Chrome installed.

## Publish an update

Set the version and a new, increasing build number in [Version.hpp](DotADV/Version.hpp). Verify the CI artifact against the source commit and `SHA256SUMS` before using [release.py](release.py) in an offline signing environment. Keep private keys out of source control and CI artifacts.

[The channel tool](channel.py) checks the signed manifest, package, archive and supporting files. To verify an existing local copy of the [update branch](https://github.com/jackerjay/fovea-adv-firmware/tree/codex/updates), use a trusted copy of the public key.

```sh
python3 firmware/channel.py check /path/to/updates --public-key firmware/release.der
python3 firmware/channel.py check /path/to/updates --public-key firmware/release.der --channel preview
```

Both commands run locally. Publishing a new build, installing it and testing it on hardware are separate steps.
