#ifndef TV_REMOTE_ACCESS_CONTROL_H
#define TV_REMOTE_ACCESS_CONTROL_H

#include <stdint.h>
#include <string.h>

namespace tvaccess {

static const uint32_t MAGIC = 0x54564131;
static const uint16_t VERSION = 1;

struct Settings {
  uint32_t magic;
  uint16_t version;
  uint8_t requirePassword;
  char password[64];
  char apSsid[33];
  char apPassword[64];
};

inline void defaults(Settings &out) {
  memset(&out, 0, sizeof(out));
  out.magic = MAGIC;
  out.version = VERSION;
  strcpy(out.apSsid, "ATOMLITE");
  strcpy(out.apPassword, "ATOMLITE");
}

inline bool validSsid(const char *value, size_t length) {
  if (!length || length > 32) return false;
  for (size_t i = 0; i < length; ++i)
    if (static_cast<uint8_t>(value[i]) < 32 || value[i] == 127) return false;
  return true;
}

inline bool validWebPassword(const char *value, size_t length) {
  return length >= 8 && length <= 63 && !memchr(value, '\0', length);
}

inline bool validApPassword(const char *value, size_t length) {
  if (length < 8 || length > 63) return false;
  for (size_t i = 0; i < length; ++i)
    if (static_cast<uint8_t>(value[i]) < 32 ||
        static_cast<uint8_t>(value[i]) > 126) return false;
  return true;
}

inline bool valid(const Settings &value) {
  if (value.magic != MAGIC || value.version != VERSION || value.requirePassword > 1 ||
      !memchr(value.password, '\0', sizeof(value.password)) ||
      !memchr(value.apSsid, '\0', sizeof(value.apSsid)) ||
      !memchr(value.apPassword, '\0', sizeof(value.apPassword))) return false;
  const size_t length = strlen(value.password);
  return (!length ? !value.requirePassword : validWebPassword(value.password, length)) &&
    validSsid(value.apSsid, strlen(value.apSsid)) &&
    validApPassword(value.apPassword, strlen(value.apPassword));
}

enum class ButtonAction : uint8_t { None, ShortPress, OpenAp, Recover };

class ButtonHold {
 public:
  ButtonAction update(bool down, uint32_t now) {
    if (down && !pressed_) {
      pressed_ = true;
      opened_ = recovered_ = false;
      pressedAt_ = now;
    } else if (!down && pressed_) {
      pressed_ = false;
      const uint32_t elapsed = now - pressedAt_;
      if (!recovered_ && elapsed >= 10000) {
        opened_ = recovered_ = true;
        return ButtonAction::Recover;
      }
      if (!opened_ && elapsed >= 3000) {
        opened_ = true;
        return ButtonAction::OpenAp;
      }
      return opened_ ? ButtonAction::None : ButtonAction::ShortPress;
    }
    if (!down) return ButtonAction::None;
    const uint32_t elapsed = now - pressedAt_;
    if (!recovered_ && elapsed >= 10000) {
      opened_ = recovered_ = true;
      return ButtonAction::Recover;
    }
    if (!opened_ && elapsed >= 3000) {
      opened_ = true;
      return ButtonAction::OpenAp;
    }
    return ButtonAction::None;
  }

 private:
  bool pressed_ = false;
  bool opened_ = false;
  bool recovered_ = false;
  uint32_t pressedAt_ = 0;
};

class RecoveryNotice {
 public:
  void succeeded(uint32_t now) { startedAt_ = now; active_ = true; }
  bool active(uint32_t now) {
    if (active_ && now - startedAt_ >= 3000) active_ = false;
    return active_;
  }
 private:
  uint32_t startedAt_ = 0;
  bool active_ = false;
};

}  // namespace tvaccess
#endif
