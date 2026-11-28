#ifndef TV_REMOTE_SCHEDULE_ENGINE_H
#define TV_REMOTE_SCHEDULE_ENGINE_H

// Pure C++11 weekly schedule calculations. No Arduino, network, flash, or clock
// dependencies. All public timestamps are UTC Unix MINUTES, never seconds.
#include <stddef.h>
#include <stdint.h>
#include <limits>

namespace tvsched {

static const size_t MAX_SLOTS = 8;
static const int MINUTES_PER_DAY = 1440;
static const int MINUTES_PER_WEEK = 7 * MINUTES_PER_DAY;
static const int UTC_OFFSET_MINUTES = 8 * 60;  // Taiwan; no daylight saving.
static const uint8_t NO_SLOT = 255;

struct Slot {
  bool enabled;
  uint8_t days;          // bit 0 Sunday ... bit 6 Saturday: START dates.
  uint16_t startMinute; // Local HH * 60 + MM, 0 ... 1439.
  uint16_t endMinute;   // <= start crosses midnight; equality is invalid.
};

struct DueEvent {
  uint8_t slot;         // Zero-based index in the caller's Slot array.
  bool turnOn;          // Start=true; end=false. Does not infer TV state.
  int64_t epochMinute;  // Absolute UTC minute: suitable for persistent dedup.
};

enum class ValidationCode : uint8_t {
  Ok,
  TooManySlots,
  NullSlots,
  InvalidDays,
  InvalidTime,
  ZeroLength,
  Conflict
};

struct ValidationResult {
  ValidationCode code;
  uint8_t firstSlot;
  uint8_t secondSlot;
  bool ok() const { return code == ValidationCode::Ok; }
};

inline int positiveModulo(int value, int modulus) {
  const int result = value % modulus;
  return result < 0 ? result + modulus : result;
}

// Sunday 00:00 is 0. Unix epoch was Thursday 00:00 UTC; reduce before
// addition so even very large/negative int64_t timestamps cannot overflow.
inline int minuteOfWeek(int64_t epochMinute) {
  const int reduced = static_cast<int>(epochMinute % MINUTES_PER_WEEK);
  return positiveModulo(reduced + 4 * MINUTES_PER_DAY + UTC_OFFSET_MINUTES,
                        MINUTES_PER_WEEK);
}

inline bool enabledSlotIsValid(const Slot& slot) {
  return slot.enabled && slot.days != 0 && (slot.days & 0x80U) == 0 &&
         slot.startMinute < MINUTES_PER_DAY &&
         slot.endMinute < MINUTES_PER_DAY &&
         slot.startMinute != slot.endMinute;
}

inline int durationMinutes(const Slot& slot) {
  return slot.endMinute > slot.startMinute
             ? slot.endMinute - slot.startMinute
             : MINUTES_PER_DAY - slot.startMinute + slot.endMinute;
}

inline ValidationResult validate(const Slot* slots, size_t count) {
  if (count > MAX_SLOTS)
    return {ValidationCode::TooManySlots, NO_SLOT, NO_SLOT};
  if (count != 0 && slots == NULL)
    return {ValidationCode::NullSlots, NO_SLOT, NO_SLOT};

  for (size_t i = 0; i < count; ++i) {
    const Slot& slot = slots[i];
    if (!slot.enabled) continue;  // Unused, zero-initialized slots are allowed.
    const uint8_t index = static_cast<uint8_t>(i);
    if (slot.days == 0 || (slot.days & 0x80U) != 0)
      return {ValidationCode::InvalidDays, index, NO_SLOT};
    if (slot.startMinute >= MINUTES_PER_DAY ||
        slot.endMinute >= MINUTES_PER_DAY)
      return {ValidationCode::InvalidTime, index, NO_SLOT};
    if (slot.startMinute == slot.endMinute)
      return {ValidationCode::ZeroLength, index, NO_SLOT};
  }

  // Compare all selected start dates on a circular local-time week.
  // CLOSED intervals intentionally reject both overlap and a shared endpoint:
  // two power commands in the same minute would be unsafe in toggle mode.
  // Each valid period is shorter than 24h, so occurrences of the same slot
  // cannot overlap each other or share endpoints on distinct start dates.
  for (size_t i = 0; i < count; ++i) {
    if (!slots[i].enabled) continue;
    for (size_t j = i + 1; j < count; ++j) {
      if (!slots[j].enabled) continue;
      for (int di = 0; di < 7; ++di) {
        if ((slots[i].days & (1U << di)) == 0) continue;
        const int aStart = di * MINUTES_PER_DAY + slots[i].startMinute;
        const int aEnd = aStart + durationMinutes(slots[i]);
        for (int dj = 0; dj < 7; ++dj) {
          if ((slots[j].days & (1U << dj)) == 0) continue;
          const int bBase = dj * MINUTES_PER_DAY + slots[j].startMinute;
          for (int shift = -1; shift <= 1; ++shift) {
            const int bStart = bBase + shift * MINUTES_PER_WEEK;
            const int bEnd = bStart + durationMinutes(slots[j]);
            if (aStart <= bEnd && bStart <= aEnd)
              return {ValidationCode::Conflict, static_cast<uint8_t>(i),
                      static_cast<uint8_t>(j)};
          }
        }
      }
    }
  }
  return {ValidationCode::Ok, NO_SLOT, NO_SLOT};
}

inline bool matches(const Slot& slot, int64_t epochMinute, bool turnOn) {
  if (!enabledSlotIsValid(slot)) return false;
  const int now = minuteOfWeek(epochMinute);
  for (int day = 0; day < 7; ++day) {
    if ((slot.days & (1U << day)) == 0) continue;
    int event = day * MINUTES_PER_DAY + slot.startMinute;
    if (!turnOn) event += durationMinutes(slot);
    if (positiveModulo(event, MINUTES_PER_WEEK) == now) return true;
  }
  return false;
}

// Call validate() before installing a changed schedule. With a valid schedule
// there is at most one event in any given minute. No catch-up/replay is done.
// On false, the output reference is unchanged.
inline bool dueAt(const Slot* slots, size_t count, int64_t epochMinute,
                  DueEvent& event) {
  if (count > MAX_SLOTS || (count != 0 && slots == NULL)) return false;
  for (size_t i = 0; i < count; ++i) {
    if (matches(slots[i], epochMinute, true)) {
      event = {static_cast<uint8_t>(i), true, epochMinute};
      return true;
    }
    if (matches(slots[i], epochMinute, false)) {
      event = {static_cast<uint8_t>(i), false, epochMinute};
      return true;
    }
  }
  return false;
}

// Find the next event STRICTLY AFTER afterEpochMinute. A weekly schedule has
// its next event within 7 days (hence within the requested 8-day limit).
// Does not scan minute by minute and does not allocate memory.
inline bool nextEvent(const Slot* slots, size_t count, int64_t afterEpochMinute,
                      DueEvent& event) {
  if (count > MAX_SLOTS || (count != 0 && slots == NULL)) return false;
  const int now = minuteOfWeek(afterEpochMinute);
  int bestDistance = MINUTES_PER_WEEK + 1;
  uint8_t bestSlot = NO_SLOT;
  bool bestTurnOn = false;

  for (size_t i = 0; i < count; ++i) {
    const Slot& slot = slots[i];
    if (!enabledSlotIsValid(slot)) continue;
    for (int day = 0; day < 7; ++day) {
      if ((slot.days & (1U << day)) == 0) continue;
      const int start = day * MINUTES_PER_DAY + slot.startMinute;
      for (int action = 0; action < 2; ++action) {
        const bool turnOn = action == 0;
        const int occurrence = start + (turnOn ? 0 : durationMinutes(slot));
        int distance = positiveModulo(occurrence - now, MINUTES_PER_WEEK);
        if (distance == 0) distance = MINUTES_PER_WEEK;
        if (distance < bestDistance) {
          bestDistance = distance;
          bestSlot = static_cast<uint8_t>(i);
          bestTurnOn = turnOn;
        }
      }
    }
  }

  if (bestSlot == NO_SLOT ||
      afterEpochMinute >
          std::numeric_limits<int64_t>::max() - bestDistance)
    return false;
  event = {bestSlot, bestTurnOn, afterEpochMinute + bestDistance};
  return true;
}

}  // namespace tvsched

#endif  // TV_REMOTE_SCHEDULE_ENGINE_H
