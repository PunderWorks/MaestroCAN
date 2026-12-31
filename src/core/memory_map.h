// memory_map.h
// The STM32C092FBP6's 128 KB of flash:
//
//   0x0800_0000  124 KB  The application (src/main.cpp).
//   0x0801_F000  2 KB    Node ID log (core/node_id_log.h), written by the board.
//   0x0801_F800  2 KB    Settings page (core/settings.h), written by the installer.
//
// The two pages are apart so that saving a node ID never touches the
// builder's label. The CAN bootloader, when it comes, takes the first 32 KB
// and moves only the application.
//
// boards/maestrocan.json repeats the application's size for the linker
// (upload.maximum_size).
#pragma once

#include <stdint.h>

namespace mcan {

constexpr uint32_t kFlashBase = 0x08000000;
constexpr uint32_t kFlashSize = 128 * 1024;
constexpr uint32_t kFlashPageSize = 2048;

constexpr uint32_t kNodeIdLogAddress = 0x0801F000;
constexpr uint32_t kSettingsAddress = 0x0801F800;
constexpr uint32_t kNodeIdLogPage = (kNodeIdLogAddress - kFlashBase) / kFlashPageSize;
constexpr uint32_t kAppMaxSize = kNodeIdLogAddress - kFlashBase;

// The app descriptor sits right after the vector table (48 words on the
// C092), at a fixed place so tools read an image's name and version with one
// read (boards/stm32c092xb.ld, .app_descriptor; scripts/firmware/check_images.py).
constexpr uint32_t kAppDescriptorOffset = 0xC0;

static_assert(kNodeIdLogAddress % kFlashPageSize == 0 && kSettingsAddress % kFlashPageSize == 0, "page aligned");
static_assert(kSettingsAddress + kFlashPageSize == kFlashBase + kFlashSize, "the settings are the last page");
static_assert(kAppMaxSize == 126976, "boards/maestrocan.json, upload.maximum_size");

}  // namespace mcan
