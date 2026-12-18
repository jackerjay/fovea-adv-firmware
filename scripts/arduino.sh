#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
tools="${FOVEA_ARDUINO_TOOLS:-$PWD/.tools}"
export ARDUINO_DIRECTORIES_DATA="$tools/data" ARDUINO_DIRECTORIES_DOWNLOADS="$tools/downloads" ARDUINO_DIRECTORIES_USER="$tools/user"
export ARDUINO_BOARD_MANAGER_ADDITIONAL_URLS='https://espressif.github.io/arduino-esp32/package_esp32_index.json'
export PATH="$tools/bin:$PATH"
if [ "${1:-}" = setup ]; then
  arduino-cli core update-index
  arduino-cli core install esp32:esp32@3.3.13 --skip-post-install
  arduino-cli lib install --no-deps M5GFX@0.3.1 M5Unified@0.3.1 M5Cardputer@1.1.1 NimBLE-Arduino@2.6.0
fi
build="$PWD/.build/m4/firmware"
keys="$PWD/.build/firmware-public"
python3 scripts/tiles.py --ensure
python3 firmware/release.py header "$keys"
python3 scripts/compact_font.py "$keys"
arduino-cli compile --jobs 6 --build-property "compiler.cpp.extra_flags=\"-I$keys\"" -b esp32:esp32:m5stack_cardputer:USBMode=default,CDCOnBoot=default,FlashSize=8M,PartitionScheme=default_8MB --build-path "$build" firmware/DotADV
python3 firmware/release.py package "$build" outputs
