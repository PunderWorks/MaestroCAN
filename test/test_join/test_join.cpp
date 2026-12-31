// NodeJoiner on a simulated CAN bus: several boards, each with its own chip,
// sharing one bus the way they do in a droid.
#include <string.h>
#include <unity.h>

#include <deque>
#include <memory>
#include <set>
#include <vector>

#include <punder_can/node_ids.h>
#include <punder_can/static_node.h>
#include <uavcan.protocol.NodeStatus.h>

#include "core/chip_id.h"
#include "core/node_joiner.h"

using namespace mcan;
using punder_can::node_ids::isMaestro;

void setUp() {}
void tearDown() {}

namespace {

struct Bus;

struct Board : punder_can::CanBus {
  Bus &bus;
  punder_can::BridgeNode node;
  NodeJoiner joiner;
  uint32_t hash;
  uint8_t saved;
  uint8_t fixed;
  uint32_t onAt;
  bool on = false;
  bool plugged = true;  // connected to the bus

  Board(Bus &b, uint32_t hash, uint8_t saved, uint8_t fixed, uint32_t onAt)
      : bus(b), joiner(node, *this), hash(hash), saved(saved), fixed(fixed), onAt(onAt) {}
  bool send(const CanardCANFrame &f) override;
  bool online() const { return joiner.online(); }
};

struct Bus {
  std::vector<std::unique_ptr<Board>> boards;
  std::deque<std::pair<Board *, CanardCANFrame>> queue;
  uint32_t now = 0;

  Board &add(uint32_t hash, uint8_t saved = 0, uint8_t fixed = 0, uint32_t onAt = 0) {
    boards.emplace_back(new Board(*this, hash, saved, fixed, onAt));
    return *boards.back();
  }
  void deliver(const Board *from, const CanardCANFrame &f) {
    for (auto &b : boards) {
      if (b.get() == from || !b->on || !b->plugged) continue;
      b->joiner.onFrame(f);
      b->node.onFrame(f, now);
    }
  }
  // Runs every board's loop, as main.cpp does, until `untilMs`.
  void run(uint32_t untilMs) {
    for (; now < untilMs; now += 10) {
      for (auto &b : boards) {
        if (!b->on && now >= b->onAt) {
          b->on = true;
          b->joiner.begin(b->hash, b->saved, b->fixed, now);
        }
        if (!b->on) continue;
        b->joiner.tick(now);
        b->node.tick(now);
      }
      while (!queue.empty()) {
        auto q = queue.front();
        queue.pop_front();
        deliver(q.first, q.second);
      }
    }
  }
  // Every board is online, on an ID in the block that no other board has.
  bool settled() const {
    std::set<uint8_t> ids;
    for (auto &b : boards) {
      if (!b->online() || !isMaestro(b->joiner.id())) return false;
      ids.insert(b->joiner.id());
    }
    return ids.size() == boards.size();
  }
};

bool Board::send(const CanardCANFrame &f) {
  if (plugged) bus.queue.push_back({this, f});
  return true;
}

// Some other device's NodeStatus.
CanardCANFrame statusFrom(uint8_t source, uint32_t uptimeS, uint16_t vendor) {
  uavcan_protocol_NodeStatus msg;
  memset(&msg, 0, sizeof(msg));
  msg.uptime_sec = uptimeS;
  msg.vendor_specific_status_code = vendor;
  CanardCANFrame f;
  memset(&f, 0, sizeof(f));
  uint32_t len = uavcan_protocol_NodeStatus_encode(&msg, f.data);
  f.data[len] = 0xC0;
  f.data_len = (uint8_t)(len + 1);
  f.id = (24u << 24) | ((uint32_t)UAVCAN_PROTOCOL_NODESTATUS_ID << 8) | source | CANARD_CAN_FRAME_EFF;
  return f;
}

// Well-mixed chip hashes for a seed.
uint32_t hashOf(uint32_t n) {
  uint8_t uid[kUniqueIdSize] = {(uint8_t)n, (uint8_t)(n >> 8), 7, 0, 5, 80, 75, 53, 51, 32, 56, 32};
  return chipHash(uid);
}

}  // namespace

void test_a_new_board_joins_with_an_id_from_its_chip() {
  Bus bus;
  Board &b = bus.add(0x7F3A0007);
  bus.run(5000);
  TEST_ASSERT_TRUE(b.online());
  TEST_ASSERT_EQUAL_UINT8(100 + 0x7F3A0007u % 20, b.joiner.id());
  TEST_ASSERT_EQUAL_UINT32(0, b.joiner.conflicts());
}

void test_a_saved_id_is_used_again() {
  Bus bus;
  Board &b = bus.add(1, 113);
  bus.run(3000);
  TEST_ASSERT_TRUE(b.online());
  TEST_ASSERT_EQUAL_UINT8(113, b.joiner.id());
}

void test_a_saved_id_outside_the_block_is_ignored() {
  Bus bus;
  Board &b = bus.add(3, 75, 130);
  bus.run(5000);
  TEST_ASSERT_FALSE(b.joiner.fixed());
  TEST_ASSERT_EQUAL_UINT8(103, b.joiner.id());
}

void test_the_id_is_saved_only_once_it_has_settled() {
  Bus bus;
  Board &b = bus.add(1, 113);
  bus.run(3000);
  TEST_ASSERT_TRUE(b.online());
  TEST_ASSERT_EQUAL_UINT8(0, b.joiner.settledId(bus.now));
  bus.run(6000);
  TEST_ASSERT_EQUAL_UINT8(113, b.joiner.settledId(bus.now));
}

void test_a_newcomer_moves_and_the_running_board_keeps_its_id() {
  Bus bus;
  Board &first = bus.add(5);
  Board &second = bus.add(25, 0, 0, 20000);  // the same starting ID, 105
  bus.run(40000);
  TEST_ASSERT_TRUE(bus.settled());
  TEST_ASSERT_EQUAL_UINT8(105, first.joiner.id());
  TEST_ASSERT_EQUAL_UINT32(0, first.joiner.conflicts());
  TEST_ASSERT_NOT_EQUAL(105, second.joiner.id());
}

void test_a_new_board_never_takes_a_saved_id_when_powered_on_together() {
  for (uint32_t seed = 1; seed <= 200; seed++) {
    Bus bus;
    uint32_t hash = hashOf(seed);
    Board &fresh = bus.add(hash);
    Board &saved = bus.add(hashOf(seed + 1000), (uint8_t)(100 + hash % 20));
    bus.run(10000);
    TEST_ASSERT_TRUE(bus.settled());
    TEST_ASSERT_EQUAL_UINT8(100 + hash % 20, saved.joiner.id());
    TEST_ASSERT_NOT_EQUAL(saved.joiner.id(), fresh.joiner.id());
  }
}

void test_boards_that_share_an_id_unnoticed_find_out_by_their_marks() {
  // Two boards with nearly the same uptime, joined only after both are
  // online: PunderCAN's uptime check can't tell them apart.
  Bus bus;
  Board &a = bus.add(hashOf(1), 110);
  Board &b = bus.add(hashOf(2), 110);
  b.plugged = false;
  bus.run(3000);
  TEST_ASSERT_TRUE(a.online() && b.online());
  b.plugged = true;
  bus.run(20000);
  TEST_ASSERT_TRUE(bus.settled());
  TEST_ASSERT_TRUE(a.joiner.conflicts() + b.joiner.conflicts() > 0);
}

void test_an_echo_of_our_own_status_is_not_another_board() {
  Bus bus;
  Board &b = bus.add(0x1234ABCD, 110);
  bus.run(4000);
  bus.deliver(nullptr, statusFrom(110, b.node.uptimeS(), boardMark(0x1234ABCD)));
  bus.run(8000);
  TEST_ASSERT_EQUAL_UINT32(0, b.joiner.conflicts());
  TEST_ASSERT_EQUAL_UINT8(110, b.joiner.id());
}

void test_ids_heard_while_waiting_are_skipped() {
  Bus bus;
  Board &b = bus.add(1, 110);
  bus.run(10);
  bus.deliver(nullptr, statusFrom(110, 500, 0));
  bus.run(5000);
  TEST_ASSERT_TRUE(b.online());
  TEST_ASSERT_NOT_EQUAL(110, b.joiner.id());
  TEST_ASSERT_EQUAL_UINT32(0, b.joiner.conflicts());
}

void test_other_nodes_and_standard_frames_are_not_counted() {
  Bus bus;
  Board &b = bus.add(1, 110);
  bus.run(10);
  bus.deliver(nullptr, statusFrom(10, 500, 0));
  CanardCANFrame standard = statusFrom(110, 500, 0);
  standard.id &= ~CANARD_CAN_FRAME_EFF;
  bus.deliver(nullptr, standard);
  bus.run(5000);
  TEST_ASSERT_EQUAL_UINT8(110, b.joiner.id());
}

void test_a_fixed_id_beats_the_saved_one_and_is_never_saved() {
  Bus bus;
  Board &b = bus.add(1, 110, 117);
  bus.run(10000);
  TEST_ASSERT_TRUE(b.online());
  TEST_ASSERT_TRUE(b.joiner.fixed());
  TEST_ASSERT_EQUAL_UINT8(117, b.joiner.id());
  TEST_ASSERT_EQUAL_UINT8(0, b.joiner.settledId(bus.now));
}

void test_a_fixed_id_in_use_waits_for_it_and_never_moves() {
  Bus bus;
  Board &other = bus.add(1, 117);
  Board &b = bus.add(2, 0, 117, 10000);
  bus.run(40000);
  TEST_ASSERT_FALSE(b.online());
  TEST_ASSERT_EQUAL_UINT8(117, b.joiner.id());
  TEST_ASSERT_TRUE(b.joiner.conflicts() > 1);
  TEST_ASSERT_EQUAL_UINT32(0, other.joiner.conflicts());
  other.plugged = false;
  bus.run(60000);
  TEST_ASSERT_TRUE(b.online());
  TEST_ASSERT_EQUAL_UINT8(117, b.joiner.id());
}

void test_a_full_block_of_boards_powered_on_together_all_get_their_own_id() {
  for (uint32_t seed = 0; seed < 25; seed++) {
    Bus bus;
    for (uint32_t i = 0; i < 20; i++) bus.add(hashOf(seed * 100 + i));
    bus.run(90000);
    TEST_ASSERT_TRUE(bus.settled());
  }
}

void test_one_board_too_many_stays_off_until_an_id_is_free() {
  Bus bus;
  for (uint32_t i = 0; i < 20; i++) bus.add(hashOf(i), (uint8_t)(100 + i));
  Board &extra = bus.add(hashOf(99), 0, 0, 10000);
  bus.run(60000);
  TEST_ASSERT_FALSE(extra.online());
  for (uint32_t i = 0; i < 20; i++) {
    TEST_ASSERT_TRUE(bus.boards[i]->online());
    TEST_ASSERT_EQUAL_UINT32(0, bus.boards[i]->joiner.conflicts());
  }
  bus.boards[8]->plugged = false;
  bus.run(180000);
  TEST_ASSERT_TRUE(extra.online());
  TEST_ASSERT_EQUAL_UINT8(108, extra.joiner.id());
}

void test_a_board_with_an_id_is_back_within_two_seconds() {
  // Slower, and Amidala may never ask it again who it is (node_joiner.h).
  for (uint32_t seed = 1; seed <= 100; seed++) {
    Bus bus;
    Board &b = bus.add(hashOf(seed), 110);
    bus.run(1950);
    TEST_ASSERT_TRUE(b.online());
  }
}

void test_returning_for_an_update_skips_the_wait_only_with_an_id() {
  Bus bus;
  Board &b = bus.add(1, 110);
  b.on = true;
  b.joiner.begin(b.hash, 110, 0, 0, true);
  b.joiner.tick(0);
  TEST_ASSERT_EQUAL_UINT8(110, b.node.nodeId());
  Board &fresh = bus.add(2);
  fresh.on = true;
  fresh.joiner.begin(fresh.hash, 0, 0, 0, true);
  fresh.joiner.tick(0);
  TEST_ASSERT_EQUAL_UINT8(0, fresh.node.nodeId());
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_a_new_board_joins_with_an_id_from_its_chip);
  RUN_TEST(test_a_saved_id_is_used_again);
  RUN_TEST(test_a_saved_id_outside_the_block_is_ignored);
  RUN_TEST(test_the_id_is_saved_only_once_it_has_settled);
  RUN_TEST(test_a_newcomer_moves_and_the_running_board_keeps_its_id);
  RUN_TEST(test_a_new_board_never_takes_a_saved_id_when_powered_on_together);
  RUN_TEST(test_boards_that_share_an_id_unnoticed_find_out_by_their_marks);
  RUN_TEST(test_an_echo_of_our_own_status_is_not_another_board);
  RUN_TEST(test_ids_heard_while_waiting_are_skipped);
  RUN_TEST(test_other_nodes_and_standard_frames_are_not_counted);
  RUN_TEST(test_a_fixed_id_beats_the_saved_one_and_is_never_saved);
  RUN_TEST(test_a_fixed_id_in_use_waits_for_it_and_never_moves);
  RUN_TEST(test_a_full_block_of_boards_powered_on_together_all_get_their_own_id);
  RUN_TEST(test_one_board_too_many_stays_off_until_an_id_is_free);
  RUN_TEST(test_returning_for_an_update_skips_the_wait_only_with_an_id);
  RUN_TEST(test_a_board_with_an_id_is_back_within_two_seconds);
  return UNITY_END();
}
