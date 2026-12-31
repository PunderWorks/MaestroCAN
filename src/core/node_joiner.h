// node_joiner.h
// Gets the board onto the bus with a node ID nobody else is using, and keeps
// it that way. A droid can have several MaestroCANs running identical
// firmware, so each picks its own ID in 100-119 (PunderCAN docs/design.md,
// "MaestroCAN node IDs").
//
//  - It starts from the saved ID, or on a first boot from one made from the
//    chip's unique ID.
//  - It waits a random time (longer on a first boot, so that when the droid
//    is switched on a new board can't take the ID another has saved), then PunderCAN's Node listens for 1.5 s. If
//    another board has the ID, this one picks a free one and tries again. A
//    board already running keeps its ID; the newcomer moves.
//  - Once online, it watches for another board with the same ID. PunderCAN
//    tells the two apart by uptime, which fails for boards powered on
//    together. So each board puts a mark made from its chip ID in its
//    NodeStatus (boardMark()), and a status with our ID and another mark is
//    another board.
//  - An ID the builder fixed is never changed: on a conflict the board stays
//    off the bus and keeps trying.
#pragma once

#include <stdint.h>

#include <canard.h>
#include <punder_can/node.h>
#include <punder_can/node_ids.h>

namespace mcan {

class NodeJoiner {
public:
  // The first wait of a board that has an ID is 0 to kKnownWaitMs. It is short
  // because Amidala's node asks a returning board who it is three times, a
  // second apart, and may not notice a restart shorter than 3 s: with the
  // 1.5 s of listening, the board must answer before the third.
  static constexpr uint32_t kKnownWaitMs = 400;
  // The wait before other tries: 0 to kMaxWaitMs, plus kRetryWaitMs when there
  // is nothing better to try than the ID that just failed.
  static constexpr uint32_t kMaxWaitMs = 1000;
  static constexpr uint32_t kRetryWaitMs = 5000;
  // Added to a board's first wait when it has no saved or fixed ID.
  static constexpr uint32_t kNewBoardWaitMs = 1500;
  // Online this long without a conflict, the ID is worth saving. Two boards
  // on one ID hear each other's NodeStatus within 1 s.
  static constexpr uint32_t kSettleMs = 3000;

  NodeJoiner(punder_can::Node &node, punder_can::CanBus &bus) : fNode(node), fBus(bus) {}

  // `savedId` is the ID from the last run, `fixedId` the builder's; 0 for
  // none. Sets the node's vendor status to the board's mark. With `returning`
  // a board that has an ID skips the first wait: the bootloader, which takes
  // over from an application that was on the bus with that ID just now.
  void begin(uint32_t chipHash, uint8_t savedId, uint8_t fixedId, uint32_t nowMs, bool returning = false);

  // Every received frame, before Node::onFrame().
  void onFrame(const CanardCANFrame &frame);
  // Every loop, before Node::tick().
  void tick(uint32_t nowMs);

  // The ID in use, or being tried.
  uint8_t id() const { return fId; }
  bool fixed() const { return fFixed; }
  bool online() const { return fRunning && fNode.state() == punder_can::Node::State::kOnline; }
  // The ID to save: ours, once it has settled. 0 until then, and always for a
  // fixed ID.
  uint8_t settledId(uint32_t nowMs) const;
  uint32_t conflicts() const { return fConflicts; }

private:
  static constexpr uint8_t kBlock = punder_can::node_ids::kMaestroMax - punder_can::node_ids::kMaestroMin + 1;
  static_assert(kBlock <= 32, "fHeard is 32 bits");

  uint32_t random(uint32_t below);
  void wait(uint32_t extraMs, uint32_t nowMs);
  bool heard(uint8_t id) const;
  // Moves to a random ID nobody has been heard using. False when there is none.
  bool moveToFreeId();
  void leave(uint32_t nowMs);

  punder_can::Node &fNode;
  punder_can::CanBus &fBus;
  uint32_t fRandom = 1;
  uint32_t fHeard = 0;  // bit n: another board uses kMaestroMin + n
  uint32_t fWaitStartMs = 0;
  uint32_t fWaitMs = 0;
  uint32_t fOnlineMs = 0;
  uint32_t fConflicts = 0;
  uint16_t fMark = 0;
  uint8_t fId = 0;
  bool fFixed = false;
  bool fRunning = false;    // the node is started; otherwise waiting to
  bool fWasOnline = false;
  bool fTwin = false;       // heard our ID with another board's mark
};

}  // namespace mcan
