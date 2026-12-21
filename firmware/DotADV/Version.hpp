#pragma once
#include <stdint.h>

namespace dot {
constexpr uint32_t firmwareBuild=2026122107;
constexpr char firmwareVersion[]="0.4.14";
// INFO v1. Bit 13 is C1 text copy. Only signed, rollback-capable builds
// have bit 14 for the Wi-Fi updater and bit 15 for Drive v1. Bit 16 enables UTC and the local offset.
// Bit 17 enables bounded, source-scoped task history (opcode 6).
#if defined(FOVEA_OTA_KEY) && defined(CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE)
constexpr uint8_t highCapabilities=0xff;
#else
constexpr uint8_t highCapabilities=0x3f;
#endif
constexpr uint8_t firmwareInfo[16]={
  1,16,1,4,0,4,14,0,
  uint8_t(firmwareBuild),uint8_t(firmwareBuild>>8),
  uint8_t(firmwareBuild>>16),uint8_t(firmwareBuild>>24),0x7d,highCapabilities,3,0
};
}
