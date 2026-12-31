// bootloader/main.cpp
// MaestroCAN's CAN bootloader: 32 KB at 0x08000000, run on every reset
// (PunderCAN docs/design.md, "STM32 bridge CAN bootloader"). It
//
//  - clears nBOOT_SEL the first time it runs (hw/boot_select.h);
//  - with no handoff record and a good application, starts it at once;
//  - with a handoff record, joins the bus with the board's own node ID and
//    pulls the new image from the node that asked for it into the application
//    region (core/app_flash_sink.h), then resets into it;
//  - with no good application, stays on the bus in maintenance mode and
//    accepts BeginFirmwareUpdate itself, so an update cut short can be run
//    again from Amidala. The ROM bootloader, over USB, stays the last resort.
//
// It is built for one Maestro size, like the application: it carries that
// size's node name, so it refuses an image for another. It reports software
// version 0.0, so Amidala never takes it for the application. Wiring only: the
// decisions are in core/ and PunderCAN's Updatee.
#include <Arduino.h>
#include <punder_can/static_node.h>
#include <punder_can/updatee.h>
#include <string.h>
#include <uavcan.protocol.NodeStatus.h>

#include "core/app_flash_sink.h"
#include "core/boot_plan.h"
#include "core/chip_id.h"
#include "core/health.h"
#include "core/maestro_model.h"
#include "core/memory_map.h"
#include "core/node_id_log.h"
#include "core/node_joiner.h"
#include "core/settings.h"
#include "hw/boot_select.h"
#include "hw/fdcan_bus.h"
#include "hw/start_app.h"
#include "hw/stm32_flash.h"
#include "hw/watchdog.h"
#include "version.h"

namespace {

void resetChip(void *) { NVIC_SystemReset(); }

mcan::FdcanBus gBus;
mcan::Stm32Flash gFlash;
mcan::AppFlashSink gSink(gFlash, (const uint8_t *)mcan::kAppAddress, resetChip, nullptr);
punder_can::SmallNode gNode;
mcan::NodeJoiner gJoiner(gNode, gBus);
punder_can::Updatee gUpdatee;
punder_can::ImageCheck::Status gAppAfterFailure = punder_can::ImageCheck::Status::kNoDescriptor;
punder_can::Updatee::Result gLastResult = punder_can::Updatee::Result::kNone;
uint32_t gFailedAtMs = 0;

}  // namespace

void setup() {
  mcan::ensureBootFromPin();  // resets once if nBOOT_SEL was still set

  mcan::BootPlan plan = mcan::planBoot((void *)mcan::kHandoffAddress, (const uint8_t *)mcan::kAppAddress, mcan::kAppSize);
  if (plan.action == punder_can::BootAction::kRunApp) mcan::startApp();

  // Staying on the bus: the watchdog covers the update too. (On the way to
  // the application it stays off; the application starts its own.) The reset
  // flags are left for the application to read.
  mcan::watchdogStart(mcan::kWatchdogSetting);
  gBus.begin();

  const uint8_t *uniqueId = (const uint8_t *)UID_BASE;
  punder_can::Identity id;
  id.name = MCAN_NODE_NAME;
  id.vcsCommit = MCAN_VCS_COMMIT;
  id.hwMajor = HW_MAJOR;
  id.hwMinor = HW_MINOR_MIN;
  memcpy(id.uniqueId, uniqueId, mcan::kUniqueIdSize);
  gNode.setIdentity(id);
  gNode.setMode(UAVCAN_PROTOCOL_NODESTATUS_MODE_MAINTENANCE);
  if (plan.action == punder_can::BootAction::kMaintenance) {
    gNode.setHealth(UAVCAN_PROTOCOL_NODESTATUS_HEALTH_WARNING);
  }
  gUpdatee.attach(gNode, gSink);

  // The same ID as the application: the builder's, or the saved one.
  mcan::Settings settings;
  mcan::decodeSettings((const uint8_t *)mcan::kSettingsAddress, mcan::kSettingsSize, &settings);
  mcan::NodeIdLog idLog(gFlash, (const uint8_t *)mcan::kNodeIdLogAddress, mcan::kFlashPageSize, mcan::kNodeIdLogAddress,
                        mcan::kNodeIdLogPage);
  bool update = plan.action == punder_can::BootAction::kUpdate;
  uint32_t now = millis();
  gJoiner.begin(mcan::chipHash(uniqueId), idLog.load(), settings.fixedNodeId, now, true);
  gJoiner.tick(now);  // starts the node at once, unless it has no ID yet
  if (update) gUpdatee.startFrom(plan.handoff.source, plan.handoff.path, plan.handoff.pathLen);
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
  gUpdatee.tick(now);
  gNode.tick(now);

  // A failed update: note when, and whether the old application survived.
  if (gUpdatee.lastResult() != gLastResult) {
    gLastResult = gUpdatee.lastResult();
    gFailedAtMs = now;
    gAppAfterFailure = punder_can::checkImage((const uint8_t *)mcan::kAppAddress, mcan::kAppSize).status;
  }
  if (mcan::restartIntoApp(gUpdatee, gAppAfterFailure, gFailedAtMs, now)) NVIC_SystemReset();
}
