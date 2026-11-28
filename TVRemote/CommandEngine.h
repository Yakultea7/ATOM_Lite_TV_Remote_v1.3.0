#ifndef TV_REMOTE_COMMAND_ENGINE_H
#define TV_REMOTE_COMMAND_ENGINE_H

#include "ScheduleGuard.h"
#include <string.h>

namespace tvcmd {

static const size_t MAX_COMMANDS = 24;
static const size_t MAX_PLANS = 8;
static const size_t MAX_STEPS = 32;
static const uint32_t IR_GAP_MS = 300;
static const uint32_t MAX_DELAY_SECONDS = 3600;

enum class Protocol : uint8_t { Nec, Rc6 };
enum class LedMode : uint8_t { Status, Off, Color };
enum class StepKind : uint8_t { Command, Delay, Led };  // Led is retained only for NVS migration.

struct Command {
  bool enabled;
  char name[49];
  Protocol protocol;
  uint32_t code;
  uint8_t address;
  uint8_t command;
};

struct Led {
  LedMode mode;
  uint8_t brightness;
  uint8_t red;
  uint8_t green;
  uint8_t blue;
};

inline Led visibleLed(const Led &normal, bool ap, bool warning,
                      bool scheduling, uint32_t now, bool executing = false,
                      bool recovered = false) {
  if (recovered) return {LedMode::Color, 64, 255, 255, 255};
  if (executing)
    return {LedMode::Color, static_cast<uint8_t>((now / 100) % 2 ? 0 : 64), 0, 255, 0};
  if (ap) return {LedMode::Color, static_cast<uint8_t>((now / 500) % 2 ? 0 : 64), 0, 0, 255};
  if (warning) return {LedMode::Color, 64, 255, 0, 0};
  if (!scheduling || normal.mode == LedMode::Off)
    return {LedMode::Off, 0, 0, 0, 0};
  if (normal.mode == LedMode::Color) return normal;
  return {LedMode::Color, normal.brightness, 0, 255, 0};
}

struct Step {
  StepKind kind;
  uint8_t command;
  uint16_t seconds;
  Led led;
};

struct Plan {
  bool enabled;
  char name[49];
  uint8_t days;
  uint16_t minute;
  uint8_t count;
  Step steps[MAX_STEPS];
};

struct Event {
  uint8_t plan;
  int64_t epochMinute;
};

inline bool validLed(const Led &led) {
  return led.mode == LedMode::Status || led.mode == LedMode::Off ||
         led.mode == LedMode::Color;
}

inline bool validCommand(const Command &command) {
  if (!memchr(command.name, '\0', sizeof(command.name)) ||
      (command.protocol != Protocol::Nec && command.protocol != Protocol::Rc6))
    return false;
  if (!command.enabled) return true;
  if (!command.name[0]) return false;
  if (command.protocol == Protocol::Nec) return command.code != 0;
  return command.protocol == Protocol::Rc6;
}

// RC6 mode 0: three zero mode bits, toggle bit 16, eight address bits,
// eight command bits. sendRC6() supplies the leading start bit separately.
inline uint32_t rc6Frame(uint8_t address, uint8_t command, bool toggle) {
  return (toggle ? 0x10000UL : 0UL) |
         (static_cast<uint32_t>(address) << 8) | command;
}

inline bool validPlan(const Plan &plan, const Command *commands, bool allowLegacyLed = false) {
  if (!memchr(plan.name, '\0', sizeof(plan.name)) ||
      plan.days > 127 || plan.minute >= 1440 || plan.count > MAX_STEPS)
    return false;
  if (plan.enabled && (!plan.name[0] || !plan.days || !plan.count)) return false;
  uint32_t delaySeconds = 0;
  for (size_t i = 0; i < plan.count; ++i) {
    const Step &step = plan.steps[i];
    if (step.kind == StepKind::Command) {
      if (step.command >= MAX_COMMANDS || !commands[step.command].enabled ||
          !validCommand(commands[step.command])) return false;
    } else if (step.kind == StepKind::Delay) {
      if (step.seconds > MAX_DELAY_SECONDS) return false;
      delaySeconds += step.seconds;
      if (delaySeconds > MAX_DELAY_SECONDS) return false;
    } else if (step.kind == StepKind::Led) {
      if (!allowLegacyLed || !validLed(step.led)) return false;
    } else return false;
  }
  return true;
}

inline bool removeLegacyLed(Plan &plan) {
  bool removed = false;
  uint8_t count = 0;
  for (uint8_t i = 0; i < plan.count; ++i) {
    if (plan.steps[i].kind == StepKind::Led) removed = true;
    else plan.steps[count++] = plan.steps[i];
  }
  if (!removed) return false;
  memset(plan.steps + count, 0, (MAX_STEPS - count) * sizeof(Step));
  plan.count = count;
  plan.enabled = false;
  return true;
}

inline bool numberField(const char *begin, const char *end, uint32_t maximum,
                        uint32_t &out) {
  if (begin == end) return false;
  uint32_t value = 0;
  for (const char *p = begin; p != end; ++p) {
    if (*p < '0' || *p > '9') return false;
    const uint32_t digit = *p - '0';
    if (digit > maximum || value > (maximum - digit) / 10) return false;
    value = value * 10 + digit;
  }
  out = value;
  return true;
}

inline bool fieldEquals(const char *begin, const char *end, const char *value) {
  const size_t size = static_cast<size_t>(end - begin);
  return size == strlen(value) && memcmp(begin, value, size) == 0;
}

// Wire format shared with the browser: C,id;D,seconds.
// Parse into the caller's candidate plan; only commit after validPlan().
inline bool parseSteps(const char *text, size_t length, Plan &plan) {
  if (!text || length > 2048 || memchr(text, '\0', length)) return false;
  plan.count = 0;
  memset(plan.steps, 0, sizeof(plan.steps));
  const char *end = text + length;
  const char *row = text;
  while (row != end) {
    if (plan.count >= MAX_STEPS) return false;
    const char *rowEnd = row;
    while (rowEnd != end && *rowEnd != ';') ++rowEnd;
    const char *begins[6], *ends[6];
    size_t fields = 0;
    const char *field = row;
    while (true) {
      if (fields >= 6) return false;
      const char *fieldEnd = field;
      while (fieldEnd != rowEnd && *fieldEnd != ',') ++fieldEnd;
      if (field == fieldEnd) return false;
      begins[fields] = field;
      ends[fields++] = fieldEnd;
      if (fieldEnd == rowEnd) break;
      field = fieldEnd + 1;
    }
    Step &step = plan.steps[plan.count++];
    uint32_t value;
    if (fields == 2 && fieldEquals(begins[0], ends[0], "C")) {
      if (!numberField(begins[1], ends[1], MAX_COMMANDS - 1, value)) return false;
      step.kind = StepKind::Command;
      step.command = static_cast<uint8_t>(value);
    } else if (fields == 2 && fieldEquals(begins[0], ends[0], "D")) {
      if (!numberField(begins[1], ends[1], MAX_DELAY_SECONDS, value))
        return false;
      step.kind = StepKind::Delay;
      step.seconds = static_cast<uint16_t>(value);
    } else return false;
    if (rowEnd == end) break;
    row = rowEnd + 1;
    if (row == end) return false;
  }
  return true;
}

inline bool matches(const Plan &plan, int64_t epochMinute) {
  if (!plan.enabled || !plan.days || plan.minute >= 1440) return false;
  const int local = tvsched::minuteOfWeek(epochMinute);
  return (plan.days & (1U << (local / 1440))) &&
         local % 1440 == plan.minute;
}

inline bool nextEvent(const Plan *plans, int64_t after, Event &event) {
  const int now = tvsched::minuteOfWeek(after);
  int best = tvsched::MINUTES_PER_WEEK + 1;
  uint8_t index = 255;
  for (size_t i = 0; i < MAX_PLANS; ++i) {
    if (!plans[i].enabled) continue;
    for (int day = 0; day < 7; ++day) {
      if (!(plans[i].days & (1U << day))) continue;
      int distance = tvsched::positiveModulo(
          day * 1440 + plans[i].minute - now, tvsched::MINUTES_PER_WEEK);
      if (!distance) distance = tvsched::MINUTES_PER_WEEK;
      if (distance < best) {
        best = distance;
        index = static_cast<uint8_t>(i);
      }
    }
  }
  if (index == 255 || after > std::numeric_limits<int64_t>::max() - best)
    return false;
  event = {index, after + best};
  return true;
}

class Runner {
 public:
  Runner() : head_(0), queued_(0), active_(false), step_(0),
             waiting_(false), deadline_(0) {}

  bool enqueue(const Event &event) {
    if (event.plan >= MAX_PLANS || queued_ >= MAX_PLANS) return false;
    queue_[(head_ + queued_) % MAX_PLANS] = event;
    ++queued_;
    return true;
  }

  bool beginNext() {
    if (active_ || !queued_) return false;
    current_ = queue_[head_];
    head_ = (head_ + 1) % MAX_PLANS;
    --queued_;
    active_ = true;
    step_ = 0;
    waiting_ = false;
    sentCommand_ = explicitDelay_ = false;
    return true;
  }

  bool ready(uint32_t now) {
    if (!active_) return false;
    if (waiting_ && static_cast<int32_t>(now - deadline_) < 0) return false;
    waiting_ = false;
    return true;
  }

  void advance() { ++step_; }
  bool canSend(uint32_t now, uint16_t gapSeconds) const {
    return !sentCommand_ || explicitDelay_ ||
      now - lastCommandAt_ >= static_cast<uint32_t>(gapSeconds) * 1000;
  }
  void commandSent(uint32_t now) {
    sentCommand_ = true;
    explicitDelay_ = false;
    lastCommandAt_ = now;
  }
  void explicitDelay() { explicitDelay_ = true; }
  void wait(uint32_t now, uint32_t duration) {
    waiting_ = true;
    deadline_ = now + duration;
  }
  void finish() { active_ = false; waiting_ = false; }
  void stop() { finish(); head_ = queued_ = step_ = 0; }
  bool busy() const { return active_ || queued_ != 0; }
  bool active() const { return active_; }
  size_t queued() const { return queued_; }
  uint8_t step() const { return step_; }
  const Event &current() const { return current_; }

 private:
  Event queue_[MAX_PLANS];
  Event current_{};
  size_t head_;
  size_t queued_;
  bool active_;
  uint8_t step_;
  bool waiting_;
  uint32_t deadline_;
  bool sentCommand_ = false;
  bool explicitDelay_ = false;
  uint32_t lastCommandAt_ = 0;
};

}  // namespace tvcmd
#endif
