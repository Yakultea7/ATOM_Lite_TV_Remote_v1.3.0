#ifndef TV_REMOTE_SCHEDULE_GUARD_H
#define TV_REMOTE_SCHEDULE_GUARD_H

#include "ScheduleEngine.h"

namespace tvsched {

struct Tick {
  bool evaluateMinute;
  bool discontinuity;
  int64_t epochMinute;
};

// Unix division rounded toward negative infinity. Normal firmware dates are
// positive, but this helper also handles the entire int64_t range safely.
static inline int64_t floorEpochMinute(int64_t epochSeconds) {
  int64_t result = epochSeconds / 60;
  if (epochSeconds % 60 < 0) --result;
  return result;
}

class ClockGate {
 public:
  ClockGate() { reset(); }

  void reset() {
    haveBaseline_ = false;
    lastEpochSeconds_ = 0;
    lastMillis_ = 0;
  }

  // Observe on each loop iteration, not just on a minute boundary.
  // valid is the caller's trusted-time/range check (firmware: 2024..2100).
  // Initial valid time, regained valid time, and reset() establish a baseline
  // and skip that minute. Every discontinuity likewise skips its new minute.
  // A subsequent normal +1-minute transition can resume evaluation; durable
  // receipts below separately prevent replays after a backward clock change.
  Tick observe(int64_t epochSeconds, uint32_t millisNow, bool valid) {
    Tick result = {false, false, floorEpochMinute(epochSeconds)};
    if (!valid) {
      reset();
      return result;
    }

    if (!haveBaseline_) {
      setBaseline(epochSeconds, millisNow);
      return result;
    }

    // Unsigned subtraction is intentionally modulo 2^32 for millis() rollover.
    // A normal loop interval is shorter than one rollover; a long real outage
    // also produces an excessive wall-time difference and is rejected below.
    const uint32_t elapsedMs = millisNow - lastMillis_;
    const int64_t previousMinute = floorEpochMinute(lastEpochSeconds_);
    const bool wentBackward = result.epochMinute < previousMinute;
    // These are epochSeconds/60, so their difference cannot overflow int64_t.
    const bool missedMinute =
        result.epochMinute > previousMinute &&
        result.epochMinute - previousMinute > 1;

    result.discontinuity =
        elapsedMs >= 60000U || wentBackward || missedMinute ||
        !wallAndMonotonicAgree(epochSeconds, lastEpochSeconds_, elapsedMs);
    result.evaluateMinute =
        !result.discontinuity && result.epochMinute > previousMinute &&
        result.epochMinute - previousMinute == 1;

    setBaseline(epochSeconds, millisNow);
    return result;
  }

 private:
  bool haveBaseline_;
  int64_t lastEpochSeconds_;
  uint32_t lastMillis_;

  void setBaseline(int64_t epochSeconds, uint32_t millisNow) {
    haveBaseline_ = true;
    lastEpochSeconds_ = epochSeconds;
    lastMillis_ = millisNow;
  }

  static bool wallAndMonotonicAgree(int64_t current, int64_t previous,
                                    uint32_t elapsedMs) {
    if (elapsedMs >= 60000U) return false;
    if (current >= previous) {
      // Unsigned subtraction safely expresses the magnitude even across
      // INT64_MIN..INT64_MAX. Reject before multiplying by 1000.
      const uint64_t deltaSeconds = static_cast<uint64_t>(current) -
                                    static_cast<uint64_t>(previous);
      if (deltaSeconds > 65U) return false;
      const uint64_t wallMs = deltaSeconds * 1000U;
      const uint64_t difference = wallMs >= elapsedMs
                                      ? wallMs - elapsedMs
                                      : elapsedMs - wallMs;
      return difference <= 5000U;
    }
    const uint64_t backwardSeconds = static_cast<uint64_t>(previous) -
                                     static_cast<uint64_t>(current);
    if (backwardSeconds > 5U) return false;
    // A negative wall delta differs from positive elapsed time by their sum.
    return backwardSeconds * 1000U + elapsedMs <= 5000U;
  }
};

static const int64_t INVALID_EVENT_MINUTE =
    std::numeric_limits<int64_t>::min();

// Return the absolute start minute belonging to this end event, including
// overnight/week-boundary periods. Malformed/nonmatching events are rejected.
static inline int64_t expectedStartMinute(const Slot& slot,
                                          const DueEvent& endEvent) {
  if (endEvent.slot >= MAX_SLOTS || endEvent.turnOn ||
      !enabledSlotIsValid(slot) ||
      !matches(slot, endEvent.epochMinute, false))
    return INVALID_EVENT_MINUTE;
  const int duration = durationMinutes(slot);
  if (endEvent.epochMinute <
      std::numeric_limits<int64_t>::min() + duration)
    return INVALID_EVENT_MINUTE;
  return endEvent.epochMinute - duration;
}

// Zero-initialize with ReceiptState receipts = {}; before loading persistence.
// Zero is the "never recorded" marker; supported firmware dates are positive.
// Record only actual/explicitly-consumed events; do not reset these on routine
// reconnects, NTP synchronization, page reloads, or restart.
struct ReceiptState {
  int64_t lastOn[MAX_SLOTS];
  int64_t lastOff[MAX_SLOTS];
  int64_t pairedToggleStart[MAX_SLOTS];
};

static inline bool alreadyHandled(const ReceiptState& receipts,
                                 const DueEvent& event) {
  if (event.slot >= MAX_SLOTS) return true;  // Invalid event: fail closed.
  const int64_t highWater = event.turnOn ? receipts.lastOn[event.slot]
                                       : receipts.lastOff[event.slot];
  return event.epochMinute <= highWater;
}

static inline bool toggleEndHasStart(const ReceiptState& receipts,
                                    const Slot& slot,
                                    const DueEvent& endEvent) {
  if (endEvent.slot >= MAX_SLOTS || endEvent.turnOn) return false;
  const int64_t expected = expectedStartMinute(slot, endEvent);
  return expected != INVALID_EVENT_MINUTE && expected > 0 &&
         receipts.pairedToggleStart[endEvent.slot] == expected;
}

// Call on a candidate copy, persist that copy, then commit it in RAM before
// transmission. For a toggle START, pass false here: its pre-send reservation
// must not imply that the command was emitted. After synchronous IR emission
// returns, call confirmToggleStart() on a fresh candidate and persist again.
// Passing true pairs a start immediately and is only suitable when emission
// has already completed; it must not be used for the pre-send reservation.
// Old/duplicate calls cannot move high-water marks backward or erase a newer
// pair. End events clear the pair; unconfirmed/discrete starts clear old pairs.
static inline void recordEvent(ReceiptState& receipts, const DueEvent& event,
                               bool toggleMode) {
  if (alreadyHandled(receipts, event)) return;
  if (event.turnOn) {
    receipts.lastOn[event.slot] = event.epochMinute;
    receipts.pairedToggleStart[event.slot] =
        toggleMode ? event.epochMinute : 0;
  } else {
    receipts.lastOff[event.slot] = event.epochMinute;
    receipts.pairedToggleStart[event.slot] = 0;
  }
}

// Second phase of a toggle start. Only confirm the exact reserved start after
// the synchronous sender returns. Persist the candidate before committing it
// to RAM. If this second write fails, keep the unpaired state so the end skips.
// This confirms software emission only, never actual TV reception/state.
static inline bool confirmToggleStart(ReceiptState& receipts,
                                     const DueEvent& event) {
  if (event.slot >= MAX_SLOTS || !event.turnOn || event.epochMinute <= 0 ||
      receipts.lastOn[event.slot] != event.epochMinute)
    return false;
  receipts.pairedToggleStart[event.slot] = event.epochMinute;
  return true;
}

static inline bool receiptsInFuture(const ReceiptState& receipts,
                                    int64_t nowMinute) {
  for (size_t i = 0; i < MAX_SLOTS; ++i) {
    if (receipts.lastOn[i] > nowMinute || receipts.lastOff[i] > nowMinute ||
        receipts.pairedToggleStart[i] > nowMinute)
      return true;
  }
  return false;
}

}  // namespace tvsched

#endif  // TV_REMOTE_SCHEDULE_GUARD_H
