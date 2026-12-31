// settings.h
// What the builder sets: the board's label and, if they want one, a fixed node
// ID. The installer writes this record into the last flash page over USB. A
// board without one is fine: it has a default label and picks its own ID.
//
// Layout v1, little-endian, 48 bytes:
//
//   0  u32   magic   0x534E434D ("MCNS")
//   4  u8    layout  1
//   5  u8    fixed node ID (100-119), or 0: the board picks its own
//   6  u8    reserved[2], 0
//   8  char  label[33], NUL-terminated, NUL-padded, printable ASCII; empty:
//            the default label
//  41  u8    reserved[3], 0
//  44  u32   CRC-32 (IEEE, as zlib's) of bytes 0-43
#pragma once

#include <stddef.h>
#include <stdint.h>

#include "core/chip_id.h"

namespace mcan {

constexpr uint32_t kSettingsMagic = 0x534E434D;  // "MCNS"
constexpr uint8_t kSettingsLayout = 1;
constexpr size_t kSettingsSize = 48;

struct Settings {
  uint8_t fixedNodeId = 0;
  char label[kLabelMax + 1] = {0};
};

enum class SettingsStatus : uint8_t {
  kOk,
  kBlank,      // erased page: the builder has set nothing
  kBadMagic,   // something else is in the page
  kBadLayout,  // a layout this firmware doesn't know
  kBadCrc,     // damaged or half-written
  kBadValue,   // well-formed but out of range (node ID, label)
};

const char *settingsStatusName(SettingsStatus s);

// Whether the board is running as its builder meant: settings that are there
// but can't be read are a fault, no settings at all is not.
constexpr bool settingsUsable(SettingsStatus s) { return s == SettingsStatus::kOk || s == SettingsStatus::kBlank; }

// Reads a record from `in`. Only kOk fills `out`; anything else leaves it
// untouched.
SettingsStatus decodeSettings(const uint8_t *in, size_t len, Settings *out);

// Writes `s` as a record into `out` (at least kSettingsSize bytes). False,
// writing nothing, if it wouldn't decode as kOk.
bool encodeSettings(const Settings &s, uint8_t *out, size_t len);

}  // namespace mcan
