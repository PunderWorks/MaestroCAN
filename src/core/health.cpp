// health.cpp -- see health.h.
#include "core/health.h"

namespace mcan {

uint8_t boardHealth(bool offBus, bool settingsUsable, bool maestroOk, bool watchdogReset, uint32_t uptimeMs) {
  if (offBus) return 2;
  if (!settingsUsable || !maestroOk || (watchdogReset && uptimeMs < kWatchdogWarningMs)) return 1;
  return 0;
}

}  // namespace mcan
