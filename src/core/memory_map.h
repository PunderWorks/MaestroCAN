// memory_map.h
// Where everything lives in the STM32C092FBP6's 128 KB of flash and 30 KB of
// RAM (PunderCAN docs/design.md, "STM32 bridge CAN bootloader"):
//
//   0x0800_0000  32 KB   CAN bootloader (src/bootloader). Never updated over CAN.
//   0x0800_8000  92 KB   The application (src/main.cpp), with its app descriptor.
//   0x0801_F000  2 KB    Node ID log (core/node_id_log.h), written by the board.
//   0x0801_F800  2 KB    Settings page (core/settings.h), written by the installer.
//
//   0x2000_7700  256 B   Handoff record (PunderCAN handoff.h): the application
//                        writes it, resets, and the bootloader takes it. Both
//                        images leave it out of their RAM (maximum_ram_size in
//                        platformio.ini), so a reset doesn't clear it.
//
// The last two pages are apart so that saving a node ID never touches the
// builder's label. platformio.ini repeats these numbers for the linker, and
// scripts/firmware/ for the image checks.
#pragma once

#include <stdint.h>

namespace mcan {

constexpr uint32_t kFlashBase = 0x08000000;
constexpr uint32_t kFlashSize = 128 * 1024;
constexpr uint32_t kFlashPageSize = 2048;

constexpr uint32_t kBootloaderSize = 0x8000;
constexpr uint32_t kAppAddress = kFlashBase + kBootloaderSize;
constexpr uint32_t kNodeIdLogAddress = 0x0801F000;
constexpr uint32_t kSettingsAddress = 0x0801F800;
constexpr uint32_t kAppSize = kNodeIdLogAddress - kAppAddress;
constexpr uint32_t kAppFirstPage = kBootloaderSize / kFlashPageSize;
constexpr uint32_t kNodeIdLogPage = (kNodeIdLogAddress - kFlashBase) / kFlashPageSize;

// The app descriptor sits right after the vector table (48 words on the
// C092), at a fixed place so tools read an image's name and version with one
// read (boards/stm32c092xb.ld, .app_descriptor; scripts/firmware/check_images.py).
constexpr uint32_t kAppDescriptorOffset = 0xC0;

constexpr uint32_t kRamBase = 0x20000000;
constexpr uint32_t kRamSize = 30 * 1024;
constexpr uint32_t kHandoffSize = 256;
constexpr uint32_t kHandoffAddress = kRamBase + kRamSize - kHandoffSize;

static_assert(kAppAddress % kFlashPageSize == 0, "page aligned");
static_assert(kNodeIdLogAddress % kFlashPageSize == 0 && kSettingsAddress % kFlashPageSize == 0, "page aligned");
static_assert(kSettingsAddress + kFlashPageSize == kFlashBase + kFlashSize, "the settings are the last page");
static_assert(kAppSize == 94208, "92 KB application");

}  // namespace mcan
