// node_id_log.h
// The node ID the board picked for itself, kept in a flash page of its own.
//
// The page is a log of 8-byte records, the smallest unit the flash can write.
// A new ID is appended after the last one, and the page is erased only when
// it is full, every 256 changes. Losing power while appending leaves a broken
// record, which is skipped, so the previous ID still stands. Losing it during
// the erase loses the ID, and the board picks again.
//
//   0  u8   'I'
//   1  u8   node ID (100-119)
//   2  u16  0
//   4  u32  CRC-32 of bytes 0-3, little-endian
#pragma once

#include <stddef.h>
#include <stdint.h>

#include "core/flash_driver.h"

namespace mcan {

constexpr size_t kIdRecordSize = 8;

class NodeIdLog {
public:
  // `page` is the page as memory reads it, `address` and `pageNumber` the same
  // page as the flash driver names it.
  NodeIdLog(FlashDriver &flash, const uint8_t *page, size_t pageSize, uint32_t address, uint32_t pageNumber);

  // The last ID saved, or 0 when there is none.
  uint8_t load() const;

  // Saves `id`. True when it is already saved or is written and reads back;
  // false for an ID outside the block or a flash that fails.
  bool save(uint8_t id);

private:
  size_t slots() const { return fPageSize / kIdRecordSize; }
  // The slot after the last used one, or slots() when the page is full.
  size_t nextSlot() const;

  FlashDriver &fFlash;
  const uint8_t *fPage;
  size_t fPageSize;
  uint32_t fAddress;
  uint32_t fPageNumber;
};

}  // namespace mcan
