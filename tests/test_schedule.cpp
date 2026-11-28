// Host checks (from project folder):
// g++ -std=c++11 -O2 -Wall -Wextra -Werror -pedantic tests/test_schedule.cpp -o /tmp/tv_schedule_test
// /tmp/tv_schedule_test
#include "../TVRemote/ScheduleEngine.h"
#include <assert.h>
#include <iostream>
#include <limits>

namespace {
int assertions = 0;
void check(bool value) {
  ++assertions;
  assert(value);
}

// A known Sunday local 00:00: 2026-11-22T00:00+08:00 is
// 2026-11-21T16:00Z, Unix minute 29921280. Check the anchor separately in
// the runner if changing it; no host locale/timezone is involved in tests.
const int64_t SUNDAY = 29921280;
int64_t at(int day, int hour, int minute = 0) {
  return SUNDAY + day * 1440 + hour * 60 + minute;
}
uint8_t days(int day) { return static_cast<uint8_t>(1U << day); }
tvsched::Slot slot(uint8_t mask, int startHour, int startMin, int endHour,
                  int endMin) {
  return {true, mask, static_cast<uint16_t>(startHour * 60 + startMin),
          static_cast<uint16_t>(endHour * 60 + endMin)};
}

void testEpochMapping() {
  check(tvsched::minuteOfWeek(SUNDAY) == 0);
  check(tvsched::minuteOfWeek(0) == 4 * 1440 + 8 * 60);
  check(tvsched::minuteOfWeek(-1) == 4 * 1440 + 8 * 60 - 1);
  check(tvsched::minuteOfWeek(SUNDAY - 1) == 10079);
  check(tvsched::minuteOfWeek(SUNDAY + 10080) == 0);
  check(tvsched::minuteOfWeek(SUNDAY - 10080) == 0);
  check(tvsched::minuteOfWeek(std::numeric_limits<int64_t>::min()) >= 0);
  check(tvsched::minuteOfWeek(std::numeric_limits<int64_t>::max()) < 10080);
}

void testNormalAndOvernight() {
  tvsched::DueEvent event = {255, false, -1};
  tvsched::Slot morning = slot(days(1), 8, 0, 9, 30);
  check(tvsched::validate(&morning, 1).ok());
  check(tvsched::dueAt(&morning, 1, at(1, 8), event));
  check(event.slot == 0 && event.turnOn && event.epochMinute == at(1, 8));
  check(tvsched::dueAt(&morning, 1, at(1, 9, 30), event));
  check(!event.turnOn);
  check(!tvsched::dueAt(&morning, 1, at(1, 8, 1), event));
  check(!tvsched::dueAt(&morning, 1, at(2, 8), event));
  check(tvsched::dueAt(&morning, 1, at(1, 8) + 10080, event));
  check(event.epochMinute == at(1, 8) + 10080);

  tvsched::Slot friday = slot(days(5), 23, 0, 1, 0);
  check(tvsched::validate(&friday, 1).ok());
  check(tvsched::matches(friday, at(5, 23), true));
  check(tvsched::matches(friday, at(6, 1), false));
  check(!tvsched::matches(friday, at(5, 1), false));
  check(!tvsched::matches(friday, at(6, 23), true));
  check(tvsched::dueAt(&friday, 1, at(6, 1), event));
  check(!event.turnOn);

  tvsched::Slot saturday = slot(days(6), 23, 50, 0, 10);
  check(tvsched::validate(&saturday, 1).ok());
  check(tvsched::matches(saturday, at(7, 0, 10), false));
  check(tvsched::matches(saturday, at(0, 0, 10), false));
  check(!tvsched::matches(saturday, at(6, 0, 10), false));

  tvsched::Slot everyday = slot(0x7f, 23, 0, 22, 59);
  check(tvsched::validate(&everyday, 1).ok());
  for (int day = 0; day < 7; ++day) {
    check(tvsched::matches(everyday, at(day, 23), true));
    check(tvsched::matches(everyday, at(day, 22, 59), false));
  }
}

void testValidation() {
  using tvsched::ValidationCode;
  check(tvsched::validate(NULL, 0).ok());
  check(tvsched::validate(NULL, 1).code == ValidationCode::NullSlots);
  check(tvsched::validate(NULL, 9).code == ValidationCode::TooManySlots);
  tvsched::Slot invalid = {true, 0, 10, 20};
  check(tvsched::validate(&invalid, 1).code == ValidationCode::InvalidDays);
  invalid.days = 0x80;
  check(tvsched::validate(&invalid, 1).code == ValidationCode::InvalidDays);
  invalid.days = 1;
  invalid.startMinute = 1440;
  check(tvsched::validate(&invalid, 1).code == ValidationCode::InvalidTime);
  invalid.startMinute = 10;
  invalid.endMinute = 1440;
  check(tvsched::validate(&invalid, 1).code == ValidationCode::InvalidTime);
  invalid.endMinute = 10;
  check(tvsched::validate(&invalid, 1).code == ValidationCode::ZeroLength);
  invalid = {false, 0, 0, 0};
  check(tvsched::validate(&invalid, 1).ok());
  check(!tvsched::matches(invalid, SUNDAY, true));

  tvsched::Slot pair[] = {slot(days(1), 8, 0, 10, 0),
                          slot(days(1), 9, 0, 11, 0)};
  tvsched::ValidationResult result = tvsched::validate(pair, 2);
  check(result.code == ValidationCode::Conflict);
  check(result.firstSlot == 0 && result.secondSlot == 1);
  pair[1] = slot(days(1), 10, 0, 11, 0);
  check(tvsched::validate(pair, 2).code == ValidationCode::Conflict);
  pair[1] = slot(days(1), 10, 1, 11, 0);
  check(tvsched::validate(pair, 2).ok());
  pair[1] = slot(days(2), 8, 0, 10, 0);
  check(tvsched::validate(pair, 2).ok());
  pair[1] = pair[0];
  check(tvsched::validate(pair, 2).code == ValidationCode::Conflict);

  pair[0] = slot(days(5), 23, 0, 1, 0);
  pair[1] = slot(days(6), 0, 30, 2, 0);
  check(tvsched::validate(pair, 2).code == ValidationCode::Conflict);
  pair[1] = slot(days(6), 1, 0, 2, 0);
  check(tvsched::validate(pair, 2).code == ValidationCode::Conflict);
  pair[1] = slot(days(6), 1, 1, 2, 0);
  check(tvsched::validate(pair, 2).ok());

  pair[0] = slot(days(6), 23, 0, 1, 0);
  pair[1] = slot(days(0), 0, 30, 2, 0);
  check(tvsched::validate(pair, 2).code == ValidationCode::Conflict);
  pair[1] = slot(days(0), 1, 0, 2, 0);
  check(tvsched::validate(pair, 2).code == ValidationCode::Conflict);
  pair[1] = slot(days(0), 1, 1, 2, 0);
  check(tvsched::validate(pair, 2).ok());
  pair[1].enabled = false;
  pair[1].startMinute = 0;
  pair[1].endMinute = 0;
  check(tvsched::validate(pair, 2).ok());
}

void testNextEvent() {
  tvsched::DueEvent event = {42, true, 123};
  tvsched::Slot friday = slot(days(5), 23, 0, 1, 0);
  check(tvsched::nextEvent(&friday, 1, at(5, 22, 59), event));
  check(event.epochMinute == at(5, 23) && event.turnOn);
  check(tvsched::nextEvent(&friday, 1, at(5, 23), event));
  check(event.epochMinute == at(6, 1) && !event.turnOn);
  check(tvsched::nextEvent(&friday, 1, at(6, 1), event));
  check(event.epochMinute == at(5, 23) + 10080 && event.turnOn);

  tvsched::Slot saturday = slot(days(6), 23, 50, 0, 10);
  check(tvsched::nextEvent(&saturday, 1, at(6, 23, 59), event));
  check(event.epochMinute == at(7, 0, 10) && !event.turnOn);
  check(tvsched::nextEvent(&saturday, 1, at(0, 0), event));
  check(event.epochMinute == at(0, 0, 10) && !event.turnOn);

  tvsched::Slot two[] = {slot(days(1), 8, 0, 9, 0),
                         slot(days(0), 18, 0, 19, 0)};
  check(tvsched::validate(two, 2).ok());
  check(tvsched::nextEvent(two, 2, at(0, 17), event));
  check(event.slot == 1 && event.turnOn && event.epochMinute == at(0, 18));
  check(tvsched::nextEvent(two, 2, at(0, 19), event));
  check(event.slot == 0 && event.turnOn && event.epochMinute == at(1, 8));
  check(tvsched::nextEvent(two, 2, at(1, 9), event));
  check(event.slot == 1 && event.turnOn && event.epochMinute == at(7, 18));

  tvsched::Slot disabled = {};
  event = {42, true, 123};
  check(!tvsched::nextEvent(&disabled, 1, SUNDAY, event));
  check(event.slot == 42 && event.epochMinute == 123);
  check(!tvsched::dueAt(&disabled, 1, SUNDAY, event));
  check(event.slot == 42 && event.epochMinute == 123);
  check(!tvsched::nextEvent(NULL, 1, SUNDAY, event));
  check(!tvsched::dueAt(NULL, 1, SUNDAY, event));
  check(!tvsched::nextEvent(&friday, 9, SUNDAY, event));
  check(!tvsched::dueAt(&friday, 9, SUNDAY, event));
  check(!tvsched::nextEvent(&friday, 1,
                          std::numeric_limits<int64_t>::max(), event));
}

// For an accepted representative schedule, compare each direct nextEvent
// result with a full minute-by-minute search. This independently checks the
// next-occurrence calculation across every minute of a week, including ends
// that belong to the previous day/week and strict exclusion of "now".
void testNextEventAgainstMinuteSearch() {
  tvsched::Slot weekly[] = {
      slot(static_cast<uint8_t>(days(1) | days(3) | days(5)), 23, 0, 1, 0),
      slot(static_cast<uint8_t>(days(0) | days(2) | days(4)), 9, 10, 10, 5),
      slot(days(6), 23, 50, 0, 30)};
  check(tvsched::validate(weekly, 3).ok());
  for (int minute = 0; minute < 10080; ++minute) {
    const int64_t now = SUNDAY + minute;
    tvsched::DueEvent computed = {};
    tvsched::DueEvent searched = {};
    check(tvsched::nextEvent(weekly, 3, now, computed));
    bool found = false;
    for (int step = 1; step <= 10080; ++step) {
      if (tvsched::dueAt(weekly, 3, now + step, searched)) {
        found = true;
        break;
      }
    }
    check(found);
    check(computed.slot == searched.slot &&
          computed.turnOn == searched.turnOn &&
          computed.epochMinute == searched.epochMinute);
  }
}
}  // namespace

int main() {
  testEpochMapping();
  testNormalAndOvernight();
  testValidation();
  testNextEvent();
  testNextEventAgainstMinuteSearch();
  std::cout << "ScheduleEngine: " << assertions << " checks passed\n";
}
