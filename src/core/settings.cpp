// settings.cpp -- see settings.h.
#include "core/settings.h"

#include <string.h>

#include <punder_can/image_check.h>
#include <punder_can/node_ids.h>

namespace mcan {

namespace {

constexpr size_t kLabelOffset = 8;
constexpr size_t kLabelField = kLabelMax + 1;  // 33
constexpr size_t kCrcOffset = 44;
static_assert(kLabelOffset + kLabelField + 3 == kCrcOffset, "layout v1");
static_assert(kCrcOffset + 4 == kSettingsSize, "layout v1");

uint32_t get32(const uint8_t *p) {
  return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

void put32(uint8_t *p, uint32_t v) {
  for (int i = 0; i < 4; i++) p[i] = (uint8_t)(v >> (8 * i));
}

// Printable ASCII up to the first NUL, and only NULs after it, with at least
// one: a label then has one encoding.
bool labelOk(const char *f) {
  size_t i = 0;
  while (i < kLabelField && f[i]) {
    if (f[i] < 0x20 || f[i] > 0x7E) return false;
    i++;
  }
  if (i == kLabelField) return false;
  for (; i < kLabelField; i++) {
    if (f[i]) return false;
  }
  return true;
}

bool nodeIdOk(uint8_t id) { return id == 0 || punder_can::node_ids::isMaestro(id); }

}  // namespace

const char *settingsStatusName(SettingsStatus s) {
  switch (s) {
  case SettingsStatus::kOk: return "ok";
  case SettingsStatus::kBlank: return "default";
  case SettingsStatus::kBadMagic: return "unrecognized";
  case SettingsStatus::kBadLayout: return "newer layout";
  case SettingsStatus::kBadCrc: return "damaged";
  case SettingsStatus::kBadValue: return "out of range";
  }
  return "?";
}

SettingsStatus decodeSettings(const uint8_t *in, size_t len, Settings *out) {
  if (len < kSettingsSize) return SettingsStatus::kBadMagic;
  uint32_t magic = get32(in);
  if (magic == 0xFFFFFFFFu) return SettingsStatus::kBlank;
  if (magic != kSettingsMagic) return SettingsStatus::kBadMagic;
  if (in[4] != kSettingsLayout) return SettingsStatus::kBadLayout;
  if (get32(in + kCrcOffset) != punder_can::crc32(in, kCrcOffset)) return SettingsStatus::kBadCrc;

  Settings s;
  s.fixedNodeId = in[5];
  memcpy(s.label, in + kLabelOffset, kLabelField);
  if (!nodeIdOk(s.fixedNodeId) || !labelOk(s.label)) return SettingsStatus::kBadValue;
  *out = s;
  return SettingsStatus::kOk;
}

bool encodeSettings(const Settings &s, uint8_t *out, size_t len) {
  if (len < kSettingsSize || !nodeIdOk(s.fixedNodeId) || !labelOk(s.label)) return false;
  memset(out, 0, kSettingsSize);
  put32(out, kSettingsMagic);
  out[4] = kSettingsLayout;
  out[5] = s.fixedNodeId;
  memcpy(out + kLabelOffset, s.label, kLabelField);
  put32(out + kCrcOffset, punder_can::crc32(out, kCrcOffset));
  return true;
}

}  // namespace mcan
