// chip_id.cpp -- see chip_id.h.
#include "core/chip_id.h"

#include <stdio.h>

#include <punder_can/image_check.h>

namespace mcan {

uint32_t chipHash(const uint8_t uniqueId[kUniqueIdSize]) { return punder_can::crc32(uniqueId, kUniqueIdSize); }

void defaultLabel(char out[kLabelMax + 1], const MaestroModel &model, uint32_t chipHash) {
  snprintf(out, kLabelMax + 1, "maestro%u-%04X", (unsigned)model.channels, (unsigned)(chipHash >> 16));
}

uint16_t boardMark(uint32_t chipHash) {
  uint16_t mark = (uint16_t)chipHash;
  return mark ? mark : 1;
}

}  // namespace mcan
