#include "../TVRemote/ClockSync.h"
#include "../TVRemote/CommandEngine.h"
#include <cstdlib>
#include <iostream>

static int checks = 0;
static void check(bool value) {
  ++checks;
  if (!value) { std::cerr << "Failed check " << checks << '\n'; std::exit(1); }
}

static void policyAt(uint32_t base) {
  tvclock::SyncPolicy sync;
  check(sync.due(base));
  check(!sync.synchronized(base));  // Idle callbacks cannot establish trust.
  sync.begin(base);
  check(sync.active() && !sync.due(base));
  check(!sync.synchronized(base + 1));
  check(!sync.expired(base + tvclock::SyncPolicy::CONNECT_MS - 1));
  check(sync.expired(base + tvclock::SyncPolicy::CONNECT_MS));
  check(!sync.connected(base + tvclock::SyncPolicy::CONNECT_MS));
  sync.fail(base + 20000);
  check(sync.failed() && !sync.active());
  check(!sync.synchronized(base + 20001));
  check(sync.remainingSeconds(base + 20000) == 3600);
  check(!sync.due(base + 20000 + tvclock::SyncPolicy::RETRY_MS - 1));
  check(sync.due(base + 20000 + tvclock::SyncPolicy::RETRY_MS));
  sync.begin(base + 20000 + tvclock::SyncPolicy::RETRY_MS);
  check(sync.failed());  // Retrying does not hide the red warning.
  sync.connected(base + 30000 + tvclock::SyncPolicy::RETRY_MS);
  const uint32_t ntpAt = base + 30000 + tvclock::SyncPolicy::RETRY_MS;
  check(sync.phase() == tvclock::Phase::WaitingNtp);
  check(!sync.expired(ntpAt + tvclock::SyncPolicy::NTP_MS - 1));
  check(sync.expired(ntpAt + tvclock::SyncPolicy::NTP_MS));
  check(!sync.synchronized(ntpAt + tvclock::SyncPolicy::NTP_MS));
  sync.fail(ntpAt + 20000);
  check(!sync.synchronized(ntpAt + 20001));
  sync.request();  // Explicit recovery need not wait an hour.
  check(sync.due(ntpAt + 20001));
  sync.begin(ntpAt + 20001);
  sync.request();  // Abnormality while connecting cannot reset its timeout.
  check(sync.expired(ntpAt + 40001));
  check(!sync.connected(ntpAt + 40001));
  sync.fail(ntpAt + 40001);
  sync.request();
  sync.begin(ntpAt + 40002);
  sync.connected(ntpAt + 40003);
  check(sync.synchronized(ntpAt + 40004));
  const uint32_t successAt = ntpAt + 40004;
  check(!sync.failed() && !sync.active());
  check(sync.remainingSeconds(successAt) == 86400);
  check(!sync.due(successAt + tvclock::SyncPolicy::DAILY_MS - 1));
  check(sync.due(successAt + tvclock::SyncPolicy::DAILY_MS));
  check(!sync.synchronized(successAt + 10));
  sync.begin(successAt + tvclock::SyncPolicy::DAILY_MS);
  sync.connected(successAt + tvclock::SyncPolicy::DAILY_MS + 1);
  sync.manualSync(successAt + tvclock::SyncPolicy::DAILY_MS + 2);
  check(!sync.synchronized(successAt + tvclock::SyncPolicy::DAILY_MS + 3));
  check(!sync.failed() && sync.remainingSeconds(successAt + tvclock::SyncPolicy::DAILY_MS + 2) == 86400);
  sync.request();
  check(sync.due(successAt + tvclock::SyncPolicy::DAILY_MS + 3));
}

int main() {
  policyAt(100);
  policyAt(UINT32_MAX - 10000);  // All connection/retry/daily deadlines cross rollover.
  for (tvcmd::LedMode mode : {tvcmd::LedMode::Status, tvcmd::LedMode::Off, tvcmd::LedMode::Color}) {
    for (uint8_t brightness : {0, 128, 255}) {
      const tvcmd::Led normal = {mode, brightness, 255, 40, 12};
      tvcmd::Led led = tvcmd::visibleLed(normal, true, true, true, 499);
      check(led.blue == 255 && led.red == 0 && led.brightness == 64);
      led = tvcmd::visibleLed(normal, true, true, true, 500);
      check(led.brightness == 0);
      led = tvcmd::visibleLed(normal, true, false, false, 1000);
      check(led.blue == 255 && led.brightness == 64);
      led = tvcmd::visibleLed(normal, false, true, false, 1000);
      check(led.red == 255 && led.blue == 0 && led.brightness == 64);
      led = tvcmd::visibleLed(normal, false, false, false, 1000);
      check(led.brightness == 0);
      led = tvcmd::visibleLed(normal, false, false, true, 1000);
      check(mode == tvcmd::LedMode::Off ? led.brightness == 0 : led.brightness == brightness);
      if (mode == tvcmd::LedMode::Status) check(led.green == 255 && led.red == 0);
      if (mode == tvcmd::LedMode::Color) check(led.red == 255 && led.green == 40 && led.blue == 12);
      led = tvcmd::visibleLed(normal, true, true, false, 99, true);
      check(led.green == 255 && led.red == 0 && led.blue == 0 && led.brightness == 64);
      check(tvcmd::visibleLed(normal, true, true, false, 100, true).brightness == 0);
      check(tvcmd::visibleLed(normal, false, false, true, 200, true).brightness == 64);
      check(tvcmd::visibleLed(normal, false, false, true, 300, true).brightness == 0);
      led = tvcmd::visibleLed(normal, true, false, true, 400, false);
      check(led.blue == 255 && led.green == 0);  // Execution ending restores AP indication.
      led = tvcmd::visibleLed(normal,true,true,false,100,true,true);
      check(led.brightness == 64 && led.red == 255 && led.green == 255 && led.blue == 255);
    }
  }
  std::cout << checks << " clock/indicator checks passed\n";
}
