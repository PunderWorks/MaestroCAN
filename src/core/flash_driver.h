// flash_driver.h
// The flash operations core code needs. hw/stm32_flash.h is the real one;
// tests use a simulated page.
#pragma once

#include <stdint.h>

namespace mcan {

class FlashDriver {
public:
  virtual ~FlashDriver() {}
  // Erases a 2 KB page to 0xFF.
  virtual bool erasePage(uint32_t page) = 0;
  // Programs 8 bytes at an 8-byte aligned, erased address.
  virtual bool program(uint32_t address, const uint8_t *dword) = 0;
};

}  // namespace mcan
