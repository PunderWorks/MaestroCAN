// chip_id.h
// What makes boards with identical firmware different: values derived from the
// STM32's 96-bit unique ID.
#pragma once

#include <stddef.h>
#include <stdint.h>

#include <punder_can/serial_bridge.h>

#include "core/maestro_model.h"

namespace mcan {

constexpr size_t kUniqueIdSize = 12;
constexpr size_t kLabelMax = punder_can::serial::kMaxLabel;

// A 32-bit hash of the unique ID. Everything below comes from this.
uint32_t chipHash(const uint8_t uniqueId[kUniqueIdSize]);

// The label a board has until its builder names it: "maestro24-7F3A".
void defaultLabel(char out[kLabelMax + 1], const MaestroModel &model, uint32_t chipHash);

// The board's NodeStatus vendor_specific_status_code: tells two boards that
// share a node ID apart (core/node_joiner.h). Never 0, which other boards send.
uint16_t boardMark(uint32_t chipHash);

}  // namespace mcan
