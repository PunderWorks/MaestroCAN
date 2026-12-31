// main.cpp
// MaestroCAN: puts a Pololu Maestro on the PunderWorks CAN bus. For now it
// joins the bus with a node ID of its own and reports itself; carrying the
// Maestro's serial bytes over CAN comes next. This file only wires the parts
// together: the logic is in src/core (tested natively) and PunderCAN, the
// hardware access in src/hw.
#include <Arduino.h>
#include <punder_can/app_descriptor.h>
#include <punder_can/static_node.h>
#include <string.h>

#include "core/chip_id.h"
#include "core/health.h"
#include "core/maestro_model.h"
#include "core/memory_map.h"
#include "core/node_id_log.h"
#include "core/node_joiner.h"
#include "core/settings.h"
#include "core/status_line.h"
#include "hw/fdcan_bus.h"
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
mcan::Settings gSettings;
mcan::SettingsStatus gSettingsStatus = mcan::SettingsStatus::kBlank;
uint8_t gSaveTried = 0;  // the last ID given to gIdLog, so a failing flash is tried once per ID
uint32_t gLastStatusMs = 0;
bool gWatchdogReset = false;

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
  s.settings = mcan::settingsStatusName(gSettingsStatus);
  s.watchdogReset = gWatchdogReset;
  char line[256];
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

  const uint8_t *uniqueId = (const uint8_t *)UID_BASE;
  uint32_t hash = mcan::chipHash(uniqueId);
  gSettingsStatus = mcan::decodeSettings((const uint8_t *)mcan::kSettingsAddress, mcan::kSettingsSize, &gSettings);
  if (!gSettings.label[0]) mcan::defaultLabel(gSettings.label, kModel, hash);

  if (!gBus.begin()) Serial.println(F("CAN controller failed to start"));

  punder_can::Identity id = punder_can::identityFrom(kAppDesc, HW_MINOR_MIN);
  memcpy(id.uniqueId, uniqueId, mcan::kUniqueIdSize);
  gNode.setIdentity(id);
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
  gNode.setHealth(mcan::boardHealth(gBus.offBus(), mcan::settingsUsable(gSettingsStatus), gWatchdogReset, now));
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
