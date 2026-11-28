#include <cstdlib>
#include <iostream>
#include <string>
#include "../TVRemote/AccessControl.h"

static unsigned checks = 0;
static void check(bool value, const char *message) {
  ++checks;
  if (!value) { std::cerr << message << '\n'; std::exit(1); }
}

int main() {
  tvaccess::Settings access;
  tvaccess::defaults(access);
  check(tvaccess::valid(access) && !access.requirePassword && !access.password[0],
        "Fresh/recovered settings must allow anonymous management");
  access.requirePassword = 1;
  check(!tvaccess::valid(access), "Cannot enable protection without a password");
  strcpy(access.password, "abcdefgh");
  check(tvaccess::valid(access), "Can enable protection with a valid password");
  access.requirePassword = 0;
  check(tvaccess::valid(access), "Disabling protection can retain an existing password");
  access.requirePassword = 2;
  check(!tvaccess::valid(access), "Reject corrupt protection flag");
  tvaccess::defaults(access);
  memset(access.apSsid, 'x', sizeof(access.apSsid));
  check(!tvaccess::valid(access), "Reject unterminated stored SSID");
  tvaccess::defaults(access);
  memset(access.password, 'x', sizeof(access.password));
  check(!tvaccess::valid(access), "Reject unterminated stored password");
  tvaccess::defaults(access);
  memset(access.apPassword, 'x', sizeof(access.apPassword));
  check(!tvaccess::valid(access), "Reject unterminated stored AP password");
  const std::string ssid32(32, 's'), ssid33(33, 's'), pass63(63, 'p'), pass64(64, 'p');
  check(tvaccess::validSsid(ssid32.c_str(), ssid32.size()), "32-byte SSID accepted");
  check(!tvaccess::validSsid(ssid33.c_str(), ssid33.size()), "33-byte SSID rejected");
  check(!tvaccess::validSsid("", 0), "Empty SSID rejected");
  check(!tvaccess::validSsid("abc\n", 4), "SSID control characters rejected");
  check(!tvaccess::validSsid("a\0b", 3), "Embedded SSID NUL rejected");
  check(tvaccess::validSsid("\xe7\x86\xb1\xe9\xbb\x9e", 6), "UTF-8 SSID accepted");
  check(!tvaccess::validApPassword("1234567", 7), "Short AP password rejected");
  check(tvaccess::validApPassword("12345678", 8), "Minimum AP password accepted");
  check(tvaccess::validApPassword(pass63.c_str(), pass63.size()), "Maximum AP password accepted");
  check(!tvaccess::validApPassword(pass64.c_str(), pass64.size()), "64-byte AP password rejected");
  check(!tvaccess::validApPassword("1234567\n", 8), "AP control characters rejected");
  check(!tvaccess::validApPassword("1234567\xc3\xa9", 9), "Non-ASCII AP password rejected");
  check(tvaccess::validWebPassword("12345\xe7\x86\xb1", 8), "UTF-8 web password byte limit");
  check(!tvaccess::validWebPassword("1234\0abc", 8), "Embedded password NUL rejected");
  check(!tvaccess::validWebPassword("1234567", 7), "Short web password rejected");
  check(!tvaccess::validWebPassword(pass64.c_str(), pass64.size()), "Long web password rejected");

  using Action = tvaccess::ButtonAction;
  tvaccess::ButtonHold hold;
  check(hold.update(false, 0) == Action::None, "Idle does not emit IR");
  hold.update(true, 100);
  check(hold.update(false, 200) == Action::ShortPress, "Short release sends one command");
  check(hold.update(false, 300) == Action::None, "Release does not repeat");
  hold.update(true, 1000);
  check(hold.update(true, 3999) == Action::None, "AP not before three seconds");
  check(hold.update(true, 4000) == Action::OpenAp, "AP at three seconds");
  check(hold.update(true, 10999) == Action::None, "Recovery not before ten seconds");
  check(hold.update(true, 11000) == Action::Recover, "Recovery at ten seconds after AP");
  check(hold.update(true, 21000) == Action::None, "No repeated NVS writes while held");
  check(hold.update(false, 21001) == Action::None, "Recovery release must never emit IR");
  hold.update(true, 22000);
  check(hold.update(false, 25000) == Action::OpenAp, "Three-second release after blocked loop must not emit IR");
  hold.update(true, 30000);
  check(hold.update(true, 33000) == Action::OpenAp, "AP action on subsequent hold");
  check(hold.update(false, 36000) == Action::None, "AP release must never emit IR");
  hold.update(true, UINT32_MAX - 999);
  check(hold.update(true, 1999) == Action::None, "AP deadline does not fire early across rollover");
  check(hold.update(true, 2000) == Action::OpenAp, "Three-second hold across millis rollover");
  check(hold.update(true, 9000) == Action::Recover, "Ten-second hold across millis rollover");
  hold.update(false, 10000);
  hold.update(true, 11000);
  check(hold.update(true, 23000) == Action::Recover, "Delayed loop still recovers once");
  check(hold.update(true, 23001) == Action::None, "Delayed loop must not reopen AP again");
  tvaccess::RecoveryNotice notice;
  check(!notice.active(0), "No white notice before successful recovery");
  notice.succeeded(100);
  check(notice.active(3099) && !notice.active(3100), "White notice lasts exactly three seconds");
  check(!notice.active(3200), "Notice does not restart after expiry");
  notice.succeeded(UINT32_MAX - 999);
  check(notice.active(1999) && !notice.active(2000), "White notice deadline crosses rollover");
  std::cout << "access checks: " << checks << '\n';
}
