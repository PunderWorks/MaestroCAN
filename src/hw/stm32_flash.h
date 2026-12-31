// stm32_flash.h
// The STM32C092's flash as a FlashDriver (core/flash_driver.h): page erase and
// double-word programming through the HAL. No logic of its own.
#pragma once

#include "core/flash_driver.h"

namespace mcan {

class Stm32Flash : public FlashDriver {
public:
  bool erasePage(uint32_t page) override;
  bool program(uint32_t address, const uint8_t *dword) override;
};

}  // namespace mcan
