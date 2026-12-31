// maestro_model.h
// The four Maestro sizes, one firmware build each (platformio.ini). The build
// says which Maestro the board is on: nothing is detected or configured.
//
// Each size has its own node name, because updates over CAN match images on
// it: an image for one size is refused by a board built for another. The
// names are final (Amidala will look for them): never change one.
#pragma once

#include <stdint.h>

#define MCAN_NODE_NAME_MICRO6 "com.punderworks.maestrocan.micro6"
#define MCAN_NODE_NAME_MINI12 "com.punderworks.maestrocan.mini12"
#define MCAN_NODE_NAME_MINI18 "com.punderworks.maestrocan.mini18"
#define MCAN_NODE_NAME_MINI24 "com.punderworks.maestrocan.mini24"

// This build's node name, as the literal the app descriptor needs. Native
// tests don't define MAESTRO_CHANNELS: they check every size.
#if defined(MAESTRO_CHANNELS)
#if MAESTRO_CHANNELS == 6
#define MCAN_NODE_NAME MCAN_NODE_NAME_MICRO6
#elif MAESTRO_CHANNELS == 12
#define MCAN_NODE_NAME MCAN_NODE_NAME_MINI12
#elif MAESTRO_CHANNELS == 18
#define MCAN_NODE_NAME MCAN_NODE_NAME_MINI18
#elif MAESTRO_CHANNELS == 24
#define MCAN_NODE_NAME MCAN_NODE_NAME_MINI24
#else
#error "MAESTRO_CHANNELS must be 6, 12, 18 or 24"
#endif
#endif

namespace mcan {

struct MaestroModel {
  uint8_t channels;
  const char *title;     // for people: "Mini Maestro 12"
  const char *nodeName;  // GetNodeInfo name and app descriptor board
};

constexpr uint8_t kModelCount = 4;
constexpr MaestroModel kModels[kModelCount] = {
    {6, "Micro Maestro 6", MCAN_NODE_NAME_MICRO6},
    {12, "Mini Maestro 12", MCAN_NODE_NAME_MINI12},
    {18, "Mini Maestro 18", MCAN_NODE_NAME_MINI18},
    {24, "Mini Maestro 24", MCAN_NODE_NAME_MINI24},
};

// The model with this many channels, or null.
constexpr const MaestroModel *modelFor(uint8_t channels) {
  for (uint8_t i = 0; i < kModelCount; i++) {
    if (kModels[i].channels == channels) return &kModels[i];
  }
  return nullptr;
}

}  // namespace mcan
