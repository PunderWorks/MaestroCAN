// maestro_lines.h
// The Maestro's RST and ERR pins, and what its idle serial line says.
#pragma once

#include <stdint.h>

namespace mcan {

// Whether the Maestro is on and has no error, from two pins read every loop.
//
//  - ERR is high while the red LED is on: the Maestro has an error that
//    nobody has read yet (its "get errors" command clears it). A Micro
//    Maestro has no ERR pin; the board then reads it as low.
//  - Its TX idles high. Held low, the Maestro is off. A byte at 1200 baud
//    holds the line low for 7.5 ms at most.
class MaestroMonitor {
public:
  static constexpr uint32_t kErrorMs = 50;
  static constexpr uint32_t kOffMs = 100;
  // A slow loop could happen to see only the low bits of a busy line.
  static constexpr uint16_t kOffSamples = 50;

  void sample(bool errHigh, bool txHigh, uint32_t nowMs);

  bool off() const { return fOff; }
  // Never while the Maestro is off.
  bool error() const { return fError && !fOff; }
  bool ok() const { return !off() && !error(); }
  // For the status line: "ok", "error" or "off".
  const char *name() const { return fOff ? "off" : fError ? "error" : "ok"; }

private:
  uint32_t fErrChangeMs = 0;
  uint32_t fTxHighMs = 0;
  uint16_t fLowSamples = 0;
  bool fErrSeen = false;
  bool fError = false;
  bool fOff = false;
  bool fStarted = false;
};

// Restarts the Maestro by holding RST low. Only ever on request: a restart
// stops its script and sends its servos back to their startup positions.
class MaestroReset {
public:
  static constexpr uint32_t kHoldMs = 20;

  void request(uint32_t nowMs) {
    fHolding = true;
    fStartMs = nowMs;
  }
  // True while RST must be held low. Call every loop.
  bool hold(uint32_t nowMs) {
    if (fHolding && (uint32_t)(nowMs - fStartMs) >= kHoldMs) fHolding = false;
    return fHolding;
  }

private:
  uint32_t fStartMs = 0;
  bool fHolding = false;
};

// The board's text commands (PunderCAN text_command.h). There is one,
// kRestartCommand; case doesn't matter. Returns a punder_can::text result.
constexpr const char *kRestartCommand = "MAESTRO:RESTART";
uint8_t runCommand(const char *text, MaestroReset &reset, uint32_t nowMs);

}  // namespace mcan
