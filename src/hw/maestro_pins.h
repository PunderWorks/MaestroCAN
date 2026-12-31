// maestro_pins.h
// The Maestro's pins that aren't the UART: RST (PA0, through a switch: high
// pulls it low) and ERR (PA4, through a divider), and the level of its TX
// line (PB7, which the UART also reads). No logic of its own.
#pragma once

namespace mcan {

void maestroPinsBegin();
void maestroHoldReset(bool hold);
bool maestroErrHigh();
bool maestroTxHigh();

}  // namespace mcan
