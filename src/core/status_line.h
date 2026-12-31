// status_line.h
// The one-line status the board prints over USB.
#pragma once

#include <stddef.h>
#include <stdint.h>

namespace mcan {

struct StatusSnapshot {
  uint32_t uptimeS = 0;
  const char *model = "";
  const char *label = "";
  uint8_t nodeId = 0;
  bool fixedId = false;
  bool online = false;
  uint32_t conflicts = 0;
  const char *busState = "";
  const char *canClock = "";
  uint32_t rxDropped = 0;
  const char *maestro = "";  // MaestroMonitor::name()
  uint32_t baud = 0;
  uint8_t host = 0;  // 0: none
  uint32_t toMaestro = 0;
  uint32_t fromMaestro = 0;
  uint32_t lost = 0;  // bytes or messages that didn't get through, either way
  const char *settings = "";
  bool watchdogReset = false;
};

// Writes the line, NUL-terminated and cut to fit `size`.
void formatStatus(char *out, size_t size, const StatusSnapshot &s);

}  // namespace mcan
