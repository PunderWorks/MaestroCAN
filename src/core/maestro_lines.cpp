// maestro_lines.cpp -- see maestro_lines.h.
#include "core/maestro_lines.h"

#include <strings.h>

#include <punder_can/text_command.h>

namespace mcan {

void MaestroMonitor::sample(bool errHigh, bool txHigh, uint32_t nowMs) {
  if (!fStarted) {
    fStarted = true;
    fErrChangeMs = nowMs;
    fTxHighMs = nowMs;
  }
  if (errHigh != fErrSeen) {
    fErrSeen = errHigh;
    fErrChangeMs = nowMs;
  }
  if ((uint32_t)(nowMs - fErrChangeMs) >= kErrorMs) fError = fErrSeen;

  if (txHigh) {
    fTxHighMs = nowMs;
    fLowSamples = 0;
    fOff = false;
    return;
  }
  if (fLowSamples < kOffSamples) fLowSamples++;
  if (fLowSamples >= kOffSamples && (uint32_t)(nowMs - fTxHighMs) >= kOffMs) fOff = true;
}

uint8_t runCommand(const char *text, MaestroReset &reset, uint32_t nowMs) {
  if (strcasecmp(text, kRestartCommand) != 0) return punder_can::text::kUnknown;
  reset.request(nowMs);
  return punder_can::text::kOk;
}

}  // namespace mcan
