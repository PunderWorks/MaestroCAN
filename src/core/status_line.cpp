// status_line.cpp -- see status_line.h.
#include "core/status_line.h"

#include <stdio.h>

namespace mcan {

void formatStatus(char *out, size_t size, const StatusSnapshot &s) {
  snprintf(out, size, "up %lus | %s \"%s\" | node %u%s %s, conflicts %lu | bus %s clk %s dropped %lu | settings %s%s",
           (unsigned long)s.uptimeS, s.model, s.label, (unsigned)s.nodeId, s.fixedId ? " (fixed)" : "",
           s.online ? "online" : "joining", (unsigned long)s.conflicts, s.busState, s.canClock,
           (unsigned long)s.rxDropped, s.settings, s.watchdogReset ? " | watchdog reset" : "");
}

}  // namespace mcan
