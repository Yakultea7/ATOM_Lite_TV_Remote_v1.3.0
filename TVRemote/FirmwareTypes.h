#ifndef TV_REMOTE_FIRMWARE_TYPES_H
#define TV_REMOTE_FIRMWARE_TYPES_H

#include <Arduino.h>
#include "CommandEngine.h"

struct LegacySettings {
  uint32_t magic;
  uint16_t version;
  uint8_t powerMode;  // 0: toggle, 1: independently verified NEC on/off codes.
  bool timerEnabled;
  char ssid[33];      // Wi-Fi byte limits, not character counts.
  char wifiPassword[65];
  uint32_t toggleCode;
  uint32_t onCode;
  uint32_t offCode;
  tvsched::Slot slots[tvsched::MAX_SLOTS];
};

struct LegacySequenceSettings {
  uint32_t magic;
  uint16_t version;
  bool timerEnabled;
  char ssid[33];
  char wifiPassword[65];
  uint8_t buttonCommand;
  tvcmd::Led led;
  tvcmd::Command commands[tvcmd::MAX_COMMANDS];
  tvcmd::Plan plans[tvcmd::MAX_PLANS];
};

struct Settings {
  uint32_t magic;
  uint16_t version;
  bool timerEnabled;
  char ssid[33];
  char wifiPassword[65];
  uint8_t buttonCommand;
  tvcmd::Led led;
  tvcmd::Command commands[tvcmd::MAX_COMMANDS];
  tvcmd::Plan plans[tvcmd::MAX_PLANS];
  uint16_t commandGapSeconds[tvcmd::MAX_PLANS];
};

struct ReceiptBlob {
  uint32_t magic;
  uint16_t version;
  int64_t lastRun[tvcmd::MAX_PLANS];
};

struct Session {
  String id;
  String csrf;
  uint32_t lastUsed;
};

#endif
