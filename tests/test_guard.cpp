// From project folder:
// g++ -std=c++11 -O2 -Wall -Wextra -Werror -pedantic tests/test_guard.cpp -o /tmp/tv_guard_test
// /tmp/tv_guard_test
#include "../TVRemote/ScheduleGuard.h"
#include <assert.h>
#include <iostream>
#include <limits>

namespace {
int assertions = 0;
const int64_t BASE_MINUTE = 29921280;  // Sunday 2026-11-22 00:00, Taiwan.
const int64_t BASE = BASE_MINUTE * 60;

void check(bool result) {
  ++assertions;
  assert(result);
}

void checkTick(tvsched::Tick tick, bool evaluate, bool discontinuity,
               int64_t epochSeconds) {
  check(tick.evaluateMinute == evaluate);
  check(tick.discontinuity == discontinuity);
  check(tick.epochMinute == tvsched::floorEpochMinute(epochSeconds));
}

void testInitialResetAndValidity() {
  tvsched::ClockGate gate;
  checkTick(gate.observe(0, 100, false), false, false, 0);
  checkTick(gate.observe(BASE + 59, 1000, true), false, false, BASE + 59);
  checkTick(gate.observe(BASE + 60, 2000, true), true, false, BASE + 60);
  checkTick(gate.observe(BASE + 60, 2500, true), false, false, BASE + 60);
  checkTick(gate.observe(BASE + 61, 3000, true), false, false, BASE + 61);
  gate.reset();
  checkTick(gate.observe(BASE + 120, 4000, true), false, false, BASE + 120);
  checkTick(gate.observe(BASE + 179, 63000, true), false, false, BASE + 179);
  checkTick(gate.observe(BASE + 180, 64000, true), true, false, BASE + 180);
  checkTick(gate.observe(0, 65000, false), false, false, 0);
  checkTick(gate.observe(BASE + 240, 66000, true), false, false, BASE + 240);
  checkTick(gate.observe(BASE + 241, 67000, true), false, false, BASE + 241);
}

void testMidnightAndNtpTolerance() {
  tvsched::ClockGate gate;
  checkTick(gate.observe(BASE + 86399, 1000, true), false, false, BASE + 86399);
  checkTick(gate.observe(BASE + 86400, 2000, true), true, false, BASE + 86400);

  gate.reset();
  gate.observe(BASE + 58, 1000, true);
  checkTick(gate.observe(BASE + 61, 2000, true), true, false, BASE + 61);
  checkTick(gate.observe(BASE + 62, 3000, true), false, false, BASE + 62);

  gate.reset();
  gate.observe(BASE + 58, 0, true);
  // Exactly 5000ms mismatch is accepted.
  checkTick(gate.observe(BASE + 64, 1000, true), true, false, BASE + 64);
  gate.reset();
  gate.observe(BASE + 58, 0, true);
  // 5001ms mismatch is rejected, even though the minute advanced by only one.
  checkTick(gate.observe(BASE + 64, 999, true), false, true, BASE + 64);

  gate.reset();
  gate.observe(BASE + 30, 0, true);
  // Small backward adjustment inside the same minute is tolerated.
  checkTick(gate.observe(BASE + 28, 1000, true), false, false, BASE + 28);
  checkTick(gate.observe(BASE + 29, 2000, true), false, false, BASE + 29);
}

void testDiscontinuitiesAndResume() {
  tvsched::ClockGate gate;
  gate.observe(BASE + 58, 1000, true);
  checkTick(gate.observe(BASE + 80, 2000, true), false, true, BASE + 80);
  // The newly reached minute remains skipped. Next normal minute resumes.
  checkTick(gate.observe(BASE + 81, 3000, true), false, false, BASE + 81);
  checkTick(gate.observe(BASE + 120, 42000, true), true, false, BASE + 120);

  gate.reset();
  gate.observe(BASE + 60, 0, true);
  // Minute rollback is rejected even with only 2000ms clock mismatch.
  checkTick(gate.observe(BASE + 59, 1000, true), false, true, BASE + 59);
  checkTick(gate.observe(BASE + 60, 2000, true), true, false, BASE + 60);

  gate.reset();
  gate.observe(BASE + 20, 0, true);
  checkTick(gate.observe(BASE + 2, 1000, true), false, true, BASE + 2);
  checkTick(gate.observe(BASE + 3, 2000, true), false, false, BASE + 3);

  gate.reset();
  gate.observe(BASE, 0, true);
  // Wall and monotonic clocks agree, but >=60 seconds without a loop is stale.
  checkTick(gate.observe(BASE + 60, 60000, true), false, true, BASE + 60);
  checkTick(gate.observe(BASE + 61, 61000, true), false, false, BASE + 61);

  gate.reset();
  gate.observe(BASE + 59, 0, true);
  // <60s monotonic and <=5s mismatch, but crossing two minute boundaries is
  // still rejected because at least one scheduling minute was missed.
  checkTick(gate.observe(BASE + 121, 59000, true), false, true, BASE + 121);
  checkTick(gate.observe(BASE + 122, 60000, true), false, false, BASE + 122);

  gate.reset();
  gate.observe(BASE + 10, 0, true);
  // Even an adjustment that stays within one minute is detected.
  checkTick(gate.observe(BASE + 25, 1000, true), false, true, BASE + 25);
  checkTick(gate.observe(BASE + 26, 2000, true), false, false, BASE + 26);
}

void testRolloverAndExtremeInputs() {
  tvsched::ClockGate gate;
  const uint32_t maxMillis = std::numeric_limits<uint32_t>::max();
  gate.observe(BASE + 59, maxMillis - 500, true);
  checkTick(gate.observe(BASE + 60, 499, true), true, false, BASE + 60);

  gate.reset();
  gate.observe(BASE, maxMillis - 1000, true);
  checkTick(gate.observe(BASE + 60, 58999, true), false, true, BASE + 60);

  const int64_t smallest = std::numeric_limits<int64_t>::min();
  const int64_t largest = std::numeric_limits<int64_t>::max();
  check(tvsched::floorEpochMinute(-1) == -1);
  check(tvsched::floorEpochMinute(-60) == -1);
  check(tvsched::floorEpochMinute(-61) == -2);
  gate.reset();
  gate.observe(smallest, 0, true);
  checkTick(gate.observe(largest, 1, true), false, true, largest);
  checkTick(gate.observe(smallest, 2, true), false, true, smallest);
  gate.reset();
  gate.observe(largest - 1, 0, true);
  tvsched::Tick nearLimit = gate.observe(largest, 1000, true);
  check(!nearLimit.discontinuity);
  check(nearLimit.epochMinute == tvsched::floorEpochMinute(largest));
}

void testReceiptPairingAndPersistence() {
  tvsched::ReceiptState receipts = {};
  const tvsched::Slot friday = {true, 1U << 5, 23 * 60, 60};
  const int64_t start = BASE_MINUTE + 5 * 1440 + 23 * 60;
  const int64_t end = BASE_MINUTE + 6 * 1440 + 60;
  const tvsched::DueEvent on = {0, true, start};
  const tvsched::DueEvent off = {0, false, end};

  check(tvsched::expectedStartMinute(friday, off) == start);
  check(!tvsched::alreadyHandled(receipts, on));
  check(!tvsched::toggleEndHasStart(receipts, friday, off));  // Orphan end.
  tvsched::recordEvent(receipts, on, true);
  check(receipts.lastOn[0] == start);
  check(receipts.pairedToggleStart[0] == start);
  check(tvsched::alreadyHandled(receipts, on));
  check(tvsched::toggleEndHasStart(receipts, friday, off));
  check(!tvsched::alreadyHandled(receipts, off));

  // A reboot/restored value retains the absolute date and high-water marks.
  tvsched::ReceiptState restored = receipts;
  check(tvsched::alreadyHandled(restored, on));
  check(tvsched::toggleEndHasStart(restored, friday, off));
  tvsched::recordEvent(restored, off, true);
  check(restored.lastOff[0] == end && restored.pairedToggleStart[0] == 0);
  check(tvsched::alreadyHandled(restored, off));
  check(!tvsched::toggleEndHasStart(restored, friday, off));

  const tvsched::DueEvent olderOn = {0, true, start - 10080};
  check(tvsched::alreadyHandled(restored, olderOn));
  tvsched::recordEvent(restored, olderOn, true);
  check(restored.lastOn[0] == start && restored.pairedToggleStart[0] == 0);

  const tvsched::DueEvent nextOn = {0, true, start + 10080};
  const tvsched::DueEvent nextOff = {0, false, end + 10080};
  check(!tvsched::toggleEndHasStart(receipts, friday, nextOff));
  tvsched::recordEvent(restored, nextOn, true);
  check(tvsched::toggleEndHasStart(restored, friday, nextOff));
  // Replaying the prior week's end cannot erase a newer week's pair.
  tvsched::recordEvent(restored, off, true);
  check(restored.lastOff[0] == end);
  check(tvsched::toggleEndHasStart(restored, friday, nextOff));

  check(tvsched::receiptsInFuture(restored, end));
  check(!tvsched::receiptsInFuture(restored, start + 10080));
  check(!tvsched::receiptsInFuture(restored, end + 10080));
  tvsched::recordEvent(restored, nextOff, true);
  check(restored.pairedToggleStart[0] == 0);
  check(tvsched::receiptsInFuture(restored, end + 10080 - 1));
  check(!tvsched::receiptsInFuture(restored, end + 10080));

  // A discrete-command start never supplies a toggle pair.
  receipts = {};
  tvsched::recordEvent(receipts, on, false);
  check(receipts.lastOn[0] == start && receipts.pairedToggleStart[0] == 0);
  check(!tvsched::toggleEndHasStart(receipts, friday, off));

  const tvsched::Slot saturday = {true, 1U << 6, 23 * 60 + 50, 10};
  const tvsched::DueEvent sundayEnd = {1, false,
                                      BASE_MINUTE + 7 * 1440 + 10};
  check(tvsched::expectedStartMinute(saturday, sundayEnd) ==
        BASE_MINUTE + 6 * 1440 + 23 * 60 + 50);
  const tvsched::DueEvent saturdayStart = {
      1, true, tvsched::expectedStartMinute(saturday, sundayEnd)};
  tvsched::recordEvent(receipts, saturdayStart, true);
  check(tvsched::toggleEndHasStart(receipts, saturday, sundayEnd));
}

void testReceiptBadInputsAndChangedSchedule() {
  tvsched::ReceiptState receipts = {};
  const tvsched::Slot friday = {true, 1U << 5, 23 * 60, 60};
  const int64_t start = BASE_MINUTE + 5 * 1440 + 23 * 60;
  const int64_t end = BASE_MINUTE + 6 * 1440 + 60;
  const tvsched::DueEvent on = {0, true, start};
  const tvsched::DueEvent off = {0, false, end};
  tvsched::recordEvent(receipts, on, true);
  const tvsched::Slot changed = {true, 1U << 5, 22 * 60, 60};
  check(!tvsched::toggleEndHasStart(receipts, changed, off));
  const tvsched::Slot disabled = {};
  check(tvsched::expectedStartMinute(disabled, off) ==
        tvsched::INVALID_EVENT_MINUTE);
  check(tvsched::expectedStartMinute(friday, on) ==
        tvsched::INVALID_EVENT_MINUTE);
  const tvsched::DueEvent wrongMinute = {0, false, end + 1};
  check(tvsched::expectedStartMinute(friday, wrongMinute) ==
        tvsched::INVALID_EVENT_MINUTE);
  const tvsched::DueEvent wrongSlot = {8, false, end};
  check(tvsched::alreadyHandled(receipts, wrongSlot));
  check(!tvsched::toggleEndHasStart(receipts, friday, wrongSlot));
  check(tvsched::expectedStartMinute(friday, wrongSlot) ==
        tvsched::INVALID_EVENT_MINUTE);
  tvsched::recordEvent(receipts, wrongSlot, true);
  check(receipts.lastOn[0] == start && receipts.lastOff[0] == 0);

  const tvsched::DueEvent huge = {
      0, false, std::numeric_limits<int64_t>::min()};
  check(tvsched::expectedStartMinute(friday, huge) ==
        tvsched::INVALID_EVENT_MINUTE);
  check(tvsched::alreadyHandled(receipts, huge));
}

void testRollbackWithReceipts() {
  tvsched::ClockGate gate;
  tvsched::ReceiptState receipts = {};
  const tvsched::Slot slot = {true, 1, 1, 2};
  gate.observe(BASE + 59, 0, true);
  tvsched::Tick tick = gate.observe(BASE + 60, 1000, true);
  tvsched::DueEvent due = {};
  check(tick.evaluateMinute);
  check(tvsched::dueAt(&slot, 1, tick.epochMinute, due));
  check(!tvsched::alreadyHandled(receipts, due));
  tvsched::recordEvent(receipts, due, true);

  tick = gate.observe(BASE + 59, 2000, true);
  check(!tick.evaluateMinute && tick.discontinuity);
  tick = gate.observe(BASE + 60, 3000, true);
  check(tick.evaluateMinute);
  check(tvsched::dueAt(&slot, 1, tick.epochMinute, due));
  check(tvsched::alreadyHandled(receipts, due));  // Must not transmit again.

  gate.reset();
  tick = gate.observe(BASE + 60, 4000, true);
  check(!tick.evaluateMinute);  // Reboot/new time in same minute is also safe.
}

void testTwoPhaseToggleStart() {
  tvsched::ReceiptState committed = {};
  const tvsched::Slot friday = {true, 1U << 5, 23 * 60, 60};
  const int64_t start = BASE_MINUTE + 5 * 1440 + 23 * 60;
  const int64_t end = BASE_MINUTE + 6 * 1440 + 60;
  const tvsched::DueEvent on = {0, true, start};
  const tvsched::DueEvent off = {0, false, end};
  check(!tvsched::confirmToggleStart(committed, on));  // No reservation.

  // Phase 1 is persisted before IR. A reset between reservation and sending
  // suppresses both a duplicate start and an unearned/orphan end toggle.
  tvsched::ReceiptState reservation = committed;
  tvsched::recordEvent(reservation, on, false);
  committed = reservation;  // Simulate successful first NVS write.
  tvsched::ReceiptState restored = committed;
  check(tvsched::alreadyHandled(restored, on));
  check(restored.pairedToggleStart[0] == 0);
  check(!tvsched::toggleEndHasStart(restored, friday, off));

  // IR has now returned. Build the second write without changing committed
  // RAM. If that write fails (or power fails before it), the end still skips.
  tvsched::ReceiptState confirmation = committed;
  check(tvsched::confirmToggleStart(confirmation, on));
  check(tvsched::toggleEndHasStart(confirmation, friday, off));
  check(!tvsched::toggleEndHasStart(committed, friday, off));
  restored = committed;
  check(!tvsched::toggleEndHasStart(restored, friday, off));

  // Successful second persistence is the only path that enables the end.
  committed = confirmation;
  restored = committed;
  check(tvsched::toggleEndHasStart(restored, friday, off));
  check(tvsched::alreadyHandled(restored, on));

  const tvsched::DueEvent wrongStart = {0, true, start + 10080};
  const tvsched::DueEvent invalidSlot = {8, true, start};
  const tvsched::DueEvent negativeTime = {0, true, -1};
  check(!tvsched::confirmToggleStart(committed, off));
  check(!tvsched::confirmToggleStart(committed, wrongStart));
  check(!tvsched::confirmToggleStart(committed, invalidSlot));
  check(!tvsched::confirmToggleStart(committed, negativeTime));
  check(committed.pairedToggleStart[0] == start);

  tvsched::recordEvent(committed, off, false);
  check(committed.pairedToggleStart[0] == 0);
  tvsched::recordEvent(committed, wrongStart, false);
  check(!tvsched::confirmToggleStart(committed, on));
  check(committed.pairedToggleStart[0] == 0);
  check(tvsched::confirmToggleStart(committed, wrongStart));
  check(committed.pairedToggleStart[0] == wrongStart.epochMinute);
}

void testLongUptimeWeeklyIntegration() {
  // Follow the firmware's normal clock->due->dedup->reserve->emit->confirm
  // path for eight weeks. This crosses a complete 32-bit millis() rollover
  // and repeatedly exercises Friday-start/Saturday-end pairing.
  tvsched::ClockGate gate;
  tvsched::ReceiptState receipts = {};
  const tvsched::Slot friday = {true, 1U << 5, 23 * 60, 60};
  const uint64_t eightWeeksSeconds = 8ULL * 7 * 24 * 60 * 60;
  bool smoothClock = true;
  bool noFutureReceipts = true;
  bool uniqueEvents = true;
  bool pairedEnds = true;
  bool confirmations = true;
  unsigned starts = 0;
  unsigned ends = 0;
  gate.observe(BASE, 0, true);
  for (uint64_t elapsed = 20; elapsed <= eightWeeksSeconds; elapsed += 20) {
    const int64_t epoch = BASE + static_cast<int64_t>(elapsed);
    const uint32_t mono = static_cast<uint32_t>(elapsed * 1000ULL);
    const tvsched::Tick tick = gate.observe(epoch, mono, true);
    smoothClock &= !tick.discontinuity;
    noFutureReceipts &= !tvsched::receiptsInFuture(receipts, tick.epochMinute);
    if (!tick.evaluateMinute) continue;
    tvsched::DueEvent event = {};
    if (!tvsched::dueAt(&friday, 1, tick.epochMinute, event)) continue;
    uniqueEvents &= !tvsched::alreadyHandled(receipts, event);
    if (!event.turnOn)
      pairedEnds &= tvsched::toggleEndHasStart(receipts, friday, event);
    tvsched::recordEvent(receipts, event, false);
    // Simulated synchronous emission returns here.
    if (event.turnOn) {
      ++starts;
      confirmations &= tvsched::confirmToggleStart(receipts, event);
    } else ++ends;
  }
  check(eightWeeksSeconds * 1000ULL > std::numeric_limits<uint32_t>::max());
  check(smoothClock);
  check(noFutureReceipts);
  check(uniqueEvents);
  check(pairedEnds);
  check(confirmations);
  check(starts == 8 && ends == 8);
  check(receipts.pairedToggleStart[0] == 0);
}
}  // namespace

int main() {
  testInitialResetAndValidity();
  testMidnightAndNtpTolerance();
  testDiscontinuitiesAndResume();
  testRolloverAndExtremeInputs();
  testReceiptPairingAndPersistence();
  testReceiptBadInputsAndChangedSchedule();
  testRollbackWithReceipts();
  testTwoPhaseToggleStart();
  testLongUptimeWeeklyIntegration();
  std::cout << "ScheduleGuard: " << assertions << " checks passed\n";
}
