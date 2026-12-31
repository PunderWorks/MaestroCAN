// maestro_pins.cpp -- see maestro_pins.h.
#include "hw/maestro_pins.h"

#include <Arduino.h>

namespace mcan {

void maestroPinsBegin() {
  pinMode(PA0, OUTPUT);  // low from reset, so the Maestro keeps running
  pinMode(PA4, INPUT);
}

void maestroHoldReset(bool hold) { digitalWrite(PA0, hold ? HIGH : LOW); }
bool maestroErrHigh() { return digitalRead(PA4) == HIGH; }
bool maestroTxHigh() { return (GPIOB->IDR & GPIO_IDR_ID7) != 0; }

}  // namespace mcan
