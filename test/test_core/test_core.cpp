// Unit tests for the hardware-agnostic core: Maestro models, chip-derived
// values, settings, the node ID log, CAN timing, the RX frame ring, health
// and the status line. test_join covers getting onto the bus.
#include <string.h>
#include <unity.h>

#include <set>
#include <string>

#include <punder_can/app_descriptor.h>
#include <punder_can/image_check.h>
#include <punder_can/node_ids.h>

#include "core/can_timing.h"
#include "core/chip_id.h"
#include "core/frame_ring.h"
#include "core/health.h"
#include "core/maestro_lines.h"
#include "core/maestro_model.h"
#include "core/memory_map.h"
#include "core/node_id_log.h"
#include "core/settings.h"
#include "core/status_line.h"
#include "core/uart_config.h"

using namespace mcan;
using State = punder_can::ControllerStatus::State;

void setUp() {}
void tearDown() {}

// ---- Maestro models ----

void test_node_names_are_the_agreed_ones() {
  // Amidala will look for these, and updates match on them: they never change.
  TEST_ASSERT_EQUAL_STRING("com.punderworks.maestrocan.micro6", modelFor(6)->nodeName);
  TEST_ASSERT_EQUAL_STRING("com.punderworks.maestrocan.mini12", modelFor(12)->nodeName);
  TEST_ASSERT_EQUAL_STRING("com.punderworks.maestrocan.mini18", modelFor(18)->nodeName);
  TEST_ASSERT_EQUAL_STRING("com.punderworks.maestrocan.mini24", modelFor(24)->nodeName);
  for (const MaestroModel &m : kModels) {
    TEST_ASSERT_TRUE(strlen(m.nodeName) < punder_can::AppDescriptor::kBoardLen);
  }
}

void test_other_channel_counts_have_no_model() {
  TEST_ASSERT_NULL(modelFor(0));
  TEST_ASSERT_NULL(modelFor(8));
}

// ---- Chip-derived values ----

void test_chip_hash_differs_between_neighbouring_chips() {
  uint8_t a[kUniqueIdSize] = {0x31, 0x00, 0x22, 0x00, 0x05, 0x50, 0x4B, 0x35, 0x33, 0x20, 0x38, 0x20};
  uint8_t b[kUniqueIdSize];
  memcpy(b, a, sizeof(b));
  b[0]++;  // the next die on the wafer
  TEST_ASSERT_EQUAL_HEX32(chipHash(a), chipHash(a));
  TEST_ASSERT_NOT_EQUAL(chipHash(a), chipHash(b));
}

void test_default_label() {
  char label[kLabelMax + 1];
  defaultLabel(label, *modelFor(24), 0x7F3A1234);
  TEST_ASSERT_EQUAL_STRING("maestro24-7F3A", label);
  defaultLabel(label, *modelFor(6), 0x000A0000);
  TEST_ASSERT_EQUAL_STRING("maestro6-000A", label);
}

void test_board_mark_is_never_zero() {
  TEST_ASSERT_EQUAL_HEX16(0x1234, boardMark(0x7F3A1234));
  TEST_ASSERT_EQUAL_HEX16(1, boardMark(0x7F3A0000));
}

// ---- Settings ----

// Encoded with Python's struct and zlib, not by this code.
static const uint8_t kGolden[kSettingsSize] = {
    0x4D, 0x43, 0x4E, 0x53, 0x01, 0x6B, 0x00, 0x00, 0x64, 0x6F, 0x6D, 0x65,
    0x2D, 0x70, 0x61, 0x6E, 0x65, 0x6C, 0x73, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x6E, 0xF3, 0xB4, 0x8A};

static Settings goldenSettings() {
  Settings s;
  s.fixedNodeId = 107;
  strcpy(s.label, "dome-panels");
  return s;
}

static void reseal(uint8_t *rec) {
  uint32_t crc = punder_can::crc32(rec, 44);
  for (int i = 0; i < 4; i++) rec[44 + i] = (uint8_t)(crc >> (8 * i));
}

static SettingsStatus decodeWith(size_t at, uint8_t value) {
  uint8_t rec[kSettingsSize];
  memcpy(rec, kGolden, sizeof(rec));
  rec[at] = value;
  reseal(rec);
  Settings s;
  strcpy(s.label, "before");
  SettingsStatus r = decodeSettings(rec, sizeof(rec), &s);
  if (r != SettingsStatus::kOk) TEST_ASSERT_EQUAL_STRING("before", s.label);  // untouched
  return r;
}

#define ASSERT_STATUS(want, got) TEST_ASSERT_EQUAL_STRING(settingsStatusName(want), settingsStatusName(got))

void test_settings_match_the_golden_bytes() {
  uint8_t rec[kSettingsSize];
  TEST_ASSERT_TRUE(encodeSettings(goldenSettings(), rec, sizeof(rec)));
  TEST_ASSERT_EQUAL_HEX8_ARRAY(kGolden, rec, kSettingsSize);
  Settings s;
  ASSERT_STATUS(SettingsStatus::kOk, decodeSettings(kGolden, sizeof(kGolden), &s));
  TEST_ASSERT_EQUAL_UINT8(107, s.fixedNodeId);
  TEST_ASSERT_EQUAL_STRING("dome-panels", s.label);
}

void test_settings_blank_page_is_normal() {
  uint8_t rec[kSettingsSize];
  memset(rec, 0xFF, sizeof(rec));
  Settings s;
  SettingsStatus r = decodeSettings(rec, sizeof(rec), &s);
  ASSERT_STATUS(SettingsStatus::kBlank, r);
  TEST_ASSERT_TRUE(settingsUsable(r));
  TEST_ASSERT_EQUAL_UINT8(0, s.fixedNodeId);
}

void test_settings_reject_bad_records() {
  Settings s;
  ASSERT_STATUS(SettingsStatus::kBadMagic, decodeSettings(kGolden, kSettingsSize - 1, &s));
  ASSERT_STATUS(SettingsStatus::kBadMagic, decodeWith(0, 'X'));
  ASSERT_STATUS(SettingsStatus::kBadLayout, decodeWith(4, 2));
  uint8_t rec[kSettingsSize];
  memcpy(rec, kGolden, sizeof(rec));
  rec[9] ^= 1;
  ASSERT_STATUS(SettingsStatus::kBadCrc, decodeSettings(rec, sizeof(rec), &s));
  TEST_ASSERT_FALSE(settingsUsable(SettingsStatus::kBadCrc));
}

void test_settings_reject_out_of_range_values() {
  ASSERT_STATUS(SettingsStatus::kOk, decodeWith(5, 0));
  ASSERT_STATUS(SettingsStatus::kOk, decodeWith(5, 119));
  ASSERT_STATUS(SettingsStatus::kBadValue, decodeWith(5, 99));  // DroidCANBridge's block
  ASSERT_STATUS(SettingsStatus::kBadValue, decodeWith(5, 120));
  ASSERT_STATUS(SettingsStatus::kBadValue, decodeWith(8, '\n'));
  ASSERT_STATUS(SettingsStatus::kBadValue, decodeWith(8, 0x80));
  ASSERT_STATUS(SettingsStatus::kBadValue, decodeWith(40, 'x'));  // after the NUL
}

void test_settings_encode_refuses_what_would_not_decode() {
  uint8_t rec[kSettingsSize];
  Settings s = goldenSettings();
  TEST_ASSERT_FALSE(encodeSettings(s, rec, sizeof(rec) - 1));
  s.fixedNodeId = 70;
  TEST_ASSERT_FALSE(encodeSettings(s, rec, sizeof(rec)));
  s = goldenSettings();
  memset(s.label, 'x', sizeof(s.label));  // no NUL
  TEST_ASSERT_FALSE(encodeSettings(s, rec, sizeof(rec)));
}

void test_settings_status_names_differ() {
  std::set<std::string> names;
  for (int i = 0; i <= (int)SettingsStatus::kBadValue; i++) names.insert(settingsStatusName((SettingsStatus)i));
  TEST_ASSERT_EQUAL(6, names.size());
  TEST_ASSERT_EQUAL_STRING("?", settingsStatusName((SettingsStatus)99));
}

// ---- Node ID log ----

// A flash page that behaves like the chip's: programming only works on
// erased bytes, and power can be cut partway through a write.
struct FakeFlash : FlashDriver {
  uint8_t page[kFlashPageSize];
  int erases = 0;
  int programs = 0;
  bool failErase = false;
  bool failProgram = false;
  int tearAfter = -1;  // bytes of the next write that reach the flash

  FakeFlash() { memset(page, 0xFF, sizeof(page)); }
  bool erasePage(uint32_t n) override {
    TEST_ASSERT_EQUAL_UINT32(kNodeIdLogPage, n);
    if (failErase) return false;
    erases++;
    memset(page, 0xFF, sizeof(page));
    return true;
  }
  bool program(uint32_t address, const uint8_t *dword) override {
    TEST_ASSERT_EQUAL_UINT32(0, address % 8);
    TEST_ASSERT_TRUE(address >= kNodeIdLogAddress && address + 8 <= kNodeIdLogAddress + kFlashPageSize);
    if (failProgram) return false;
    uint8_t *at = page + (address - kNodeIdLogAddress);
    for (int i = 0; i < 8; i++) TEST_ASSERT_EQUAL_HEX8(0xFF, at[i]);
    programs++;
    int n = tearAfter >= 0 ? tearAfter : 8;
    memcpy(at, dword, n);
    tearAfter = -1;
    return n == 8;
  }
  NodeIdLog log() { return NodeIdLog(*this, page, sizeof(page), kNodeIdLogAddress, kNodeIdLogPage); }
};

void test_id_log_starts_empty_and_keeps_the_last_id() {
  FakeFlash f;
  TEST_ASSERT_EQUAL_UINT8(0, f.log().load());
  TEST_ASSERT_TRUE(f.log().save(104));
  TEST_ASSERT_EQUAL_UINT8(104, f.log().load());
  TEST_ASSERT_TRUE(f.log().save(119));
  TEST_ASSERT_EQUAL_UINT8(119, f.log().load());
  TEST_ASSERT_EQUAL(0, f.erases);
}

void test_id_log_does_not_rewrite_the_same_id() {
  FakeFlash f;
  f.log().save(104);
  TEST_ASSERT_TRUE(f.log().save(104));
  TEST_ASSERT_EQUAL(1, f.programs);
}

void test_id_log_refuses_ids_outside_the_block() {
  FakeFlash f;
  TEST_ASSERT_FALSE(f.log().save(99));
  TEST_ASSERT_FALSE(f.log().save(120));
  TEST_ASSERT_FALSE(f.log().save(0));
  TEST_ASSERT_EQUAL(0, f.programs);
}

void test_id_log_erases_only_when_full() {
  FakeFlash f;
  for (int i = 0; i < 256; i++) TEST_ASSERT_TRUE(f.log().save((uint8_t)(100 + i % 20)));
  TEST_ASSERT_EQUAL(0, f.erases);
  TEST_ASSERT_TRUE(f.log().save(118));
  TEST_ASSERT_EQUAL(1, f.erases);
  TEST_ASSERT_EQUAL_UINT8(118, f.log().load());
}

void test_id_log_survives_a_power_cut_while_saving() {
  for (int bytes = 0; bytes < 8; bytes++) {
    FakeFlash f;
    f.log().save(104);
    f.tearAfter = bytes;
    TEST_ASSERT_FALSE(f.log().save(111));
    TEST_ASSERT_EQUAL_UINT8(104, f.log().load());
    TEST_ASSERT_TRUE(f.log().save(112));  // goes after the broken record
    TEST_ASSERT_EQUAL_UINT8(112, f.log().load());
  }
}

void test_id_log_reports_a_failing_flash() {
  FakeFlash f;
  f.failProgram = true;
  TEST_ASSERT_FALSE(f.log().save(104));
  memset(f.page, 0, sizeof(f.page));  // full of rubbish
  f.failErase = true;
  TEST_ASSERT_EQUAL_UINT8(0, f.log().load());
  TEST_ASSERT_FALSE(f.log().save(104));
}

// ---- Status line ----

static StatusSnapshot snapshot() {
  StatusSnapshot s;
  s.uptimeS = 42;
  s.model = "Mini Maestro 24";
  s.label = "maestro24-7F3A";
  s.nodeId = 107;
  s.online = true;
  s.conflicts = 1;
  s.busState = "ok";
  s.canClock = "hse";
  s.maestro = "ok";
  s.baud = 9600;
  s.host = 10;
  s.toMaestro = 600;
  s.fromMaestro = 20;
  s.settings = "default";
  return s;
}

void test_status_line() {
  char line[256];
  formatStatus(line, sizeof(line), snapshot());
  TEST_ASSERT_EQUAL_STRING(
      "up 42s | Mini Maestro 24 \"maestro24-7F3A\" | node 107 online, conflicts 1 | bus ok clk hse dropped 0 | "
      "maestro ok 9600 baud, host 10, sent 600 received 20 lost 0 | settings default",
      line);
}

void test_status_line_shows_a_fixed_id_joining_and_a_watchdog_reset() {
  StatusSnapshot s = snapshot();
  s.fixedId = true;
  s.online = false;
  s.watchdogReset = true;
  char line[256];
  formatStatus(line, sizeof(line), s);
  TEST_ASSERT_NOT_NULL(strstr(line, "node 107 (fixed) joining"));
  TEST_ASSERT_NOT_NULL(strstr(line, "| watchdog reset"));
}

void test_status_line_truncates_to_the_buffer() {
  char line[10];
  formatStatus(line, sizeof(line), snapshot());
  TEST_ASSERT_EQUAL_STRING("up 42s | ", line);
}

// ---- CAN timing ----

void test_hsi48_timing_is_1_mbit_at_79_2_percent() {
  const BitTiming &t = kHsi48Plan.timing;
  TEST_ASSERT_EQUAL_UINT32(48000000, kHsi48Plan.clockHz);
  TEST_ASSERT_EQUAL_UINT32(24, quantaPerBit(t));
  TEST_ASSERT_EQUAL_UINT32(1000000, bitRate(kHsi48Plan.clockHz, t));
  TEST_ASSERT_EQUAL_UINT32(792, samplePointPermille(t));
  // Within 1 % of the bus's 80 % (Amidala: 1 + 15 + 4 of 20 quanta).
  TEST_ASSERT_UINT32_WITHIN(10, 800, samplePointPermille(t));
  TEST_ASSERT_TRUE(t.sjw <= t.tseg2);
}

void test_hse_timing_matches_the_bus_exactly() {
  // The 20 MHz crystal gives Amidala's 1 + 15 + 4 quanta, SJW 3, at
  // prescaler 1: 1 Mbit/s at exactly 80 %.
  const BitTiming &t = kHsePlan.timing;
  TEST_ASSERT_EQUAL_UINT32(20000000, kHsePlan.clockHz);
  TEST_ASSERT_EQUAL_UINT16(1, t.prescaler);
  TEST_ASSERT_EQUAL_UINT32(20, quantaPerBit(t));
  TEST_ASSERT_EQUAL_UINT32(1000000, bitRate(kHsePlan.clockHz, t));
  TEST_ASSERT_EQUAL_UINT32(800, samplePointPermille(t));
  TEST_ASSERT_EQUAL_UINT8(3, t.sjw);
  TEST_ASSERT_TRUE(t.sjw <= t.tseg2);
}

void test_clock_plan_uses_the_crystal_only_when_it_runs() {
  TEST_ASSERT_EQUAL((int)CanClock::kHse, (int)canClockPlan(true).source);
  TEST_ASSERT_EQUAL_UINT32(kHseHz, canClockPlan(true).clockHz);
  TEST_ASSERT_EQUAL((int)CanClock::kHsi48, (int)canClockPlan(false).source);
  TEST_ASSERT_EQUAL_UINT32(kHsi48Hz, canClockPlan(false).clockHz);
  // Each plan's timing goes with its own clock: 1 Mbit/s either way.
  TEST_ASSERT_EQUAL_UINT32(1000000, bitRate(canClockPlan(true).clockHz, canClockPlan(true).timing));
  TEST_ASSERT_EQUAL_UINT32(1000000, bitRate(canClockPlan(false).clockHz, canClockPlan(false).timing));
}

void test_hse_start_timeout_allows_for_a_slow_crystal() {
  // DS14720 Table 39: 2 ms typical. Well past that, and short enough that a
  // V1.0 board (no crystal) barely notices it at boot, far inside the 2 s
  // watchdog that is already running.
  TEST_ASSERT_TRUE(kHseStartTimeoutMs >= 10 * 2);
  TEST_ASSERT_TRUE(kHseStartTimeoutMs * 10 <= kWatchdogTimeoutMs);
}

void test_can_clock_names() {
  TEST_ASSERT_EQUAL_STRING("hse", canClockName(CanClock::kHse));
  TEST_ASSERT_EQUAL_STRING("hsi48", canClockName(CanClock::kHsi48));
}

void test_fdcan_state_mapping() {
  TEST_ASSERT_EQUAL((int)State::kRunning, (int)fdcanState(false, false));
  TEST_ASSERT_EQUAL((int)State::kStopped, (int)fdcanState(false, true));
  TEST_ASSERT_EQUAL((int)State::kBusOff, (int)fdcanState(true, true));
  TEST_ASSERT_EQUAL((int)State::kRecovering, (int)fdcanState(true, false));
}

void test_bus_off_recovery_sequence_through_bus_monitor() {
  // The FDCAN's bus-off as the adapter reports it: BusMonitor asks for
  // recovery once, waits while it runs, and counts it when the bus is back.
  punder_can::BusMonitor m;
  punder_can::ControllerStatus s;
  s.state = fdcanState(false, false);
  TEST_ASSERT_EQUAL((int)punder_can::BusMonitor::Action::kNone, (int)m.update(s, 10));
  s.state = fdcanState(true, true);  // the controller went bus-off, set INIT
  TEST_ASSERT_EQUAL((int)punder_can::BusMonitor::Action::kStartRecovery, (int)m.update(s, 20));
  TEST_ASSERT_TRUE(m.offBus());
  s.state = fdcanState(true, false);  // INIT cleared: recovery running
  TEST_ASSERT_EQUAL((int)punder_can::BusMonitor::Action::kNone, (int)m.update(s, 30));
  s.state = fdcanState(false, false);  // back on the bus
  TEST_ASSERT_EQUAL((int)punder_can::BusMonitor::Action::kNone, (int)m.update(s, 40));
  TEST_ASSERT_FALSE(m.offBus());
  TEST_ASSERT_EQUAL_UINT32(1, m.stats().busOff);
}

// ---- Frame ring ----

static CanardCANFrame frame(uint32_t id) {
  CanardCANFrame f;
  memset(&f, 0, sizeof(f));
  f.id = id | CANARD_CAN_FRAME_EFF;
  f.data_len = 1;
  f.data[0] = (uint8_t)id;
  return f;
}

void test_ring_is_fifo() {
  FrameRing<4> r;
  CanardCANFrame out;
  TEST_ASSERT_FALSE(r.pop(&out));
  TEST_ASSERT_TRUE(r.push(frame(1)));
  TEST_ASSERT_TRUE(r.push(frame(2)));
  TEST_ASSERT_EQUAL_UINT8(2, r.size());
  TEST_ASSERT_TRUE(r.pop(&out));
  TEST_ASSERT_EQUAL_UINT8(1, out.data[0]);
  TEST_ASSERT_TRUE(r.pop(&out));
  TEST_ASSERT_EQUAL_UINT8(2, out.data[0]);
  TEST_ASSERT_FALSE(r.pop(&out));
}

void test_ring_full_drops_and_counts() {
  FrameRing<4> r;
  for (uint32_t i = 0; i < 4; i++) TEST_ASSERT_TRUE(r.push(frame(i)));
  TEST_ASSERT_FALSE(r.push(frame(9)));
  TEST_ASSERT_EQUAL_UINT32(1, r.dropped());
  CanardCANFrame out;
  TEST_ASSERT_TRUE(r.pop(&out));
  TEST_ASSERT_EQUAL_UINT8(0, out.data[0]);  // the oldest kept, the newest dropped
}

void test_ring_wraps_its_8_bit_indices() {
  FrameRing<128> r;
  CanardCANFrame out;
  for (uint32_t i = 0; i < 1000; i++) {
    TEST_ASSERT_TRUE(r.push(frame(i & 0xFF)));
    TEST_ASSERT_TRUE(r.pop(&out));
    TEST_ASSERT_EQUAL_UINT8(i & 0xFF, out.data[0]);
  }
  for (uint32_t i = 0; i < 128; i++) TEST_ASSERT_TRUE(r.push(frame(i)));
  TEST_ASSERT_EQUAL_UINT8(128, r.size());
  TEST_ASSERT_FALSE(r.push(frame(0)));
  TEST_ASSERT_EQUAL_UINT32(0 + 1, r.dropped());
}

// ---- Health and watchdog ----

void test_health_is_error_off_the_bus() {
  TEST_ASSERT_EQUAL_UINT8(2, boardHealth(true, true, true, false, 0));
  TEST_ASSERT_EQUAL_UINT8(2, boardHealth(true, false, true, true, 0));
}

void test_health_warns_for_a_minute_after_a_watchdog_reset() {
  TEST_ASSERT_EQUAL_UINT8(1, boardHealth(false, true, true, true, 0));
  TEST_ASSERT_EQUAL_UINT8(1, boardHealth(false, true, true, true, kWatchdogWarningMs - 1));
  TEST_ASSERT_EQUAL_UINT8(0, boardHealth(false, true, true, true, kWatchdogWarningMs));
}

void test_watchdog_setting_fits_the_counter() {
  WatchdogSetting w = watchdogSetting(2000, 32000);
  TEST_ASSERT_EQUAL_UINT8(2, w.prescaler);  // divide by 16: 2000 Hz
  TEST_ASSERT_EQUAL_UINT16(3999, w.reload);
  TEST_ASSERT_EQUAL_UINT32(2000, watchdogTimeoutMs(w, 32000));
  w = watchdogSetting(1, 32000);
  TEST_ASSERT_EQUAL_UINT8(0, w.prescaler);
  TEST_ASSERT_EQUAL_UINT16(7, w.reload);
  w = watchdogSetting(32768, 32000);  // the longest it counts
  TEST_ASSERT_EQUAL_UINT8(6, w.prescaler);
  TEST_ASSERT_EQUAL_UINT16(4095, w.reload);
  w = watchdogSetting(100000, 32000);  // longer: clamped
  TEST_ASSERT_EQUAL_UINT8(6, w.prescaler);
  TEST_ASSERT_EQUAL_UINT16(4095, w.reload);
  w = watchdogSetting(0, 32000);
  TEST_ASSERT_EQUAL_UINT16(0, w.reload);
  for (uint32_t ms = 1; ms <= 32768; ms = ms * 3 + 1) {
    w = watchdogSetting(ms, 32000);
    TEST_ASSERT_TRUE(w.prescaler <= 6 && w.reload <= 4095);
    TEST_ASSERT_TRUE(watchdogTimeoutMs(w, 32000) <= ms);  // never longer than asked
  }
}

void test_health_warns_when_the_maestro_is_off_or_has_an_error() {
  TEST_ASSERT_EQUAL_UINT8(1, boardHealth(false, true, false, false, 0));
  TEST_ASSERT_EQUAL_UINT8(2, boardHealth(true, true, false, false, 0));
}

// ---- The Maestro's lines ----

// Samples every 1 ms from `now` for `ms`; returns the time after.
static uint32_t samples(MaestroMonitor &m, bool err, bool tx, uint32_t now, uint32_t ms) {
  for (uint32_t i = 0; i < ms; i++) m.sample(err, tx, now++);
  return now;
}

void test_maestro_is_off_once_its_line_stays_low() {
  MaestroMonitor m;
  uint32_t t = samples(m, false, true, 0xFFFFFFC0, 200);  // across the clock's wrap
  TEST_ASSERT_TRUE(m.ok());
  t = samples(m, false, false, t, 90);
  TEST_ASSERT_FALSE(m.off());
  t = samples(m, true, false, t, 60);
  TEST_ASSERT_TRUE(m.off());
  TEST_ASSERT_FALSE(m.error());  // a Maestro that is off has no error
  TEST_ASSERT_FALSE(m.ok());
  TEST_ASSERT_EQUAL_STRING("off", m.name());
  samples(m, false, true, t, 60);
  TEST_ASSERT_TRUE(m.ok());
}

void test_a_busy_line_is_not_a_maestro_that_is_off() {
  // Zeros at 1200 baud: 7.5 ms low, 0.8 ms high.
  MaestroMonitor m;
  uint32_t t = 0;
  for (int i = 0; i < 100; i++) {
    t = samples(m, false, false, t, 8);
    t = samples(m, false, true, t, 1);
    TEST_ASSERT_TRUE(m.ok());
  }
  // A few low samples far apart prove nothing.
  MaestroMonitor slow;
  for (int i = 0; i < 20; i++) slow.sample(false, false, i * 20);
  TEST_ASSERT_FALSE(slow.off());
}

void test_maestro_error_needs_a_steady_line() {
  MaestroMonitor m;
  uint32_t t = samples(m, false, true, 0, 100);
  t = samples(m, true, true, t, 20);
  t = samples(m, false, true, t, 20);
  TEST_ASSERT_FALSE(m.error());
  t = samples(m, true, true, t, 60);
  TEST_ASSERT_TRUE(m.error());
  TEST_ASSERT_EQUAL_STRING("error", m.name());
  samples(m, false, true, t, 60);
  TEST_ASSERT_EQUAL_STRING("ok", m.name());
}

void test_baud_rates_the_maestro_takes() {
  TEST_ASSERT_FALSE(baudOk(1199));
  TEST_ASSERT_TRUE(baudOk(1200));
  TEST_ASSERT_TRUE(baudOk(200000));
  TEST_ASSERT_FALSE(baudOk(200001));
}

void test_uart_formats() {
  TEST_ASSERT_EQUAL_STRING("8N1", formatName(0));
  TEST_ASSERT_EQUAL_STRING("8E1", formatName(1));
  TEST_ASSERT_EQUAL_STRING("8O1", formatName(2));
  TEST_ASSERT_EQUAL_STRING("8N2", formatName(3));
  TEST_ASSERT_EQUAL_STRING("?", formatName(4));
  TEST_ASSERT_FALSE(formatOk(4));
}

struct NoUart : UartDriver {
  int opens = 0;
  void open(uint32_t, uint8_t) override { opens++; }
};

void test_uart_refuses_bad_starting_settings() {
  NoUart d;
  UartConfig c(d);
  TEST_ASSERT_FALSE(c.begin(300, 0));
  TEST_ASSERT_FALSE(c.begin(9600, 9));
  TEST_ASSERT_EQUAL(0, d.opens);
}

void test_health_warns_on_unusable_settings() {
  TEST_ASSERT_EQUAL_UINT8(1, boardHealth(false, false, true, false, 0));
  TEST_ASSERT_EQUAL_UINT8(0, boardHealth(false, true, true, false, 0));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_node_names_are_the_agreed_ones);
  RUN_TEST(test_other_channel_counts_have_no_model);
  RUN_TEST(test_chip_hash_differs_between_neighbouring_chips);
  RUN_TEST(test_default_label);
  RUN_TEST(test_board_mark_is_never_zero);
  RUN_TEST(test_settings_match_the_golden_bytes);
  RUN_TEST(test_settings_blank_page_is_normal);
  RUN_TEST(test_settings_reject_bad_records);
  RUN_TEST(test_settings_reject_out_of_range_values);
  RUN_TEST(test_settings_encode_refuses_what_would_not_decode);
  RUN_TEST(test_settings_status_names_differ);
  RUN_TEST(test_id_log_starts_empty_and_keeps_the_last_id);
  RUN_TEST(test_id_log_does_not_rewrite_the_same_id);
  RUN_TEST(test_id_log_refuses_ids_outside_the_block);
  RUN_TEST(test_id_log_erases_only_when_full);
  RUN_TEST(test_id_log_survives_a_power_cut_while_saving);
  RUN_TEST(test_id_log_reports_a_failing_flash);
  RUN_TEST(test_status_line);
  RUN_TEST(test_status_line_shows_a_fixed_id_joining_and_a_watchdog_reset);
  RUN_TEST(test_status_line_truncates_to_the_buffer);
  RUN_TEST(test_hsi48_timing_is_1_mbit_at_79_2_percent);
  RUN_TEST(test_hse_timing_matches_the_bus_exactly);
  RUN_TEST(test_clock_plan_uses_the_crystal_only_when_it_runs);
  RUN_TEST(test_hse_start_timeout_allows_for_a_slow_crystal);
  RUN_TEST(test_can_clock_names);
  RUN_TEST(test_fdcan_state_mapping);
  RUN_TEST(test_bus_off_recovery_sequence_through_bus_monitor);
  RUN_TEST(test_ring_is_fifo);
  RUN_TEST(test_ring_full_drops_and_counts);
  RUN_TEST(test_ring_wraps_its_8_bit_indices);
  RUN_TEST(test_health_is_error_off_the_bus);
  RUN_TEST(test_health_warns_for_a_minute_after_a_watchdog_reset);
  RUN_TEST(test_watchdog_setting_fits_the_counter);
  RUN_TEST(test_health_warns_when_the_maestro_is_off_or_has_an_error);
  RUN_TEST(test_maestro_is_off_once_its_line_stays_low);
  RUN_TEST(test_a_busy_line_is_not_a_maestro_that_is_off);
  RUN_TEST(test_maestro_error_needs_a_steady_line);
  RUN_TEST(test_baud_rates_the_maestro_takes);
  RUN_TEST(test_uart_formats);
  RUN_TEST(test_uart_refuses_bad_starting_settings);
  RUN_TEST(test_health_warns_on_unusable_settings);
  return UNITY_END();
}
