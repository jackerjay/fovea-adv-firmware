#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
mkdir -p .build
clang++ -std=c++17 -Wall -Wextra -Werror -Ifirmware/DotADV tests/clock.cpp -o .build/host-clock
.build/host-clock
clang++ -std=c++17 -Wall -Wextra -Werror -Ifirmware/DotADV tests/mirror_ram.cpp -o .build/host-mirror-ram
.build/host-mirror-ram
python3 scripts/tiles.py --check
clang++ -std=c++17 -Wall -Wextra -Werror -Ifirmware/DotADV tests/card.cpp -o .build/host-card
.build/host-card
clang++ -std=c++17 -Wall -Wextra -Werror -Ifirmware/DotADV tests/drive.cpp -o .build/host-drive
.build/host-drive
if [ "$(uname -s)" = Darwin ]; then python3 tests/air_update.py; fi
clang++ -std=c++17 -Wall -Wextra -Werror -Ifirmware/DotADV tests/tiles.cpp -o .build/host-tiles
.build/host-tiles
if [ -f "${FOVEA_ARDUINO_TOOLS:-.tools}/user/libraries/M5GFX/src/lgfx/Fonts/efont/lgfx_efont_cn.c" ]; then
  mkdir -p .build/font-test
  python3 scripts/compact_font.py .build/font-test --reference .build/font-test/glyphs.dat
  clang++ -std=c++17 -Wall -Wextra -Werror -Ifirmware/DotADV -I.build/font-test tests/font.cpp -o .build/host-font
  .build/host-font .build/font-test/glyphs.dat
  clang++ -std=c++17 -Wall -Wextra -Werror -Ifirmware/DotADV tests/motion.cpp -o .build/host-motion
  .build/host-motion .build/font-test/glyphs.dat
else
  echo "M5GFX missing. Skipping the comparison against the original SDK glyphs."
fi
clang++ -std=c++17 -Wall -Wextra -Werror -Ifirmware/DotADV tests/core.cpp -o .build/host-core
clang++ -std=c++17 -Wall -Wextra -Werror -Ifirmware/DotADV tests/match.cpp -o .build/host-match
clang++ -std=c++17 -Wall -Wextra -Werror -Ifirmware/DotADV tests/controller.cpp -o .build/host-controller
clang++ -std=c++17 -Wall -Wextra -Werror -DFOVEA_DIRECT=1 -Ifirmware/DotADV tests/controller.cpp -o .build/host-direct
clang++ -std=c++17 -Wall -Wextra -Werror -Ifirmware/DotADV tests/desk.cpp -o .build/host-desk
clang++ -std=c++17 -Wall -Wextra -Werror -Ifirmware/DotADV tests/upgrade.cpp -o .build/host-upgrade
.build/host-upgrade
.build/host-direct upgrade
.build/host-direct rollback
clang++ -std=c++17 -Wall -Wextra -Werror -DFOVEA_TEST_AIR -DFOVEA_DIRECT -Ifirmware/DotADV tests/controller.cpp -o .build/host-wireless
.build/host-wireless air
.build/host-wireless power
.build/host-desk
.build/host-controller clock
.build/host-controller intro
.build/host-controller
.build/host-controller typeless
.build/host-controller wave
.build/host-controller power
.build/host-controller wake
.build/host-controller deadline
.build/host-controller language
.build/host-controller desk
.build/host-controller layers
.build/host-controller theme
.build/host-controller mirror
