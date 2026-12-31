// boot_plan.h
// What the CAN bootloader does at reset, from the two things it reads: the
// handoff record in RAM and the application in flash. The decision itself is
// PunderCAN's bootDecision().
#pragma once

#include <stdint.h>

#include <punder_can/handoff.h>
#include <punder_can/image_check.h>
#include <punder_can/updatee.h>

namespace mcan {

struct BootPlan {
  punder_can::BootAction action = punder_can::BootAction::kMaintenance;
  punder_can::HandoffRecord handoff = {};  // valid when action is kUpdate
  punder_can::ImageCheck::Status app = punder_can::ImageCheck::Status::kNoDescriptor;
};

// Takes (and so clears) the handoff record in `handoffArea` and checks the
// application in `appRegion` (`appSize` bytes).
BootPlan planBoot(void *handoffArea, const uint8_t *appRegion, uint32_t appSize);

// After an update fails, the bootloader goes back to the application if it
// is still intact (the update failed before erasing anything), once the
// failure has shown as a health warning for Updatee::kWarningMs. Otherwise
// it stays on the bus in maintenance mode, waiting for a good image. `app`
// is the application's check made after the failure, not the one at reset:
// the update may have erased it since.
bool restartIntoApp(const punder_can::Updatee &updatee, punder_can::ImageCheck::Status app, uint32_t failedAtMs,
                    uint32_t nowMs);

}  // namespace mcan
