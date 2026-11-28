#pragma once
#include <stdint.h>

namespace tvclock {

enum class Phase : uint8_t { Idle, Connecting, WaitingNtp, Failed };

class SyncPolicy {
 public:
  static const uint32_t DAILY_MS = 24UL * 60 * 60 * 1000;
  static const uint32_t RETRY_MS = 60UL * 60 * 1000;
  static const uint32_t CONNECT_MS = 20000;
  static const uint32_t NTP_MS = 20000;

  Phase phase() const { return phase_; }
  bool active() const {
    return phase_ == Phase::Connecting || phase_ == Phase::WaitingNtp;
  }
  bool failed() const { return failed_; }
  void request() { if (!active()) requested_ = true; }
  bool due(uint32_t now) const {
    return !active() && (requested_ ||
        now - markedAt_ >= (failed_ ? RETRY_MS : DAILY_MS));
  }
  uint32_t remainingSeconds(uint32_t now) const {
    if (active() || due(now)) return 0;
    const uint32_t interval = failed_ ? RETRY_MS : DAILY_MS;
    return (interval - (now - markedAt_) + 999) / 1000;
  }
  void begin(uint32_t now) {
    phase_ = Phase::Connecting;
    markedAt_ = now;
    requested_ = false;
  }
  bool connected(uint32_t now) {
    if (phase_ != Phase::Connecting || expired(now)) return false;
    phase_ = Phase::WaitingNtp;
    markedAt_ = now;
    return true;
  }
  bool expired(uint32_t now) const {
    return active() && now - markedAt_ >=
        (phase_ == Phase::Connecting ? CONNECT_MS : NTP_MS);
  }
  // Only a notification from the current NTP acquisition can complete it.
  bool synchronized(uint32_t now) {
    if (phase_ != Phase::WaitingNtp || expired(now)) return false;
    manualSync(now);
    return true;
  }
  void manualSync(uint32_t now) {
    phase_ = Phase::Idle;
    markedAt_ = now;
    requested_ = failed_ = false;
  }
  void fail(uint32_t now) {
    phase_ = Phase::Failed;
    markedAt_ = now;
    requested_ = false;
    failed_ = true;
  }

 private:
  Phase phase_ = Phase::Idle;
  uint32_t markedAt_ = 0;
  bool requested_ = true;
  bool failed_ = false;
};

}  // namespace tvclock
