// node_id_log.cpp -- see node_id_log.h.
#include "core/node_id_log.h"

#include <string.h>

#include <punder_can/image_check.h>
#include <punder_can/node_ids.h>

namespace mcan {

namespace {

void encode(uint8_t id, uint8_t out[kIdRecordSize]) {
  out[0] = 'I';
  out[1] = id;
  out[2] = 0;
  out[3] = 0;
  uint32_t crc = punder_can::crc32(out, 4);
  for (int i = 0; i < 4; i++) out[4 + i] = (uint8_t)(crc >> (8 * i));
}

bool erased(const uint8_t *r) {
  for (size_t i = 0; i < kIdRecordSize; i++) {
    if (r[i] != 0xFF) return false;
  }
  return true;
}

// The record's node ID, or 0 for anything but a whole, valid record.
uint8_t decode(const uint8_t *r) {
  if (!punder_can::node_ids::isMaestro(r[1])) return 0;
  uint8_t want[kIdRecordSize];
  encode(r[1], want);
  return memcmp(r, want, kIdRecordSize) == 0 ? r[1] : 0;
}

}  // namespace

NodeIdLog::NodeIdLog(FlashDriver &flash, const uint8_t *page, size_t pageSize, uint32_t address, uint32_t pageNumber)
    : fFlash(flash), fPage(page), fPageSize(pageSize), fAddress(address), fPageNumber(pageNumber) {}

uint8_t NodeIdLog::load() const {
  for (size_t i = slots(); i-- > 0;) {
    uint8_t id = decode(fPage + i * kIdRecordSize);
    if (id) return id;
  }
  return 0;
}

size_t NodeIdLog::nextSlot() const {
  size_t next = slots();
  while (next > 0 && erased(fPage + (next - 1) * kIdRecordSize)) next--;
  return next;
}

bool NodeIdLog::save(uint8_t id) {
  if (!punder_can::node_ids::isMaestro(id)) return false;
  if (load() == id) return true;
  size_t i = nextSlot();
  if (i >= slots()) {
    if (!fFlash.erasePage(fPageNumber)) return false;
    i = 0;
  }
  uint8_t record[kIdRecordSize];
  encode(id, record);
  if (!fFlash.program(fAddress + (uint32_t)(i * kIdRecordSize), record)) return false;
  return load() == id;
}

}  // namespace mcan
