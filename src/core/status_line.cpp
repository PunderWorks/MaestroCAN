// status_line.cpp -- see status_line.h.
#include "core/status_line.h"

#include <stdio.h>

namespace mcan {

void formatStatus(char *out, size_t size, const StatusSnapshot &s) {
  snprintf(out, size, "up %lus | %s \"%s\" | node %u%s %s, conflicts %lu | bus %s clk %s dropped %lu | "
           "maestro %s %lu baud, host %u, sent %lu received %lu lost %lu | settings %s%s",
           (unsigned long)s.uptimeS, s.model, s.label, (unsigned)s.nodeId, s.fixedId ? " (fixed)" : "",
           s.online ? "online" : "joining", (unsigned long)s.conflicts, s.busState, s.canClock,
           (unsigned long)s.rxDropped, s.maestro, (unsigned long)s.baud, (unsigned)s.host,
           (unsigned long)s.toMaestro, (unsigned long)s.fromMaestro, (unsigned long)s.lost, s.settings, s.watchdogReset ? " | watchdog reset" : "");
}

}  // namespace mcan
