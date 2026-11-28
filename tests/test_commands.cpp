#include "../TVRemote/CommandEngine.h"
#include <assert.h>
#include <iostream>
#include <string>
#include <string.h>

namespace {
int checks = 0;
void check(bool result) { ++checks; assert(result); }
const int64_t SUNDAY = 29921280;

void testRc6() {
  const uint8_t codes[] = {0x0C, 0x57, 0x58, 0x5C};
  for (uint8_t code : codes) {
    check(tvcmd::rc6Frame(0, code, false) == code);
    check(tvcmd::rc6Frame(0, code, true) == (0x10000UL | code));
  }
  check(tvcmd::rc6Frame(0xFF, 0xFF, true) == 0x1FFFFUL);
  check(tvcmd::rc6Frame(0x12, 0x34, false) == 0x1234UL);
  tvcmd::Command command{};
  command.enabled = true;
  strcpy(command.name, "RC6");
  command.protocol = tvcmd::Protocol::Rc6;
  check(tvcmd::validCommand(command));  // RC6 command/address zero are valid.
  command.protocol = tvcmd::Protocol::Nec;
  check(!tvcmd::validCommand(command));
  command.code = 0x00FFE01F;
  check(tvcmd::validCommand(command));
  command.name[0] = 0;
  check(!tvcmd::validCommand(command));
  command.enabled = false;
  memset(command.name, 'x', sizeof(command.name));
  check(!tvcmd::validCommand(command));  // Even disabled names must be bounded.
}

void testValidation() {
  tvcmd::Command commands[tvcmd::MAX_COMMANDS]{};
  commands[0].enabled = true;
  strcpy(commands[0].name, "Up");
  commands[0].protocol = tvcmd::Protocol::Rc6;
  tvcmd::Plan plan{};
  plan.enabled = true;
  strcpy(plan.name, "Morning");
  plan.days = 2;
  plan.minute = 480;
  plan.count = 3;
  plan.steps[0].kind = tvcmd::StepKind::Command;
  plan.steps[1].kind = tvcmd::StepKind::Delay;
  plan.steps[1].seconds = 2;
  plan.steps[2] = plan.steps[0];  // Same command twice is intentional.
  check(tvcmd::validPlan(plan, commands));
  plan.steps[0].command = 24;
  check(!tvcmd::validPlan(plan, commands));
  plan.steps[0].command = 1;
  check(!tvcmd::validPlan(plan, commands));  // Unconfigured reference.
  plan.steps[0].command = 0;
  plan.steps[1].seconds = 0;
  check(tvcmd::validPlan(plan, commands));
  plan.steps[1].seconds = 3600;
  check(tvcmd::validPlan(plan, commands));
  plan.steps[2] = plan.steps[1];
  plan.steps[2].seconds = 1;
  check(!tvcmd::validPlan(plan, commands));  // Aggregate delay cap.
  plan.steps[2] = plan.steps[0];
  plan.count = 4;
  plan.steps[3].kind = tvcmd::StepKind::Led;
  plan.steps[3].led.mode = tvcmd::LedMode::Off;
  check(!tvcmd::validPlan(plan, commands));
  check(tvcmd::validPlan(plan, commands, true));
  check(tvcmd::removeLegacyLed(plan));
  check(plan.count == 3 && !plan.enabled && plan.steps[2].kind == tvcmd::StepKind::Command);
  check(plan.minute == 480 && plan.days == 2 && strcmp(plan.name, "Morning") == 0);
  check(!tvcmd::removeLegacyLed(plan));
  plan.enabled = true;
  plan.days = 0;
  check(!tvcmd::validPlan(plan, commands));
  plan.enabled = false;
  check(tvcmd::validPlan(plan, commands));
  plan.minute = 1440;
  check(!tvcmd::validPlan(plan, commands));
  plan.minute = 0;
  plan.count = 33;
  check(!tvcmd::validPlan(plan, commands));
}

void testWeeklyTriggers() {
  tvcmd::Plan plans[tvcmd::MAX_PLANS]{};
  plans[0].enabled = plans[1].enabled = true;
  plans[0].days = plans[1].days = 1U << 6;
  plans[0].minute = plans[1].minute = 1439;
  const int64_t saturday = SUNDAY + 6 * 1440 + 1439;
  check(tvcmd::matches(plans[0], saturday));
  check(tvcmd::matches(plans[1], saturday));  // Simultaneous plans are allowed.
  check(!tvcmd::matches(plans[0], saturday + 1));  // No implicit end event.
  check(!tvcmd::matches(plans[0], saturday - 1));
  tvcmd::Event next{};
  check(tvcmd::nextEvent(plans, saturday - 1, next));
  check(next.plan == 0 && next.epochMinute == saturday);
  check(tvcmd::nextEvent(plans, saturday, next));
  check(next.epochMinute == saturday + 10080);
  plans[2].enabled = true;
  plans[2].days = 1;
  plans[2].minute = 0;
  check(tvcmd::nextEvent(plans, saturday, next));
  check(next.plan == 2 && next.epochMinute == saturday + 1);
  check(!tvcmd::nextEvent(plans, std::numeric_limits<int64_t>::max(), next));
}

void testLegacyRemoval() {
  tvcmd::Command commands[tvcmd::MAX_COMMANDS]{};
  commands[0].enabled = true;
  strcpy(commands[0].name, "Up");
  commands[0].protocol = tvcmd::Protocol::Rc6;
  tvcmd::Plan plan{};
  plan.enabled = true;
  strcpy(plan.name, "Legacy");
  plan.days = 62;
  plan.minute = 480;
  plan.count = 6;
  plan.steps[0].kind = plan.steps[1].kind = plan.steps[4].kind =
    plan.steps[5].kind = tvcmd::StepKind::Led;
  plan.steps[2].kind = tvcmd::StepKind::Command;
  plan.steps[3].kind = tvcmd::StepKind::Delay;
  plan.steps[3].seconds = 2;
  check(tvcmd::validPlan(plan, commands, true));
  check(tvcmd::removeLegacyLed(plan));
  check(!plan.enabled && plan.count == 2 && plan.steps[0].kind == tvcmd::StepKind::Command &&
        plan.steps[1].kind == tvcmd::StepKind::Delay && plan.steps[1].seconds == 2);
  check(tvcmd::validPlan(plan, commands));
  const tvcmd::Plan unchanged = plan;
  check(!tvcmd::removeLegacyLed(plan) && memcmp(&plan, &unchanged, sizeof(plan)) == 0);
  plan.enabled = true;
  plan.count = 2;
  plan.steps[0].kind = plan.steps[1].kind = tvcmd::StepKind::Led;
  check(tvcmd::removeLegacyLed(plan) && !plan.enabled && plan.count == 0);
  check(tvcmd::validPlan(plan, commands));
  plan.count = 1;
  plan.steps[0].kind = static_cast<tvcmd::StepKind>(9);
  check(!tvcmd::validPlan(plan, commands, true));  // Unknown kinds are not migrated silently.
  plan.steps[0].kind = tvcmd::StepKind::Led;
  plan.steps[0].led.mode = static_cast<tvcmd::LedMode>(9);
  check(!tvcmd::validPlan(plan, commands, true));
}

void testStepInput() {
  tvcmd::Plan plan{};
  const char *input = "C,0;D,2;C,1;D,2;C,2;C,2;C,3";
  check(tvcmd::parseSteps(input, strlen(input), plan));
  check(plan.count == 7);
  check(plan.steps[1].seconds == 2 && plan.steps[3].seconds == 2);
  check(plan.steps[4].command == 2 && plan.steps[5].command == 2);
  check(!tvcmd::parseSteps("L,color,128,255,0,64", 20, plan));
  check(tvcmd::parseSteps("C,0;D,0;C,0", 11, plan) && plan.steps[1].seconds == 0);
  const char *bad[] = {"C,24", "C,-1", "C,0,", "D,-1", "D,3601", "C,0;",
                       ";C,0", "C,0;;D,1", "L,color,256,0,0,0",
                       "L,other,0,0,0,0", "L,off,0,0,0", "D,1.5",
                       "D,4294967296", "C,0,extra", "L,color,0,0,0,0,0"};
  for (const char *value : bad)
    check(!tvcmd::parseSteps(value, strlen(value), plan));
  check(tvcmd::parseSteps("", 0, plan) && plan.count == 0);
  const char nul[] = {'C', ',', '0', '\0', ';', 'D', ',', '1'};
  check(!tvcmd::parseSteps(nul, sizeof(nul), plan));
  std::string full;
  for (size_t i = 0; i < 32; ++i) full += i ? ";C,0" : "C,0";
  check(tvcmd::parseSteps(full.c_str(), full.size(), plan) && plan.count == 32);
  full += ";C,0";
  check(!tvcmd::parseSteps(full.c_str(), full.size(), plan));
}

void testRunnerQueueAndTiming() {
  tvcmd::Runner runner;
  check(!runner.busy());
  check(!runner.ready(0));
  check(!runner.enqueue({8, SUNDAY}));
  for (uint8_t i = 0; i < 8; ++i) check(runner.enqueue({i, SUNDAY}));
  check(!runner.enqueue({0, SUNDAY + 1}));
  check(runner.beginNext());
  check(runner.current().plan == 0 && runner.queued() == 7);
  check(!runner.beginNext());  // Never interleave.
  check(runner.ready(100));
  runner.advance();
  runner.wait(100, 2000);
  check(runner.step() == 1);
  check(!runner.ready(2099));
  check(runner.ready(2100));
  runner.finish();
  check(runner.beginNext());
  check(runner.current().plan == 1);
  const uint32_t start = std::numeric_limits<uint32_t>::max() - 999;
  runner.wait(start, 2000);
  check(!runner.ready(999));
  check(runner.ready(1000));  // Exact deadline across millis wrap.
  runner.finish();
  for (uint8_t i = 2; i < 8; ++i) {
    check(runner.beginNext());
    check(runner.current().plan == i);
    runner.finish();
  }

  check(!runner.busy());
  check(runner.enqueue({0, SUNDAY}));
  check(runner.beginNext());
  check(runner.enqueue({1, SUNDAY}));
  runner.wait(0, 3600000);
  check(!runner.ready(3599999));
  check(runner.ready(3600000));
  runner.stop();
  check(!runner.busy() && !runner.active() && runner.queued() == 0);
  check(!runner.beginNext());
}

void testCommandSpacing() {
  tvcmd::Runner runner;
  runner.enqueue({0,0}); runner.beginNext();
  check(runner.canSend(100,2));
  runner.commandSent(100);
  check(!runner.canSend(2099,2) && runner.canSend(2100,2));
  check(runner.canSend(100,0));
  runner.explicitDelay(); runner.wait(101,500);
  check(!runner.ready(600) && runner.ready(601));
  check(runner.canSend(601,2));
  runner.commandSent(601);
  check(!runner.canSend(2600,2) && runner.canSend(2601,2));
  runner.explicitDelay(); runner.wait(602,0);
  check(runner.ready(602) && runner.canSend(602,2));
  runner.commandSent(UINT32_MAX-999);
  check(!runner.canSend(999,2) && runner.canSend(1000,2));
  runner.finish(); runner.enqueue({1,0}); runner.beginNext();
  check(runner.canSend(1000,3600));
}
}  // namespace

int main() {
  testRc6();
  testValidation();
  testLegacyRemoval();
  testWeeklyTriggers();
  testStepInput();
  testRunnerQueueAndTiming();
  testCommandSpacing();
  std::cout << "CommandEngine: " << checks << " checks passed\n";
}
