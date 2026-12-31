// main.cpp
// MaestroCAN: puts a Pololu Maestro on the PunderWorks CAN bus. A host's bytes
// go to the Maestro's RX and the Maestro's answers go back to the host, with
// PunderCAN's serial bridging. The board passes them through untouched, so
// every serial command works without this firmware knowing it. This file only
// wires the parts together: the logic is in src/core (tested natively) and
// PunderCAN, the hardware access in src/hw.
#include <Arduino.h>
#include <punder_can/app_descriptor.h>
#include <punder_can/handoff.h>
#include <punder_can/serial_bridge.h>
#include <punder_can/static_node.h>
#include <punder_can/text_command.h>
#include <punder_can/updatee.h>
#include <string.h>

#include "core/chip_id.h"
#include "core/health.h"
#include "core/maestro_lines.h"
#include "core/maestro_model.h"
#include "core/memory_map.h"
#include "core/node_id_log.h"
#include "core/node_joiner.h"
#include "core/settings.h"
#include "core/status_line.h"
#include "core/uart_config.h"
#include "core/uart_pump.h"
#include "hw/boot_select.h"
#include "hw/fdcan_bus.h"
#include "hw/maestro_pins.h"
#include "hw/maestro_uart.h"
#include "hw/stm32_flash.h"
#include "hw/watchdog.h"
#include "version.h"

// In its own section, right after the vector table (kAppDescriptorOffset in
// core/memory_map.h).
__attribute__((section(".app_descriptor"))) PUNDERCAN_APP_DESCRIPTOR(kAppDesc, MCAN_NODE_NAME, HW_MAJOR, HW_MINOR_MIN,
                         HW_MINOR_MAX, FIRMWARE_MAJOR, FIRMWARE_MINOR, FIRMWARE_PATCH, MCAN_VCS_COMMIT);

namespace {

constexpr uint32_t kConsoleBaud = 115200;  // USB port, USART2 through the CH340X
constexpr uint32_t kStatusPeriodMs = 10000;

constexpr const mcan::MaestroModel &kModel = *mcan::modelFor(MAESTRO_CHANNELS);

mcan::FdcanBus gBus;
punder_can::BridgeNode gNode;
mcan::NodeJoiner gJoiner(gNode, gBus);
mcan::Stm32Flash gFlash;
mcan::NodeIdLog gIdLog(gFlash, (const uint8_t *)mcan::kNodeIdLogAddress, mcan::kFlashPageSize, mcan::kNodeIdLogAddress,
                       mcan::kNodeIdLogPage);

// Maestro to host: holds the Maestro's bytes between CAN batches. Host to
// Maestro: its size is the credit window the host may have in flight.
uint8_t gToHost[256];
uint8_t gToMaestro[512];
mcan::MaestroUart gUart;
mcan::UartConfig gUartConfig(gUart);
punder_can::SerialBridge gBridge;
punder_can::SerialBridgePort gPort(0, gToHost, sizeof(gToHost), gToMaestro, sizeof(gToMaestro), gUartConfig);
mcan::UartPump gPump(gUart, gPort);

mcan::MaestroMonitor gMaestro;
mcan::MaestroReset gMaestroReset;
punder_can::TextCommandServer gCommands;

mcan::Settings gSettings;
mcan::SettingsStatus gSettingsStatus = mcan::SettingsStatus::kBlank;
uint8_t gSaveTried = 0;  // the last ID given to gIdLog, so a failing flash is tried once per ID
uint32_t gLastStatusMs = 0;
bool gWatchdogReset = false;

// Firmware updates: the application answers BeginFirmwareUpdate, leaves a
// handoff record for the CAN bootloader (core/memory_map.h) and resets; the
// bootloader pulls the image (src/bootloader). It joins with the saved ID, so
// make sure that is the one in use.
void resetIntoBootloader(void *) {
  if (!gJoiner.fixed()) gIdLog.save(gJoiner.id());
  NVIC_SystemReset();
}
punder_can::HandoffSink gHandoff((void *)mcan::kHandoffAddress, resetIntoBootloader, nullptr);
punder_can::Updatee gUpdatee;

uint8_t onCommand(void *, uint8_t, const char *text, char *, uint8_t, uint8_t *) {
  return mcan::runCommand(text, gMaestroReset, millis());
}

void printStatus(uint32_t now) {
  mcan::StatusSnapshot s;
  s.uptimeS = now / 1000;
  s.model = kModel.title;
  s.label = gSettings.label;
  s.nodeId = gJoiner.id();
  s.fixedId = gJoiner.fixed();
  s.online = gJoiner.online();
  s.conflicts = gJoiner.conflicts();
  s.busState = gBus.stateName();
  s.canClock = mcan::canClockName(gBus.clock());
  s.rxDropped = gBus.rxDropped();
  s.maestro = gMaestro.name();
  s.baud = gUartConfig.baud();
  s.host = gPort.host();
  const punder_can::SerialBridgePort::Stats &port = gPort.stats();
  s.toMaestro = port.toDevice;
  s.fromMaestro = port.fromDevice;
  s.lost = port.lost + port.overrun + port.rxFull;
  s.settings = mcan::settingsStatusName(gSettingsStatus);
  s.watchdogReset = gWatchdogReset;
  char line[320];
  mcan::formatStatus(line, sizeof(line), s);
  Serial.println(line);
}

}  // namespace

void setup() {
  gWatchdogReset = mcan::watchdogCausedReset(true);
  mcan::watchdogStart(mcan::kWatchdogSetting);  // fed every loop from here on
  Serial.begin(kConsoleBaud);
  Serial.print(F("\r\nMaestroCAN for "));
  Serial.print(kModel.title);
  Serial.print(F(", firmware "));
  Serial.print(FIRMWARE_MAJOR);
  Serial.print('.');
  Serial.print(FIRMWARE_MINOR);
  Serial.print('.');
  Serial.println(FIRMWARE_PATCH);

  // The CAN bootloader clears nBOOT_SEL before it starts this image.
  if (!mcan::bootFromPin()) Serial.println(F("Warning: nBOOT_SEL is set; USB can't reach the ROM bootloader"));

  mcan::maestroPinsBegin();
  gUartConfig.begin(mcan::kDefaultBaud, punder_can::serial::kFormat8N1);

  const uint8_t *uniqueId = (const uint8_t *)UID_BASE;
  uint32_t hash = mcan::chipHash(uniqueId);
  gSettingsStatus = mcan::decodeSettings((const uint8_t *)mcan::kSettingsAddress, mcan::kSettingsSize, &gSettings);
  if (!gSettings.label[0]) mcan::defaultLabel(gSettings.label, kModel, hash);

  if (!gBus.begin()) Serial.println(F("CAN controller failed to start"));

  punder_can::Identity id = punder_can::identityFrom(kAppDesc, HW_MINOR_MIN);
  memcpy(id.uniqueId, uniqueId, mcan::kUniqueIdSize);
  gNode.setIdentity(id);
  if (!gBridge.attach(gNode) || !gBridge.add(gPort)) Serial.println(F("Serial bridge setup failed"));
  if (!gUpdatee.attach(gNode, gHandoff)) Serial.println(F("Firmware update setup failed"));
  if (!gCommands.attach(gNode, onCommand, nullptr)) Serial.println(F("Text command setup failed"));
  gPort.setInfo(punder_can::serial::kProfileMaestro, gSettings.label);  // what GetPortInfo reports
  gJoiner.begin(hash, gIdLog.load(), gSettings.fixedNodeId, millis());
  printStatus(millis());
}

void loop() {
  uint32_t now = millis();
  mcan::watchdogFeed();

  gBus.service(now);
  CanardCANFrame f;
  while (gBus.receive(&f)) {
    gJoiner.onFrame(f);
    gNode.onFrame(f, now);
  }
  gJoiner.tick(now);
  gPump.service(now);
  gBridge.tick(now);
  gUpdatee.tick(now);

  mcan::maestroHoldReset(gMaestroReset.hold(now));
  gMaestro.sample(mcan::maestroErrHigh(), mcan::maestroTxHigh(), now);
  gNode.setHealth(mcan::boardHealth(gBus.offBus(), mcan::settingsUsable(gSettingsStatus), gMaestro.ok(),
                                    gWatchdogReset, now));
  gNode.tick(now);

  uint8_t settled = gJoiner.settledId(now);
  if (settled && settled != gSaveTried) {
    gSaveTried = settled;
    if (!gIdLog.save(settled)) Serial.println(F("Couldn't save the node ID"));
  }

  // Status over USB: every 10 s, and at once for any key.
  bool asked = false;
  while (Serial.available() > 0) {
    Serial.read();
    asked = true;
  }
  if (asked || now - gLastStatusMs >= kStatusPeriodMs) {
    gLastStatusMs = now;
    printStatus(now);
  }
}
