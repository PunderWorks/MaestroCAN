// node_joiner.cpp -- see node_joiner.h.
#include "core/node_joiner.h"

#include <uavcan.protocol.NodeStatus.h>

#include "core/chip_id.h"

namespace mcan {

using punder_can::node_ids::isMaestro;
using punder_can::node_ids::kMaestroMin;
using State = punder_can::Node::State;

namespace {

uint8_t sourceOf(const CanardCANFrame &f) { return (uint8_t)(f.id & 0x7F); }

// A NodeStatus is one frame: 7 bytes and the tail. The mark is the last two
// bytes before the tail.
bool isNodeStatus(const CanardCANFrame &f) {
  bool service = (f.id & 0x80) != 0;
  return !service && ((f.id >> 8) & 0xFFFF) == UAVCAN_PROTOCOL_NODESTATUS_ID && f.data_len == 8;
}
uint16_t markOf(const CanardCANFrame &f) { return (uint16_t)(f.data[5] | (f.data[6] << 8)); }

}  // namespace

void NodeJoiner::begin(uint32_t chipHash, uint8_t savedId, uint8_t fixedId, uint32_t nowMs, bool returning) {
  fRandom = chipHash ? chipHash : 1;
  fMark = boardMark(chipHash);
  fNode.setVendorStatus(fMark);
  fFixed = isMaestro(fixedId);
  bool known = true;
  if (fFixed) {
    fId = fixedId;
  } else if (isMaestro(savedId)) {
    fId = savedId;
  } else {
    fId = (uint8_t)(kMaestroMin + chipHash % kBlock);
    known = false;
  }
  wait(kNewBoardWaitMs, nowMs);
  if (known) fWaitMs = returning ? 0 : random(kKnownWaitMs + 1);
}

void NodeJoiner::onFrame(const CanardCANFrame &f) {
  if (!(f.id & CANARD_CAN_FRAME_EFF)) return;
  uint8_t source = sourceOf(f);
  if (!isMaestro(source)) return;
  if (fRunning && source == fId) {
    // Before we are online the node itself takes any NodeStatus as a
    // conflict. After, ours can come back through a bridge: only another
    // board's mark counts.
    if (isNodeStatus(f) && online() && markOf(f) != fMark) fTwin = true;
    return;
  }
  fHeard |= 1u << (source - kMaestroMin);
}

void NodeJoiner::tick(uint32_t nowMs) {
  if (fRunning) {
    if (fTwin || fNode.state() == State::kIdConflict) {
      leave(nowMs);
    } else if (online() && !fWasOnline) {
      fWasOnline = true;
      fOnlineMs = nowMs;
    }
    return;
  }
  if ((uint32_t)(nowMs - fWaitStartMs) < fWaitMs) return;
  // Someone may have been heard on this ID during the wait.
  if (!fFixed && heard(fId)) moveToFreeId();
  fTwin = false;
  fWasOnline = false;
  fRunning = fNode.start(fId, &fBus, nowMs);
}

uint8_t NodeJoiner::settledId(uint32_t nowMs) const {
  if (fFixed || fTwin || !fWasOnline || !online()) return 0;
  return (uint32_t)(nowMs - fOnlineMs) >= kSettleMs ? fId : 0;
}

void NodeJoiner::leave(uint32_t nowMs) {
  fNode.stop();
  fRunning = false;
  fConflicts++;
  if (fFixed) {
    wait(kRetryWaitMs, nowMs);
    return;
  }
  fHeard |= 1u << (fId - kMaestroMin);
  if (moveToFreeId()) {
    wait(0, nowMs);
    return;
  }
  // Every ID is taken, or was: some of those boards may have gone. Start
  // the list again and retry later.
  fHeard = 0;
  wait(kRetryWaitMs, nowMs);
}

bool NodeJoiner::heard(uint8_t id) const { return (fHeard >> (id - kMaestroMin)) & 1u; }

bool NodeJoiner::moveToFreeId() {
  uint8_t free[kBlock];
  uint8_t n = 0;
  for (uint8_t i = 0; i < kBlock; i++) {
    if (!heard((uint8_t)(kMaestroMin + i))) free[n++] = (uint8_t)(kMaestroMin + i);
  }
  if (!n) return false;
  fId = free[random(n)];
  return true;
}

void NodeJoiner::wait(uint32_t extraMs, uint32_t nowMs) {
  fWaitStartMs = nowMs;
  fWaitMs = extraMs + random(kMaxWaitMs + 1);
}

// xorshift32. It is seeded from the chip's ID, so boards differ.
uint32_t NodeJoiner::random(uint32_t below) {
  fRandom ^= fRandom << 13;
  fRandom ^= fRandom >> 17;
  fRandom ^= fRandom << 5;
  return fRandom % below;
}

}  // namespace mcan
