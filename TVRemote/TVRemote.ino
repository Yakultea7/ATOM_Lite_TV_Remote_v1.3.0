/*
 * ATOM Lite TV Remote, 1.3.0
 * Target: ORIGINAL ESP32-PICO ATOM Lite, NOT AtomS3 / C6.
 * Build: esp32:esp32:m5stack_atom, Arduino ESP32 3.3.13,
 *        IRremoteESP8266 2.9.0. See README_zh-TW.md.
 *
 * Keep all .h files next to this sketch. No cloud service or CDN is used.
 * An IR transmission is not an acknowledgement from the television.
 */
#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <DNSServer.h>
#include <ESPmDNS.h>
#include <Preferences.h>
#include <IRremoteESP8266.h>
#include <IRsend.h>
#include <esp_arduino_version.h>
#include <esp_sntp.h>
#include <esp_system.h>
#include <time.h>
#include <sys/time.h>
#include <atomic>
#include <memory>
#include <new>
#include "FirmwareTypes.h"
#include "ClockSync.h"
#include "AccessControl.h"
#include "WebUi.h"

#if !defined(CONFIG_IDF_TARGET_ESP32)
#error "Select the ORIGINAL ESP32 M5Atom board; this sketch is not for S3/C6."
#endif

static const char *FIRMWARE = "1.3.0";
static const uint8_t IR_PIN = 12;
static const uint8_t BUTTON_PIN = 39;  // Board has an external pull-up.
static const uint8_t RGB_PIN = 27;
static const char *HOST_NAME = "tv-remote";
static const char *TZ_TAIWAN = "CST-8";  // POSIX sign: UTC+8.
static const uint32_t SETTINGS_MAGIC = 0x54565232;
static const uint32_t RECEIPT_MAGIC = 0x54564532;
static const uint16_t SCHEMA_VERSION = 2;
static const uint16_t SETTINGS_VERSION = 3;
static const uint32_t IR_GUARD_MS = 1200;
static const uint32_t SESSION_IDLE_MS = 8UL * 60 * 60 * 1000;
static const int64_t MIN_CLOCK = 1704067200LL;  // 2024-01-01 UTC.
static const int64_t MAX_CLOCK = 4102444800LL;  // 2100-01-01 UTC.

IRsend irsend(IR_PIN);
WebServer server(80);
DNSServer dns;
Preferences preferences;
Settings settings;
tvaccess::RecoveryNotice recoveryNotice;
ReceiptBlob receipts;
tvsched::ClockGate clockGate;
tvclock::SyncPolicy clockSync;
tvcmd::Runner runner;
tvcmd::Led currentLed;
bool rc6Toggle = false;
Session sessions[3];
tvaccess::Settings accessSettings;
bool nvsOpen = false;
bool storageHealthy = true;
bool configPersisted = true;
bool receiptPersisted = true;
bool adminPersisted = true;
bool apRunning = false;
bool mdnsRunning = false;
bool pendingWifiTrial = false;
bool trialNeedsStart = false;
bool trialDisconnecting = false;
bool trialWasConnected = false;
bool apRequested = false;
bool closeApRequested = false;
bool apCloseFailed = false;
uint8_t apCloseAttempts = 0;
bool radioFault = false;
bool gotClock = false;
bool ntpClockAccepted = false;
bool apRestartRequested = false;
bool factoryRestartRequested = false;
uint32_t maintenanceAt = 0;
bool everSentIr = false;
bool rollbackBlocked = false;
char trialSsid[33] = {};
char trialPassword[65] = {};
uint32_t applyTrialAt = 0;
uint32_t trialDisconnectAt = 0;
uint32_t trialDisconnectBaseline = 0;
uint32_t trialIpBaseline = 0;
uint32_t closeApAt = 0;
uint32_t nextRadioTryAt = 0;
uint32_t lastIrAt = 0;
uint32_t lastLoginFailureAt = 0;
uint8_t failedLogins = 0;
time_t lastSyncEpoch = 0;
String clockSource = "尚未校時";
String wifiMessage = "尚未設定家用 Wi-Fi";
String lastEvent = "尚未發出紅外線指令";
String eventLog[16];
uint8_t logHead = 0;
uint8_t logCount = 0;
std::atomic<bool> ntpNotified(false);
std::atomic<bool> ntpAccepting(false);
std::atomic<uint32_t> ntpReceivedAt(0);
std::atomic<uint32_t> stationDisconnectCount(0);
std::atomic<uint32_t> stationGotIpCount(0);

static bool reached(uint32_t now, uint32_t deadline) {
  return static_cast<int32_t>(now - deadline) >= 0;
}

static String tokenHex() {
  char out[33];
  snprintf(out, sizeof(out), "%08lx%08lx%08lx%08lx",
           static_cast<unsigned long>(esp_random()),
           static_cast<unsigned long>(esp_random()),
           static_cast<unsigned long>(esp_random()),
           static_cast<unsigned long>(esp_random()));
  return String(out);
}

static bool equalSecret(const String &a, const String &b) {
  if (a.length() != b.length()) return false;
  uint8_t different = 0;
  for (size_t i = 0; i < a.length(); ++i) different |= a[i] ^ b[i];
  return different == 0;
}

static bool containsNul(const String &s) {
  // indexOf('\0') also finds the terminating C-string byte on some cores.
  for (size_t i = 0; i < s.length(); ++i) if (s[i] == '\0') return true;
  return false;
}

static String jsonQuote(const String &s) {
  String out;
  out.reserve(s.length() + 8);
  out += '"';
  for (size_t i = 0; i < s.length(); ++i) {
    const uint8_t c = static_cast<uint8_t>(s[i]);
    if (c == '"') out += "\\\"";
    else if (c == '\\') out += "\\\\";
    else if (c == '\n') out += "\\n";
    else if (c == '\r') out += "\\r";
    else if (c == '\t') out += "\\t";
    else if (c < 0x20) {
      char escaped[7];
      snprintf(escaped, sizeof(escaped), "\\u%04x", c);
      out += escaped;
    } else out += static_cast<char>(c);
  }
  out += '"';
  return out;
}

static String formatTime(time_t value) {
  if (static_cast<int64_t>(value) < MIN_CLOCK ||
      static_cast<int64_t>(value) >= MAX_CLOCK) return "尚未校時";
  struct tm local;
  localtime_r(&value, &local);
  char buf[40];
  strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S", &local);
  static const char *days[] = {"日", "一", "二", "三", "四", "五", "六"};
  return String(buf) + "（週" + days[local.tm_wday] + "）";
}

static bool clockValid(time_t now) {
  return gotClock && static_cast<int64_t>(now) >= MIN_CLOCK &&
         static_cast<int64_t>(now) < MAX_CLOCK;
}

static void logEvent(const String &message) {
  time_t now = time(nullptr);
  String prefix = clockValid(now) ? formatTime(now) : String("開機 ") + millis() / 1000 + " 秒";
  String line = prefix + "｜" + message;
  eventLog[logHead] = line;
  logHead = (logHead + 1) % 16;
  if (logCount < 16) ++logCount;
  Serial.println(line);
}

static void responseHeaders() {
  server.sendHeader("Cache-Control", "no-store");
  server.sendHeader("X-Content-Type-Options", "nosniff");
  server.sendHeader("X-Frame-Options", "DENY");
  server.sendHeader("Referrer-Policy", "no-referrer");
  server.sendHeader("Content-Security-Policy",
                    "default-src 'self'; script-src 'self' 'unsafe-inline'; "
                    "style-src 'self' 'unsafe-inline'; img-src 'self' data:; "
                    "connect-src 'self'; frame-ancestors 'none'; base-uri 'none'; form-action 'self'");
}

static void replyJson(int code, bool ok, const String &message) {
  responseHeaders();
  server.send(code, "application/json; charset=utf-8",
              String("{\"ok\":") + (ok ? "true" : "false") +
              ",\"message\":" + jsonQuote(message) + "}");
}

static int createSession() {
  const uint32_t now = millis();
  int index = 0;
  for (int i = 0; i < 3; ++i) {
    if (!sessions[i].id.length()) { index = i; break; }
    if (now - sessions[i].lastUsed > now - sessions[index].lastUsed) index = i;
  }
  sessions[index].id = tokenHex();
  sessions[index].csrf = tokenHex();
  sessions[index].lastUsed = now;
  server.sendHeader("Set-Cookie", "tvsession=" + sessions[index].id +
                    "; Path=/; HttpOnly; SameSite=Strict");
  return index;
}

static void clearSessions() {
  for (Session &session : sessions) session = Session{};
  failedLogins = 0;
}

static int sessionIndex() {
  const String cookie = server.header("Cookie");
  String id;
  int start = 0;
  while (start < static_cast<int>(cookie.length())) {
    int end = cookie.indexOf(';', start);
    if (end < 0) end = cookie.length();
    String pair = cookie.substring(start, end);
    pair.trim();
    if (pair.startsWith("tvsession=")) id = pair.substring(10);
    start = end + 1;
  }
  if (id.length() != 32) return -1;
  const uint32_t now = millis();
  for (uint8_t i = 0; i < 3; ++i) {
    if (sessions[i].id.length() && now - sessions[i].lastUsed >= SESSION_IDLE_MS)
      sessions[i] = Session{};
    if (equalSecret(id, sessions[i].id)) {
      sessions[i].lastUsed = now;
      return i;
    }
  }
  return -1;
}

static void expireSessions() {
  static uint32_t lastScan = 0;
  const uint32_t now = millis();
  if (now - lastScan < 1000) return;
  lastScan = now;
  for (uint8_t i = 0; i < 3; ++i)
    if (sessions[i].id.length() && now - sessions[i].lastUsed >= SESSION_IDLE_MS)
      sessions[i] = Session{};
}

static int requireSession(bool write) {
  int idx = sessionIndex();
  if (idx < 0 && !accessSettings.requirePassword && !write) idx = createSession();
  if (idx < 0) {
    replyJson(401, false, "登入已過期，請重新登入。");
    return -1;
  }
  if (write) {
    if (apRestartRequested || factoryRestartRequested || closeApRequested) {
      replyJson(409, false, "熱點正在關閉／重啟或裝置正在重置，請稍候確認結果或重新連線。");
      return -1;
    }
    if (server.method() != HTTP_POST) {
      replyJson(405, false, "此操作必須使用 POST。");
      return -1;
    }
    if (!equalSecret(server.header("X-CSRF-Token"), sessions[idx].csrf)) {
      replyJson(403, false, "頁面驗證已失效，請重新整理後操作。");
      return -1;
    }
    const String origin = server.header("Origin");
    if (origin.length() && origin != String("http://") + server.hostHeader()) {
      replyJson(403, false, "拒絕來自其他網站的操作。");
      return -1;
    }
    size_t total = 0;
    for (int i = 0; i < server.args(); ++i)
      total += server.argName(i).length() + server.arg(i).length();
    if (server.args() > 400 || total > 24576) {
      replyJson(413, false, "提交的設定過大。");
      return -1;
    }
  }
  return idx;
}

static void defaultSettings(Settings &out) {
  memset(&out, 0, sizeof(out));
  out.magic = SETTINGS_MAGIC;
  out.version = SETTINGS_VERSION;
  out.buttonCommand = 255;
  out.led = {tvcmd::LedMode::Status, 64, 0, 255, 0};
  for (size_t i = 0; i < tvcmd::MAX_PLANS; ++i) {
    out.plans[i].days = 0x3E;
    out.plans[i].minute = 8 * 60;
    out.commandGapSeconds[i] = 2;
  }
  out.timerEnabled = false;
}

static bool isHex(char c) {
  return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
}

static bool validWifiPassword(const String &p) {
  if (p.length() == 0) return true;
  if (p.length() >= 8 && p.length() <= 63) return true;
  if (p.length() != 64) return false;
  for (size_t i = 0; i < p.length(); ++i) if (!isHex(p[i])) return false;
  return true;
}

static bool validSettings(const Settings &s, bool allowLegacyLed = false) {
  if (s.magic != SETTINGS_MAGIC || s.version != SETTINGS_VERSION)
    return false;
  if (!memchr(s.ssid, '\0', sizeof(s.ssid)) ||
      !memchr(s.wifiPassword, '\0', sizeof(s.wifiPassword))) return false;
  if (!validWifiPassword(String(s.wifiPassword))) return false;
  if (!tvcmd::validLed(s.led)) return false;
  for (size_t i = 0; i < tvcmd::MAX_COMMANDS; ++i)
    if (!tvcmd::validCommand(s.commands[i])) return false;
  if (s.buttonCommand != 255 &&
      (s.buttonCommand >= tvcmd::MAX_COMMANDS || !s.commands[s.buttonCommand].enabled))
    return false;
  bool any = false;
  for (size_t i = 0; i < tvcmd::MAX_PLANS; ++i) {
    if (s.commandGapSeconds[i] > tvcmd::MAX_DELAY_SECONDS) return false;
    if (!tvcmd::validPlan(s.plans[i], s.commands, allowLegacyLed)) return false;
    any |= s.plans[i].enabled;
  }
  return !s.timerEnabled || any;
}

static void updateStorageHealth() {
  storageHealthy = nvsOpen && configPersisted && receiptPersisted && adminPersisted;
}

static bool saveAccess(const tvaccess::Settings &candidate) {
  if (!tvaccess::valid(candidate)) {
    logEvent("網頁／熱點設定驗證失敗，未寫入。");
    return false;
  }
  if (!nvsOpen || preferences.putBytes("access1", &candidate, sizeof(candidate)) != sizeof(candidate)) {
    adminPersisted = false;
    updateStorageHealth();
    logEvent("網頁／熱點設定寫入失敗，保留原設定。");
    return false;
  }
  accessSettings = candidate;
  adminPersisted = true;
  updateStorageHealth();
  return true;
}

static bool writeFactoryDefaults() {
  // Boot recovery already has a Settings-sized load frame on the task stack.
  std::unique_ptr<Settings> cleanSettings(new (std::nothrow) Settings);
  if (!cleanSettings) { logEvent("出廠重置失敗：可用記憶體不足。"); return false; }
  defaultSettings(*cleanSettings);
  ReceiptBlob cleanReceipts{};
  cleanReceipts.magic = RECEIPT_MAGIC;
  cleanReceipts.version = SCHEMA_VERSION;
  tvaccess::Settings cleanAccess;
  tvaccess::defaults(cleanAccess);
  Preferences old;
  if (!old.begin("tv-remote", false)) {
    logEvent("出廠重置失敗：無法開啟舊版儲存空間。");
    return false;
  }
  const bool cleared = old.clear();
  old.end();
  if (!cleared) { logEvent("出廠重置失敗：無法清除舊版 Wi-Fi。"); return false; }
  // Keep the reset marker until all defaults and legacy cleanup are durable.
  if (preferences.putBytes("config2", cleanSettings.get(), sizeof(*cleanSettings)) != sizeof(*cleanSettings) ||
      preferences.putBytes("runs2", &cleanReceipts, sizeof(cleanReceipts)) != sizeof(cleanReceipts) ||
      preferences.putBytes("access1", &cleanAccess, sizeof(cleanAccess)) != sizeof(cleanAccess)) {
    logEvent("出廠重置失敗：無法保存預設設定，重啟後會繼續重置。");
    return false;
  }
  for (const char *key : {"config", "receipts", "admin"}) {
    if (preferences.isKey(key) && !preferences.remove(key)) {
      logEvent("出廠重置失敗：無法清除舊版設定，重啟後會繼續重置。");
      return false;
    }
  }
  if (preferences.putBool("openApBoot", true) != 1 || !preferences.remove("factoryReset")) {
    logEvent("出廠重置失敗：無法保存完成狀態，重啟後會繼續重置。");
    return false;
  }
  settings = *cleanSettings;
  receipts = cleanReceipts;
  accessSettings = cleanAccess;
  configPersisted = receiptPersisted = adminPersisted = true;
  updateStorageHealth();
  return true;
}

static bool saveSettings(const Settings &candidate) {
  if (!validSettings(candidate)) return false;
  if (!memcmp(&candidate, &settings, sizeof(settings)) && configPersisted) return true;
  if (!nvsOpen || preferences.putBytes("config2", &candidate, sizeof(candidate)) != sizeof(candidate)) {
    configPersisted = false;
    updateStorageHealth();
    logEvent("設定寫入失敗；保留原本有效設定。");
    return false;
  }
  settings = candidate;
  configPersisted = true;
  updateStorageHealth();
  return true;
}

static bool saveReceipts(const ReceiptBlob &candidate) {
  if (!nvsOpen || preferences.putBytes("runs2", &candidate, sizeof(candidate)) != sizeof(candidate)) {
    receiptPersisted = false;
    updateStorageHealth();
    logEvent("執行紀錄無法寫入；自動排程暫停，請查看前後事件訊息。");
    return false;
  }
  receipts = candidate;
  receiptPersisted = true;
  updateStorageHealth();
  return true;
}

static bool removeLegacyLedSteps() {
  bool removed = false;
  bool enabled = false;
  for (tvcmd::Plan &plan : settings.plans) {
    removed |= tvcmd::removeLegacyLed(plan);
    enabled |= plan.enabled;
  }
  if (!removed) return false;
  settings.timerEnabled = settings.timerEnabled && enabled;
  configPersisted = false;
  logEvent("已移除舊排程 LED 步驟並停用受影響排程；紅外線與延遲保留，請確認後重新啟用。");
  if (!saveSettings(settings))
    logEvent("舊 LED 步驟移除結果未能保存；所有排程暫停，請重新儲存排程。");
  return true;
}

static bool upgradeSequenceSettings(const LegacySequenceSettings &old, Settings &candidate) {
  if (old.magic != SETTINGS_MAGIC || old.version != 2) return false;
  defaultSettings(candidate);
  candidate.timerEnabled = old.timerEnabled;
  memcpy(candidate.ssid, old.ssid, sizeof(candidate.ssid));
  memcpy(candidate.wifiPassword, old.wifiPassword, sizeof(candidate.wifiPassword));
  candidate.buttonCommand = old.buttonCommand;
  candidate.led = old.led;
  memcpy(candidate.commands, old.commands, sizeof(candidate.commands));
  memcpy(candidate.plans, old.plans, sizeof(candidate.plans));
  return validSettings(candidate, true);
}

static void loadStorage() {
  defaultSettings(settings);
  tvaccess::defaults(accessSettings);
  memset(&receipts, 0, sizeof(receipts));
  receipts.magic = RECEIPT_MAGIC;
  receipts.version = SCHEMA_VERSION;
  nvsOpen = preferences.begin("tvremote2", false);
  storageHealthy = nvsOpen;
  if (nvsOpen && preferences.getBool("factoryReset", false) && !writeFactoryDefaults()) {
    configPersisted = receiptPersisted = adminPersisted = false;
    accessSettings.requirePassword = 1;
    tokenHex().substring(0, 16).toCharArray(accessSettings.password, sizeof(accessSettings.password));
    currentLed = settings.led;
    updateStorageHealth();
    return;
  }
  if (nvsOpen) {
    Settings stored{};
    if (preferences.getBytesLength("config2") == sizeof(stored) &&
        preferences.getBytes("config2", &stored, sizeof(stored)) == sizeof(stored) && validSettings(stored, true)) {
      settings = stored;
      removeLegacyLedSteps();
    } else if (preferences.getBytesLength("config2") == sizeof(LegacySequenceSettings)) {
      // Two full settings blobs would exceed the ESP32 setup task's stack.
      std::unique_ptr<LegacySequenceSettings> old(new (std::nothrow) LegacySequenceSettings{});
      if (!old) {
        configPersisted = false;
        logEvent("舊序列升級記憶體不足，已暫停排程；請重新開機或儲存。");
      } else if (preferences.getBytes("config2", old.get(), sizeof(*old)) == sizeof(*old) &&
                 upgradeSequenceSettings(*old, stored)) {
        settings = stored;
        configPersisted = false;
        logEvent("已保留舊序列設定；每組預設指令間隔 2 秒，明確延遲步驟會取代此間隔。");
        if (!removeLegacyLedSteps() && !saveSettings(settings))
          logEvent("指令間隔升級未能保存，所有排程暫停；請重新儲存。");
      } else {
        configPersisted = false;
        logEvent("舊序列設定無效，已採可管理的預設值；請重新儲存。");
      }
    } else if (!preferences.isKey("config2")) {
      LegacySettings legacy{};
      const bool imported = preferences.getBytesLength("config") == sizeof(legacy) &&
        preferences.getBytes("config", &legacy, sizeof(legacy)) == sizeof(legacy) &&
        legacy.magic == SETTINGS_MAGIC && legacy.version == 1 &&
        memchr(legacy.ssid, '\0', sizeof(legacy.ssid)) &&
        memchr(legacy.wifiPassword, '\0', sizeof(legacy.wifiPassword)) &&
        validWifiPassword(String(legacy.wifiPassword));
      if (imported) {
        memcpy(settings.ssid, legacy.ssid, sizeof(settings.ssid));
        memcpy(settings.wifiPassword, legacy.wifiPassword, sizeof(settings.wifiPassword));
        const uint32_t codes[] = {legacy.toggleCode, legacy.onCode, legacy.offCode};
        const char *names[] = {"舊版共用電源碼", "舊版獨立開機碼", "舊版獨立關機碼"};
        for (size_t i = 0; i < 3; ++i) {
          if (!codes[i]) continue;
          settings.commands[i].enabled = true;
          strncpy(settings.commands[i].name, names[i], sizeof(settings.commands[i].name) - 1);
          settings.commands[i].protocol = tvcmd::Protocol::Nec;
          settings.commands[i].code = codes[i];
        }
        if (legacy.toggleCode) settings.buttonCommand = 0;
        logEvent("已保留舊版 Wi-Fi／NEC 指令；舊時段未自動轉換。請建立並檢查新的指令序列後啟用。");
      }
      Preferences old;
      if (!imported && old.begin("tv-remote", true)) {
        String oldSsid = old.getString("ssid", "");
        String oldPass = old.getString("pass", "");
        if (oldSsid.length() <= 32 && validWifiPassword(oldPass)) {
          oldSsid.toCharArray(settings.ssid, sizeof(settings.ssid));
          oldPass.toCharArray(settings.wifiPassword, sizeof(settings.wifiPassword));
        }
        old.end();
        logEvent("已匯入舊版 Wi-Fi；請建立新的指令與排程。");
      }
      if (preferences.putBytes("config2", &settings, sizeof(settings)) != sizeof(settings)) configPersisted = false;
    } else {
      configPersisted = false;
      logEvent("儲存設定格式不符，已採可管理的預設值；請重新儲存。");
    }
    ReceiptBlob storedReceipts{};
    if (preferences.getBytesLength("runs2") == sizeof(storedReceipts) &&
        preferences.getBytes("runs2", &storedReceipts, sizeof(storedReceipts)) == sizeof(storedReceipts) &&
        storedReceipts.magic == RECEIPT_MAGIC && storedReceipts.version == SCHEMA_VERSION) {
      receipts = storedReceipts;
      bool valid = true;
      for (size_t i = 0; i < tvcmd::MAX_PLANS; ++i)
        valid &= receipts.lastRun[i] == 0 ||
          (receipts.lastRun[i] >= MIN_CLOCK / 60 && receipts.lastRun[i] < MAX_CLOCK / 60);
      if (!valid) {
        memset(receipts.lastRun, 0, sizeof(receipts.lastRun));
        settings.timerEnabled = false;
        configPersisted = receiptPersisted = false;
        logEvent("排程觸發紀錄損壞，已停用排程；請核對設定並重新儲存。");
      }
    } else if (preferences.isKey("runs2")) {
      settings.timerEnabled = false;
      configPersisted = false;
      receiptPersisted = false;
      logEvent("執行紀錄格式不符，已暫停排程；請檢查並重新啟用。");
    }
    if (preferences.isKey("access1")) {
      tvaccess::Settings storedAccess{};
      if (preferences.getBytesLength("access1") == sizeof(storedAccess) &&
          preferences.getBytes("access1", &storedAccess, sizeof(storedAccess)) == sizeof(storedAccess) &&
          tvaccess::valid(storedAccess)) {
        accessSettings = storedAccess;
      } else {
        adminPersisted = false;
        accessSettings.requirePassword = 1;
        tokenHex().substring(0, 16).toCharArray(accessSettings.password, sizeof(accessSettings.password));
        logEvent("網頁／熱點設定損壞，已暫時鎖定網頁；正面按鍵長按 10 秒可復原。");
      }
    } else {
      const String legacyPassword = preferences.getString("admin", "");
      if (tvaccess::validWebPassword(legacyPassword.c_str(), legacyPassword.length()))
        legacyPassword.toCharArray(accessSettings.password, sizeof(accessSettings.password));
      saveAccess(accessSettings);
    }
    if (preferences.getBool("openApBoot", false)) {
      apRequested = true;
      if (!preferences.remove("openApBoot"))
        logEvent("無法清除重置後熱點旗標，下次開機可能再次開啟熱點。");
    }
  } else {
    accessSettings.requirePassword = 1;
    tokenHex().substring(0, 16).toCharArray(accessSettings.password, sizeof(accessSettings.password));
    adminPersisted = false;
    logEvent("儲存空間無法開啟，已暫時鎖定網頁；請修復儲存空間。");
  }
  currentLed = settings.led;
  updateStorageHealth();
  Serial.println(accessSettings.requirePassword ? "WEB password protection enabled." :
                 "WEB password protection disabled.");
}

static void setRgb(uint8_t r, uint8_t g, uint8_t b) {
  static uint32_t previous = 0xFFFFFFFF;
  const uint32_t color = (static_cast<uint32_t>(r) << 16) | (static_cast<uint32_t>(g) << 8) | b;
  if (color == previous) return;
  previous = color;
#if ESP_ARDUINO_VERSION_MAJOR >= 3
  rgbLedWrite(RGB_PIN, r, g, b);
#else
  neopixelWrite(RGB_PIN, r, g, b);
#endif
}

static void refreshLed() {
  const uint32_t now = millis();
  const tvcmd::Led led = tvcmd::visibleLed(currentLed, apRunning,
      !clockValid(time(nullptr)) || clockSync.failed() || radioFault ||
      !storageHealthy || rollbackBlocked, settings.timerEnabled, now, runner.busy(),
      recoveryNotice.active(now));
  setRgb(static_cast<uint16_t>(led.red) * led.brightness / 255,
         static_cast<uint16_t>(led.green) * led.brightness / 255,
         static_cast<uint16_t>(led.blue) * led.brightness / 255);
}

static bool startAccessPoint() {
  if (apRunning) return true;
  if (!WiFi.mode(clockSync.active() ? WIFI_AP_STA : WIFI_AP)) {
    logEvent("設定熱點無法啟用無線電，稍後重試。");
    return false;
  }
  IPAddress apIp(192, 168, 4, 1);
  if (WiFi.status() == WL_CONNECTED && WiFi.localIP()[0] == 192 &&
      WiFi.localIP()[1] == 168 && WiFi.localIP()[2] == 4)
    apIp = IPAddress(192, 168, 50, 1);
  if (!WiFi.softAPConfig(apIp, apIp, IPAddress(255, 255, 255, 0)) ||
      !WiFi.softAP(accessSettings.apSsid, accessSettings.apPassword)) {
    logEvent("設定熱點啟動失敗，稍後重試。");
    return false;
  }
  apRunning = true;
  dns.start(53, "*", WiFi.softAPIP());
  logEvent(String("設定熱點已開啟：http://") + WiFi.softAPIP().toString());
  return true;
}

static void stopAccessPoint() {
  if (!apRunning) return;
  if (!WiFi.softAPdisconnect(false)) {
    logEvent("設定熱點關閉失敗，稍後重試。");
    return;
  }
  dns.stop();
  apRunning = false;
  logEvent("設定熱點已關閉，回到離線運作。");
}

static void onNtpTime(struct timeval *) {
  if (ntpAccepting.load(std::memory_order_acquire)) {
    ntpReceivedAt.store(millis(), std::memory_order_relaxed);
    ntpNotified.store(true, std::memory_order_release);
  }
}

static void onStationEvent(WiFiEvent_t event, WiFiEventInfo_t) {
  // Only counters cross task boundaries; all settings writes stay on loop().
  if (event == ARDUINO_EVENT_WIFI_STA_DISCONNECTED)
    stationDisconnectCount.fetch_add(1, std::memory_order_relaxed);
  if (event == ARDUINO_EVENT_WIFI_STA_GOT_IP)
    stationGotIpCount.fetch_add(1, std::memory_order_relaxed);
}

static void stopNtp() {
  ntpAccepting.store(false, std::memory_order_release);
  // Stop the TCP/IP callback before clearing notifications or starting a new attempt.
  if (esp_sntp_enabled()) esp_sntp_stop();
  ntpNotified.store(false, std::memory_order_release);
}

static void turnOffStation() {
  stopNtp();
  if (mdnsRunning) { MDNS.end(); mdnsRunning = false; }
  if (WiFi.getMode() & WIFI_STA) WiFi.disconnect(false, false);
  const wifi_mode_t mode = apRunning ? WIFI_AP : WIFI_OFF;
  const bool ok = WiFi.mode(mode) && WiFi.getMode() == mode;
  if (!ok && !radioFault) logEvent("Wi-Fi 無線電未能停止，持續嘗試關閉；請查看裝置設定。");
  radioFault = !ok;
  nextRadioTryAt = millis() + 1000;
}

static void failCalibration(const String &reason) {
  clockSync.fail(millis());
  pendingWifiTrial = trialNeedsStart = trialDisconnecting = false;
  memset(trialPassword, 0, sizeof(trialPassword));
  turnOffStation();
  wifiMessage = reason + " 一小時後重試；長按 3 秒開熱點，可更新 Wi-Fi 或用手機校時。";
  logEvent(wifiMessage);
}

static void beginStation(const char *ssid, const char *password) {
  stopNtp();
  clockSync.begin(millis());
  if (!ssid[0]) { failCalibration("尚未設定校時用 Wi-Fi。"); return; }
  if (!WiFi.mode(apRunning ? WIFI_AP_STA : WIFI_STA)) {
    failCalibration("無法啟用校時用 Wi-Fi。");
    return;
  }
  WiFi.begin(ssid, password);
  wifiMessage = "正在短暫連線校時；Wi-Fi 最多等待 20 秒，取得 IP 後 NTP 最多等待 20 秒。";
}

static void serviceApClosure(uint32_t now) {
  if (!closeApRequested || !reached(now, closeApAt)) return;
  stopAccessPoint();
  ++apCloseAttempts;
  if (!apRunning) {
    closeApRequested = false;
    turnOffStation();
  } else if (apCloseAttempts >= 3) {
    closeApRequested = false;
    apCloseFailed = true;
    logEvent("設定熱點連續三次關閉失敗，熱點仍開啟；請在網頁重試。");
  } else closeApAt = now + 1000;
}

static void serviceNetwork() {
  const uint32_t now = millis();
  if (factoryRestartRequested) {
    if (reached(now, maintenanceAt)) ESP.restart();
    return;
  }
  if (apRestartRequested && reached(now, maintenanceAt)) {
    stopAccessPoint();
    if (apRunning) { maintenanceAt = now + 1000; return; }
    apRestartRequested = false;
    apRequested = true;
    nextRadioTryAt = now;
  }
  if (apRequested && reached(now, nextRadioTryAt)) {
    if (startAccessPoint()) apRequested = false;
    else nextRadioTryAt = now + 1000;
  }
  serviceApClosure(now);
  if (pendingWifiTrial && trialNeedsStart && reached(now, applyTrialAt)) {
    stopNtp();
    trialWasConnected = WiFi.status() == WL_CONNECTED;
    trialDisconnectBaseline = stationDisconnectCount.load(std::memory_order_relaxed);
    if (WiFi.getMode() & WIFI_STA) WiFi.disconnect(false, false);
    trialDisconnectAt = now;
    trialDisconnecting = true;
    trialNeedsStart = false;
  }
  if (pendingWifiTrial && trialDisconnecting) {
    const bool observed = WiFi.status() != WL_CONNECTED &&
      (!trialWasConnected || stationDisconnectCount.load(std::memory_order_relaxed) != trialDisconnectBaseline);
    if (observed) {
      trialIpBaseline = stationGotIpCount.load(std::memory_order_relaxed);
      trialDisconnecting = false;
      beginStation(trialSsid, trialPassword);
    } else if (now - trialDisconnectAt >= 5000) {
      failCalibration("無法確認舊 Wi-Fi 已斷線，取消測試並保留原設定。");
    }
  }
  if (pendingWifiTrial && (trialNeedsStart || trialDisconnecting)) return;
  if (!pendingWifiTrial && !closeApRequested && clockSync.due(millis()))
    beginStation(settings.ssid, settings.wifiPassword);
  const bool connected = WiFi.status() == WL_CONNECTED &&
                         WiFi.localIP() != IPAddress(0, 0, 0, 0);
  if (clockSync.phase() == tvclock::Phase::Connecting && connected) {
    const bool leaseMatches = pendingWifiTrial ?
      stationGotIpCount.load(std::memory_order_relaxed) != trialIpBaseline && WiFi.SSID() == trialSsid :
      WiFi.SSID() == settings.ssid;
    if (leaseMatches && clockSync.connected(millis())) {
      if (pendingWifiTrial) {
        Settings candidate = settings;
        memcpy(candidate.ssid, trialSsid, sizeof(trialSsid));
        memcpy(candidate.wifiPassword, trialPassword, sizeof(trialPassword));
        logEvent(saveSettings(candidate) ? "新 Wi-Fi 取得 IP，設定已保存；接著校時。" :
                 "新 Wi-Fi 已連線但寫入失敗，重啟仍使用舊設定。");
        pendingWifiTrial = false;
        memset(trialPassword, 0, sizeof(trialPassword));
      }
      if (apRunning && WiFi.localIP()[0] == WiFi.softAPIP()[0] &&
          WiFi.localIP()[1] == WiFi.softAPIP()[1] && WiFi.localIP()[2] == WiFi.softAPIP()[2]) {
        if (WiFi.softAPdisconnect(false)) {
          dns.stop();
          apRunning = false;
          if (!startAccessPoint()) apRequested = true;
          logEvent("熱點與家用網段重疊，請依序列埠顯示的新 IP 重新連線。");
        } else logEvent("熱點網段衝突且無法重設，請重新開啟設定熱點。");
      }
      ntpNotified.store(false, std::memory_order_release);
      ntpAccepting.store(true, std::memory_order_release);
      mdnsRunning = MDNS.begin(HOST_NAME);
      if (mdnsRunning) MDNS.addService("http", "tcp", 80);
      configTzTime(TZ_TAIWAN, "time.stdtime.gov.tw", "pool.ntp.org", "time.cloudflare.com");
      wifiMessage = "已連上 Wi-Fi，正在等候 NTP；取得時間後自動斷開家用 Wi-Fi。";
      logEvent(wifiMessage);
    }
  }
  if (clockSync.phase() == tvclock::Phase::WaitingNtp && !connected)
    failCalibration("校時期間 Wi-Fi 中斷。");
  else if (clockSync.expired(millis()) && !ntpNotified.load(std::memory_order_acquire))
    failCalibration(clockSync.phase() == tvclock::Phase::Connecting ?
      "Wi-Fi 連線逾時；新帳密未保存。" : "已連上 Wi-Fi，但 NTP 校時逾時。");
  if (!clockSync.active() && !pendingWifiTrial && reached(now, nextRadioTryAt) &&
      (radioFault || (WiFi.getMode() & WIFI_STA))) turnOffStation();
}

static void serviceClock() {
  if (ntpNotified.exchange(false, std::memory_order_acquire) &&
      clockSync.phase() == tvclock::Phase::WaitingNtp) {
    const time_t now = time(nullptr);
    const bool inRange = static_cast<int64_t>(now) >= MIN_CLOCK && static_cast<int64_t>(now) < MAX_CLOCK;
    if (inRange && clockSync.synchronized(ntpReceivedAt.load(std::memory_order_relaxed))) {
      if (!gotClock) clockGate.reset();
      gotClock = true;
      ntpClockAccepted = true;
      clockSource = "NTP 網路校時";
      lastSyncEpoch = now;
      turnOffStation();
      wifiMessage = radioFault ? "NTP 校時完成，但 Wi-Fi 無法關閉，持續嘗試停止無線電；請查看事件紀錄。" :
        "校時完成，家用 Wi-Fi 已斷開；24 小時後再次校時。手動開啟的熱點須自行關閉。";
      logEvent(wifiMessage);
    } else {
      gotClock = false;
      failCalibration(inRange ? "NTP 回應已超過本次校時期限，未接受校時。" :
        "收到的 NTP 時間超出 2024～2099 年，未接受校時。");
    }
  }
  const time_t now = time(nullptr);
  if (gotClock && !clockValid(now)) {
    gotClock = false;
    clockGate.reset();
    if (!clockSync.failed()) clockSync.request();
    logEvent("本機時鐘超出有效範圍，暫停排程並要求重新校時。");
  }
  rollbackBlocked = false;
  if (clockValid(now))
    for (size_t i = 0; i < tvcmd::MAX_PLANS; ++i)
      rollbackBlocked |= receipts.lastRun[i] > static_cast<int64_t>(now) / 60;
}

static bool irRecentlyUsed() {
  if (everSentIr && millis() - lastIrAt >= IR_GUARD_MS) everSentIr = false;
  return everSentIr;
}

static void emitIr(const tvcmd::Command &command, const String &reason) {
  uint32_t frame = command.code;
  String protocol = "NEC32";
  if (command.protocol == tvcmd::Protocol::Rc6) {
    frame = tvcmd::rc6Frame(command.address, command.command, rc6Toggle);
    irsend.sendRC6(frame, 20, 0);
    rc6Toggle = !rc6Toggle;
    protocol = "RC6 mode 0";
  } else irsend.sendNEC(frame, 32, 0);
  lastIrAt = millis();
  everSentIr = true;
  char hex[9];
  snprintf(hex, sizeof(hex), "%08lX", static_cast<unsigned long>(frame));
  lastEvent = reason + "｜" + command.name + "：已發出 " + protocol + " 0x" + hex + "；單向發送，無法確認電視是否收到。";
  logEvent(lastEvent);
}

static void stopSequences(const String &reason) {
  if (runner.busy()) logEvent(reason + "；目前序列及所有待執行排程已停止，不會自動重試。");
  runner.stop();
}

static void serviceScheduler() {
  const time_t now = time(nullptr);
  const bool calibrated = ntpClockAccepted;
  ntpClockAccepted = false;
  const tvsched::Tick tick = clockGate.observe(static_cast<int64_t>(now), millis(), clockValid(now));
  if (tick.discontinuity && gotClock) {
    if (calibrated) logEvent("NTP 已修正時間跳動，略過目前分鐘，不補發舊指令。");
    else {
      gotClock = false;
      clockGate.reset();
      clockSync.request();
      logEvent("時間跳動或長時間停頓，暫停排程並嘗試 Wi-Fi 校時；不補發舊指令。");
    }
    stopSequences("時間不連續");
  }
  if (runner.busy() && (!storageHealthy || rollbackBlocked || !clockValid(now))) {
    // Manually started sequences may run without a clock (epochMinute == 0).
    if (!storageHealthy || rollbackBlocked ||
        (runner.active() && runner.current().epochMinute != 0 && !clockValid(now)))
      stopSequences("儲存或時間保護");
  }
  if (!tick.evaluateMinute || !settings.timerEnabled || !storageHealthy || rollbackBlocked) return;
  for (size_t i = 0; i < tvcmd::MAX_PLANS; ++i) {
    if (!tvcmd::matches(settings.plans[i], tick.epochMinute) ||
        tick.epochMinute <= receipts.lastRun[i]) continue;
    ReceiptBlob next = receipts;
    next.lastRun[i] = tick.epochMinute;
    // Reserve the whole occurrence before enqueueing. Reset cancels unfinished
    // work; it must not replay partially emitted sequences on the next boot.
    if (!saveReceipts(next)) { stopSequences("執行紀錄寫入失敗"); return; }
    if (!runner.enqueue({static_cast<uint8_t>(i), tick.epochMinute}))
      logEvent(String("排程 ") + (i + 1) + " 略過：待執行佇列已滿（最多 8 筆）。");
    else logEvent(String("排程 ") + (i + 1) + " 已排入佇列，依序執行。");
  }
}

static void serviceSequence() {
  if (!storageHealthy || rollbackBlocked) {
    stopSequences("儲存或時間保護");
    return;
  }
  if (runner.beginNext())
    logEvent(String("開始序列：") + settings.plans[runner.current().plan].name);
  if (!runner.ready(millis())) return;
  const tvcmd::Plan &plan = settings.plans[runner.current().plan];
  if (runner.step() >= plan.count) {
    logEvent(String("序列完成：") + plan.name);
    runner.finish();
    return;
  }
  const tvcmd::Step &step = plan.steps[runner.step()];
  if (step.kind == tvcmd::StepKind::Delay) {
    runner.explicitDelay();
    runner.advance();
    runner.wait(millis(), static_cast<uint32_t>(step.seconds) * 1000);
  } else if (step.kind == tvcmd::StepKind::Command) {
    if (!runner.canSend(millis(), settings.commandGapSeconds[runner.current().plan])) return;
    if (everSentIr && millis() - lastIrAt < tvcmd::IR_GAP_MS) return;
    emitIr(settings.commands[step.command],
           String("序列 ") + plan.name + " 步驟 " + (runner.step() + 1));
    runner.commandSent(millis());
    runner.advance();
  } else stopSequences("序列含不支援的步驟，請重新儲存排程");
}

static void serviceButton() {
  static bool lastRaw = HIGH;
  static bool stable = HIGH;
  static uint32_t changedAt = 0;
  static tvaccess::ButtonHold hold;
  const uint32_t now = millis();
  const bool raw = digitalRead(BUTTON_PIN);
  if (raw != lastRaw) { lastRaw = raw; changedAt = now; }
  if (raw != stable && now - changedAt >= 30) {
    stable = raw;
  }
  if (factoryRestartRequested) return;
  switch (hold.update(stable == LOW, now)) {
    case tvaccess::ButtonAction::ShortPress:
      if (runner.busy()) logEvent("實體短按拒絕：請先在網頁停止序列與佇列。");
      else if (settings.buttonCommand == 255) logEvent("實體短按：尚未指定按鍵指令。");
      else if (irRecentlyUsed()) logEvent("實體短按略過：與上一筆指令過於接近。");
      else emitIr(settings.commands[settings.buttonCommand], "實體短按");
      break;
    case tvaccess::ButtonAction::OpenAp:
      closeApRequested = false;
      apRequested = true;
      logEvent("實體長按 3 秒：開啟設定熱點；繼續按到 10 秒會復原網頁／熱點帳密。");
      break;
    case tvaccess::ButtonAction::Recover: {
      tvaccess::Settings cleanAccess;
      tvaccess::defaults(cleanAccess);
      if (!saveAccess(cleanAccess)) {
        logEvent("帳密復原失敗，請放開按鍵後重試。");
        break;
      }
      clearSessions();
      recoveryNotice.succeeded(millis());
      closeApRequested = false;
      apRequested = true;
      apRestartRequested = apRunning;
      maintenanceAt = now;
      nextRadioTryAt = now;
      logEvent("帳密已復原：網頁免密碼，熱點 SSID／密碼均為 ATOMLITE；其他設定保留。");
      break;
    }
    case tvaccess::ButtonAction::None: break;
  }
}

static bool parseTimeField(const String &s, uint16_t &minutes) {
  if (s.length() != 5 || s[2] != ':' || !isDigit(s[0]) || !isDigit(s[1]) ||
      !isDigit(s[3]) || !isDigit(s[4])) return false;
  const int h = (s[0] - '0') * 10 + s[1] - '0';
  const int m = (s[3] - '0') * 10 + s[4] - '0';
  if (h > 23 || m > 59) return false;
  minutes = h * 60 + m;
  return true;
}

static bool parseUnsigned(const String &s, uint64_t maximum, uint64_t &value) {
  if (!s.length() || s.length() > 12) return false;
  uint64_t v = 0;
  for (size_t i = 0; i < s.length(); ++i) {
    if (s[i] < '0' || s[i] > '9') return false;
    const uint8_t digit = s[i] - '0';
    if (digit > maximum || v > (maximum - digit) / 10) return false;
    v = v * 10 + digit;
  }
  if (v > maximum) return false;
  value = v;
  return true;
}

static bool parseCode(String s, uint32_t &code) {
  s.trim();
  if (s.startsWith("0x") || s.startsWith("0X")) s.remove(0, 2);
  if (s.length() != 8) return false;
  uint32_t value = 0;
  for (size_t i = 0; i < 8; ++i) {
    const char c = s[i];
    if (!isHex(c)) return false;
    value = (value << 4) | (c <= '9' ? c - '0' : ((c | 0x20) - 'a' + 10));
  }
  code = value;
  return true;
}

static bool parseHexByte(String s, uint8_t &value) {
  s.trim();
  if (s.startsWith("0x") || s.startsWith("0X")) s.remove(0, 2);
  if (!s.length() || s.length() > 2) return false;
  uint8_t out = 0;
  for (size_t i = 0; i < s.length(); ++i) {
    const char c = s[i];
    if (!isHex(c)) return false;
    out = (out << 4) | (c <= '9' ? c - '0' : ((c | 0x20) - 'a' + 10));
  }
  value = out;
  return true;
}

static bool parseLed(const String &mode, const String &brightness,
                     const String &red, const String &green, const String &blue,
                     tvcmd::Led &led) {
  if (mode != "status" && mode != "off" && mode != "color") return false;
  uint64_t b, r, g, v;
  if (!parseUnsigned(brightness, 255, b) || !parseUnsigned(red, 255, r) ||
      !parseUnsigned(green, 255, g) || !parseUnsigned(blue, 255, v)) return false;
  led = {mode == "off" ? tvcmd::LedMode::Off :
         mode == "color" ? tvcmd::LedMode::Color : tvcmd::LedMode::Status,
         static_cast<uint8_t>(b), static_cast<uint8_t>(r),
         static_cast<uint8_t>(g), static_cast<uint8_t>(v)};
  return true;
}

static bool parseSteps(const String &text, tvcmd::Plan &plan) {
  return tvcmd::parseSteps(text.c_str(), text.length(), plan);
}

static String codeText(uint32_t code) {
  char buf[9];
  snprintf(buf, sizeof(buf), "%08lX", static_cast<unsigned long>(code));
  return String(buf);
}

static String minuteText(uint16_t minute) {
  if (minute >= 1440) return "--:--";
  const unsigned hour = (minute / 60) % 24;
  const unsigned minutes = minute % 60;
  char buf[6];
  snprintf(buf, sizeof(buf), "%02u:%02u", hour, minutes);
  return String(buf);
}

static String ledModeText(tvcmd::LedMode mode) {
  if (mode == tvcmd::LedMode::Off) return "off";
  if (mode == tvcmd::LedMode::Color) return "color";
  return "status";
}

static String ledJson(const tvcmd::Led &led) {
  return String("{\"mode\":") + jsonQuote(ledModeText(led.mode)) +
    ",\"brightness\":" + led.brightness + ",\"red\":" + led.red +
    ",\"green\":" + led.green + ",\"blue\":" + led.blue + "}";
}

static String stepsText(const tvcmd::Plan &plan) {
  String out;
  for (size_t i = 0; i < plan.count; ++i) {
    if (i) out += ';';
    const tvcmd::Step &step = plan.steps[i];
    if (step.kind == tvcmd::StepKind::Command) out += String("C,") + step.command;
    else if (step.kind == tvcmd::StepKind::Delay) out += String("D,") + step.seconds;
  }
  return out;
}

static String nextEventText(time_t now) {
  if (!settings.timerEnabled) return "排程已停用";
  if (!clockValid(now)) return "等待校時後才能執行";
  if (!storageHealthy) return "儲存異常，排程暫停";
  if (rollbackBlocked) return "時間早於已執行紀錄，請確認日期並恢復排程";
  tvcmd::Event next{};
  if (!tvcmd::nextEvent(settings.plans, static_cast<int64_t>(now) / 60, next)) return "沒有啟用的排程";
  return formatTime(static_cast<time_t>(next.epochMinute * 60)) + "｜" +
         settings.plans[next.plan].name;
}

static void handleState() {
  const int idx = requireSession(false);
  if (idx < 0) return;
  const time_t now = time(nullptr);
  const bool connected = WiFi.status() == WL_CONNECTED;
  String json;
  json.reserve(14000);
  json = "{\"csrf\":" + jsonQuote(sessions[idx].csrf) + ",\"firmware\":" + jsonQuote(FIRMWARE);
  json += ",\"uptimeSec\":" + String(millis() / 1000);
  json += String(",\"storageOk\":") + (storageHealthy ? "true" : "false");
  json += String(",\"access\":{\"required\":") + (accessSettings.requirePassword ? "true" : "false");
  json += String(",\"hasPassword\":") + (accessSettings.password[0] ? "true" : "false") + "}";
  json += ",\"lastEvent\":" + jsonQuote(lastEvent);
  json += ",\"wifi\":{\"connected\":" + String(connected ? "true" : "false");
  json += ",\"ssid\":" + jsonQuote(settings.ssid);
  json += ",\"ip\":" + jsonQuote(connected ? WiFi.localIP().toString() : "未連線");
  json += ",\"rssi\":" + String(connected ? WiFi.RSSI() : 0);
  json += String(",\"trial\":") + (pendingWifiTrial ? "true" : "false");
  json += ",\"message\":" + jsonQuote(wifiMessage);
  json += String(",\"ap\":") + (apRunning ? "true" : "false");
  json += String(",\"apClosing\":") + (closeApRequested ? "true" : "false");
  json += String(",\"apCloseFailed\":") + (apCloseFailed ? "true" : "false");
  json += ",\"apSsid\":" + jsonQuote(accessSettings.apSsid);
  json += String(",\"radioOff\":") + (WiFi.getMode() == WIFI_OFF ? "true" : "false");
  json += String(",\"radioFault\":") + (radioFault ? "true" : "false");
  json += ",\"apIp\":" + jsonQuote(apRunning ? WiFi.softAPIP().toString() : "") + "}";
  json += String(",\"clock\":{\"valid\":") + (clockValid(now) ? "true" : "false");
  json += ",\"now\":" + jsonQuote(clockValid(now) ? formatTime(now) : "尚未校時");
  json += ",\"source\":" + jsonQuote(clockSource);
  json += ",\"lastSync\":" + jsonQuote(formatTime(lastSyncEpoch));
  json += String(",\"rollback\":") + (rollbackBlocked ? "true" : "false");
  const tvclock::Phase phase = clockSync.phase();
  json += ",\"syncPhase\":" + jsonQuote(phase == tvclock::Phase::Connecting ? "connecting" :
      phase == tvclock::Phase::WaitingNtp ? "ntp" : phase == tvclock::Phase::Failed ? "failed" : "idle");
  json += String(",\"syncFailed\":") + (clockSync.failed() ? "true" : "false");
  json += ",\"nextSyncSec\":" + String(clockSync.remainingSeconds(millis())) + "}";
  json += String(",\"scheduler\":{\"enabled\":") + (settings.timerEnabled ? "true" : "false");
  json += ",\"next\":" + jsonQuote(nextEventText(now)) + ",\"plans\":[";
  for (size_t i = 0; i < tvcmd::MAX_PLANS; ++i) {
    if (i) json += ',';
    const tvcmd::Plan &plan = settings.plans[i];
    json += String("{\"enabled\":") + (plan.enabled ? "true" : "false");
    json += ",\"name\":" + jsonQuote(plan.name) + ",\"days\":" + String(plan.days);
    json += ",\"time\":" + jsonQuote(minuteText(plan.minute));
    json += ",\"gapSeconds\":" + String(settings.commandGapSeconds[i]);
    json += ",\"steps\":" + jsonQuote(stepsText(plan)) + "}";
  }
  json += "]},\"ir\":{\"button\":" + String(settings.buttonCommand) + ",\"commands\":[";
  for (size_t i = 0; i < tvcmd::MAX_COMMANDS; ++i) {
    if (i) json += ',';
    const tvcmd::Command &command = settings.commands[i];
    json += String("{\"enabled\":") + (command.enabled ? "true" : "false");
    json += ",\"name\":" + jsonQuote(command.name);
    json += ",\"protocol\":" + jsonQuote(command.protocol == tvcmd::Protocol::Rc6 ? "rc6" : "nec");
    json += ",\"code\":" + jsonQuote(codeText(command.code));
    json += ",\"address\":" + String(command.address) + ",\"command\":" + String(command.command) + "}";
  }
  json += "]},\"led\":{\"saved\":" + ledJson(settings.led) + ",\"current\":" + ledJson(currentLed) + "}";
  json += String(",\"execution\":{\"busy\":") + (runner.busy() ? "true" : "false");
  json += ",\"queued\":" + String(runner.queued());
  json += ",\"plan\":" + String(runner.active() ? runner.current().plan : 255);
  json += ",\"step\":" + String(runner.active() ? runner.step() + 1 : 0);
  json += "},\"log\":[";
  for (uint8_t i = 0; i < logCount; ++i) {
    if (i) json += ',';
    json += jsonQuote(eventLog[(logHead + 15 - i) % 16]);
  }
  json += "]}";
  responseHeaders();
  server.send(200, "application/json; charset=utf-8", json);
}

static void handleWifi() {
  if (requireSession(true) < 0) return;
  if (pendingWifiTrial || closeApRequested) { replyJson(409, false, "Wi-Fi 測試或關閉熱點進行中，請等候結果。"); return; }
  const String ssid = server.arg("ssid");
  String pass = server.arg("password");
  const bool open = server.arg("open") == "1";
  if (!ssid.length() || ssid.length() > 32 || containsNul(ssid)) {
    replyJson(400, false, "SSID 必須為 1～32 bytes；中文一字通常占 3 bytes。"); return;
  }
  if (open) pass = "";
  else if (!pass.length() && ssid == settings.ssid) pass = settings.wifiPassword;
  else if (!pass.length()) { replyJson(400, false, "變更 SSID 時請填新密碼；無密碼網路請勾選對應選項。"); return; }
  if ((!open && !pass.length()) || !validWifiPassword(pass) || containsNul(pass)) {
    replyJson(400, false, "Wi-Fi 密碼需為 8～63 bytes，或 64 位十六進位 PSK。"); return;
  }
  ssid.toCharArray(trialSsid, sizeof(trialSsid));
  pass.toCharArray(trialPassword, sizeof(trialPassword));
  pendingWifiTrial = true;
  trialNeedsStart = true;
  applyTrialAt = millis() + 700;
  wifiMessage = "正在測試新 Wi-Fi，成功取得 IP 後才儲存；失敗保留舊設定。";
  replyJson(202, true, wifiMessage + " AP 頻道可能短暫切換，必要時重新連線熱點。");
}

static void handleSchedules() {
  if (requireSession(true) < 0) return;
  if (runner.busy()) { replyJson(409, false, "請先停止序列與佇列，再修改排程。"); return; }
  Settings candidate = settings;
  candidate.timerEnabled = server.arg("enabled") == "1";
  bool anyEnabled = false;
  for (size_t i = 0; i < tvcmd::MAX_PLANS; ++i) {
    const String suffix = String(i);
    tvcmd::Plan &plan = candidate.plans[i];
    plan.enabled = server.arg("en" + suffix) == "1";
    const String name = server.arg("name" + suffix);
    uint64_t days, gap;
    if (name.length() > 48 || containsNul(name) ||
        !parseUnsigned(server.arg("day" + suffix), 127, days) ||
        !parseUnsigned(server.arg("gap" + suffix), tvcmd::MAX_DELAY_SECONDS, gap) ||
        !parseTimeField(server.arg("time" + suffix), plan.minute) ||
        !parseSteps(server.arg("steps" + suffix), plan)) {
      replyJson(400, false, String("排程 ") + (i + 1) + " 格式錯誤；指令間隔與延遲須為 0～3600 秒，名稱最多 48 bytes，每組最多 32 步驟。"); return;
    }
    name.toCharArray(plan.name, sizeof(plan.name));
    plan.days = static_cast<uint8_t>(days);
    candidate.commandGapSeconds[i] = static_cast<uint16_t>(gap);
    if (!tvcmd::validPlan(plan, candidate.commands)) {
      replyJson(400, false, String("排程 ") + (i + 1) + " 無效：啟用時需名稱、星期及步驟；指令需已保存，每組延遲合計最多 3600 秒。"); return;
    }
    anyEnabled |= plan.enabled;
  }
  if (candidate.timerEnabled && !anyEnabled) { replyJson(400, false, "請至少啟用一組排程。"); return; }
  const bool changed = memcmp(&candidate, &settings, sizeof(settings)) != 0 ||
                       !configPersisted || !receiptPersisted;
  if (changed) {
    if (!receiptPersisted && !saveReceipts(receipts)) {
      replyJson(500, false, "執行紀錄無法寫入，未套用新排程。"); return;
    }
    if (!saveSettings(candidate)) { replyJson(500, false, "設定寫入失敗，未套用新排程。"); return; }
    clockGate.reset();
    logEvent("排程已更新，略過目前分鐘；不追補已錯過的時間。");
  }
  replyJson(200, true, "排程已儲存；到指定時間執行一次序列，同時到點依編號排隊，不補發目前分鐘。");
}

static void handleIrSettings() {
  if (requireSession(true) < 0) return;
  if (runner.busy()) { replyJson(409, false, "請先停止序列與佇列，再修改指令。"); return; }
  Settings candidate = settings;
  for (size_t i = 0; i < tvcmd::MAX_COMMANDS; ++i) {
    const String suffix = String(i);
    tvcmd::Command &command = candidate.commands[i];
    command = {};
    command.enabled = server.arg("en" + suffix) == "1";
    if (!command.enabled) continue;
    const String name = server.arg("name" + suffix);
    const String protocol = server.arg("protocol" + suffix);
    if (!name.length() || name.length() > 48 || containsNul(name) ||
        (protocol != "nec" && protocol != "rc6")) {
      replyJson(400, false, String("指令 ") + (i + 1) + " 需要名稱（最多 48 bytes）與有效協議。"); return;
    }
    name.toCharArray(command.name, sizeof(command.name));
    command.protocol = protocol == "rc6" ? tvcmd::Protocol::Rc6 : tvcmd::Protocol::Nec;
    if (command.protocol == tvcmd::Protocol::Nec) {
      if (!parseCode(server.arg("code" + suffix), command.code) || !command.code) {
        replyJson(400, false, String("指令 ") + (i + 1) + " NEC 碼需為非零的 8 位十六進位。"); return;
      }
    } else if (!parseHexByte(server.arg("address" + suffix), command.address) ||
               !parseHexByte(server.arg("command" + suffix), command.command)) {
      replyJson(400, false, String("指令 ") + (i + 1) + " RC6 Address、Command 各需 00～FF，可含 0x。"); return;
    }
  }
  uint64_t button;
  if (!parseUnsigned(server.arg("button"), 255, button) ||
      (button != 255 && (button >= tvcmd::MAX_COMMANDS || !candidate.commands[button].enabled))) {
    replyJson(400, false, "請選擇已啟用的實體短按指令，或不指定。"); return;
  }
  candidate.buttonCommand = static_cast<uint8_t>(button);
  for (size_t i = 0; i < tvcmd::MAX_PLANS; ++i)
    if (!tvcmd::validPlan(candidate.plans[i], candidate.commands)) {
      replyJson(409, false, String("排程 ") + (i + 1) + " 仍引用已移除的指令，請先修改並儲存該排程。"); return;
    }
  candidate.timerEnabled = false;
  if (!saveSettings(candidate)) { replyJson(500, false, "設定寫入失敗。"); return; }
  clockGate.reset();
  logEvent("指令清單已更新，排程已停用，請手動測試後重新啟用。");
  replyJson(200, true, "指令清單已儲存，排程已關閉。請測試各指令後重新啟用。");
}

static void handleCommand() {
  if (requireSession(true) < 0) return;
  if (runner.busy()) { replyJson(409, false, "序列或排隊作業進行中，請先按「停止序列與佇列」。"); return; }
  if (irRecentlyUsed()) { replyJson(429, false, "指令剛發出，請稍候；不會自動排隊重送。"); return; }
  uint64_t id;
  if (!parseUnsigned(server.arg("id"), tvcmd::MAX_COMMANDS - 1, id) || !settings.commands[id].enabled) {
    replyJson(400, false, "請選擇已保存的有效指令。"); return;
  }
  emitIr(settings.commands[id], "網頁手動");
  replyJson(200, true, "已發出指令；無法由紅外線確認電視是否收到或目前開關狀態。");
}

static void handleRun() {
  if (requireSession(true) < 0) return;
  if (runner.busy()) { replyJson(409, false, "請先停止目前序列與佇列，再試跑。"); return; }
  if (!storageHealthy || rollbackBlocked) { replyJson(409, false, "儲存或時間保護中，請先排除異常。"); return; }
  uint64_t id;
  if (!parseUnsigned(server.arg("id"), tvcmd::MAX_PLANS - 1, id) ||
      !settings.plans[id].count) {
    replyJson(400, false, "請先儲存至少一個步驟再試跑。"); return;
  }
  if (!runner.enqueue({static_cast<uint8_t>(id), 0})) {
    replyJson(409, false, "待執行佇列已滿。"); return;
  }
  logEvent(String("手動試跑已保存的序列：") + settings.plans[id].name);
  replyJson(202, true, "試跑已開始（使用已保存的步驟），不影響每週觸發紀錄。");
}

static void handleLed() {
  if (requireSession(true) < 0) return;
  if (runner.busy()) { replyJson(409, false, "請先停止序列與佇列，再手動設定 LED。"); return; }
  Settings candidate = settings;
  if (!parseLed(server.arg("mode"), server.arg("brightness"), server.arg("red"),
                server.arg("green"), server.arg("blue"), candidate.led)) {
    replyJson(400, false, "LED 模式無效，亮度與 RGB 必須為 0～255。"); return;
  }
  if (!saveSettings(candidate)) { replyJson(500, false, "LED 設定未能保存，維持原設定。"); return; }
  currentLed = settings.led;
  refreshLed();
  logEvent("一般排程 LED 預設已保存並套用。");
  replyJson(200, true, "一般排程燈已保存；序列執行時固定綠燈快閃，結束恢復原本燈號。");
}

static void handleCalibrate() {
  if (requireSession(true) < 0) return;
  if (pendingWifiTrial || clockSync.active() || closeApRequested) {
    replyJson(409, false, "正在連線校時或關閉熱點，請等候結果。"); return;
  }
  if (!settings.ssid[0]) { replyJson(400, false, "請先設定校時用 Wi-Fi，或使用手機／電腦校時。"); return; }
  clockSync.request();
  logEvent("使用者要求立即以保存的 Wi-Fi 校時。");
  replyJson(202, true, "即將短暫連線校時；完成或失敗都會斷開家用 Wi-Fi。");
}

static void handleOffline() {
  if (requireSession(true) < 0) return;
  if (pendingWifiTrial || clockSync.active()) { replyJson(409, false, "請等待 Wi-Fi 測試與校時結束，再關閉熱點。"); return; }
  if (!apRunning) { replyJson(409, false, "設定熱點目前未開啟。"); return; }
  closeApRequested = true;
  apRequested = false;
  apCloseFailed = false;
  apCloseAttempts = 0;
  closeApAt = millis() + 700;
  replyJson(202, true, "設定熱點即將關閉，此頁會斷線；再長按 3 秒可重新管理。");
}

static void handleTime() {
  if (requireSession(true) < 0) return;
  if (pendingWifiTrial || closeApRequested) { replyJson(409, false, "請先等待 Wi-Fi 測試或關閉熱點結束。"); return; }
  uint64_t epoch;
  if (!parseUnsigned(server.arg("epoch"), MAX_CLOCK - 1, epoch) || epoch < static_cast<uint64_t>(MIN_CLOCK)) {
    replyJson(400, false, "時間必須介於 2024 與 2099 年之間。"); return;
  }
  struct timeval value{};
  value.tv_sec = static_cast<time_t>(epoch);
  turnOffStation();
  if (settimeofday(&value, nullptr) != 0) {
    failCalibration("無法套用手機／電腦時間。");
    replyJson(500, false, "無法設定系統時間。"); return;
  }
  clockSync.manualSync(millis());
  ntpClockAccepted = false;
  gotClock = true;
  lastSyncEpoch = static_cast<time_t>(epoch);
  clockSource = "手機／電腦手動同步";
  stopSequences("手動校時");
  clockGate.reset();
  serviceClock();
  logEvent(radioFault ? "瀏覽器校時完成，但 Wi-Fi 無線電無法停止，持續重試關閉。" :
    "已從瀏覽器同步時間，略過目前分鐘；家用 Wi-Fi 已斷開，24 小時後再次校時。");
  replyJson(200, true, radioFault ? "時間已同步，但無線電未能停止；請查看事件紀錄。" :
    "時間已同步，以台灣 UTC+8 顯示；不追補過去排程，24 小時後再次校時。");
}

static void handleRebase() {
  if (requireSession(true) < 0) return;
  const time_t now = time(nullptr);
  if (!clockValid(now)) { replyJson(409, false, "請先校正目前日期與時間。"); return; }
  if (!rollbackBlocked) {
    replyJson(409, false, "目前沒有未來執行紀錄，不需要重設。"); return;
  }
  ReceiptBlob cleared{};
  cleared.magic = RECEIPT_MAGIC;
  cleared.version = SCHEMA_VERSION;
  if (!saveReceipts(cleared)) { replyJson(500, false, "無法更新執行紀錄。"); return; }
  stopSequences("重設時間基準");
  rollbackBlocked = false;
  clockGate.reset();
  logEvent("已重新建立排程時間基準，略過目前分鐘；未發出 IR。");
  replyJson(200, true, "已恢復排程基準，從下一個正常分鐘開始，不補發舊事件。");
}

static void handlePassword() {
  if (requireSession(true) < 0) return;
  const String enabled = server.arg("enabled");
  const String password = server.arg("password");
  if (enabled != "0" && enabled != "1") {
    replyJson(400, false, "請明確選擇是否啟用網頁密碼保護。"); return;
  }
  if (password.length() && !tvaccess::validWebPassword(password.c_str(), password.length())) {
    replyJson(400, false, "管理密碼需為 8～63 bytes。"); return;
  }
  tvaccess::Settings candidate = accessSettings;
  candidate.requirePassword = enabled == "1";
  if (password.length()) password.toCharArray(candidate.password, sizeof(candidate.password));
  if (candidate.requirePassword && !candidate.password[0]) {
    replyJson(400, false, "首次啟用密碼保護時，請設定管理密碼。"); return;
  }
  if (!saveAccess(candidate)) { replyJson(500, false, "網頁設定未能儲存，原設定維持有效。"); return; }
  clearSessions();
  logEvent(candidate.requirePassword ? "網頁密碼保護已啟用，所有工作階段已失效。" :
           "網頁密碼保護已關閉，所有工作階段已失效。");
  replyJson(200, true, candidate.requirePassword ?
    "已啟用網頁密碼保護，請重新登入；不影響熱點帳密。" :
    "已關閉網頁密碼保護，重新開啟網頁即可管理；不影響熱點帳密。");
}

static void handleAccessPointSettings() {
  if (requireSession(true) < 0) return;
  if (clockSync.active() || pendingWifiTrial || closeApRequested) {
    replyJson(409, false, "請先等待校時、Wi-Fi 測試或熱點關閉結束。"); return;
  }
  const String ssid = server.arg("ssid");
  const String password = server.arg("password");
  if (!tvaccess::validSsid(ssid.c_str(), ssid.length())) {
    replyJson(400, false, "熱點 SSID 須為 1～32 UTF-8 bytes，不可包含控制字元。"); return;
  }
  if (password.length() && !tvaccess::validApPassword(password.c_str(), password.length())) {
    replyJson(400, false, "熱點密碼須為 8～63 個可列印 ASCII 字元。"); return;
  }
  tvaccess::Settings candidate = accessSettings;
  ssid.toCharArray(candidate.apSsid, sizeof(candidate.apSsid));
  if (password.length()) password.toCharArray(candidate.apPassword, sizeof(candidate.apPassword));
  if (!saveAccess(candidate)) { replyJson(500, false, "熱點設定未能儲存，原帳密維持有效。"); return; }
  apRestartRequested = apRunning;
  maintenanceAt = millis() + 700;
  logEvent("設定熱點帳密已保存，未更改校時用 Wi-Fi 或網頁密碼。");
  replyJson(200, true, apRunning ?
    "已儲存熱點帳密，熱點即將重啟。請連上新 SSID 並重新開啟管理頁。" :
    "已儲存熱點帳密，下次長按 3 秒開啟熱點時生效。");
}

static void handleFactoryReset() {
  if (requireSession(true) < 0) return;
  if (server.arg("confirm") != "RESET") {
    replyJson(400, false, "尚未確認恢復全部出廠設定。"); return;
  }
  stopSequences("恢復出廠設定");
  settings.timerEnabled = false;
  pendingWifiTrial = trialNeedsStart = trialDisconnecting = false;
  memset(trialPassword, 0, sizeof(trialPassword));
  closeApRequested = false;
  stopNtp();
  if (!nvsOpen || preferences.putBool("factoryReset", true) != 1 || !writeFactoryDefaults()) {
    configPersisted = receiptPersisted = adminPersisted = false;
    updateStorageHealth();
    logEvent("出廠重置未完成，自動排程暫停，請重試；已保存的重置旗標會在重啟後接續。");
    clockSync.fail(millis());
    replyJson(500, false, "出廠重置未完成，排程已暫停。請重試或重新啟動，查看事件紀錄。");
    turnOffStation();
    return;
  }
  clearSessions();
  factoryRestartRequested = true;
  maintenanceAt = millis() + 700;
  logEvent("出廠設定已恢復，即將重啟並開啟 ATOMLITE 熱點。");
  replyJson(200, true, "全部設定已清除，裝置即將重啟。請連上 ATOMLITE（密碼 ATOMLITE）；網頁免密碼。");
}

static const char LOGIN_PAGE[] PROGMEM = R"LOGIN(<!doctype html><html lang="zh-Hant"><head>
<meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>登入｜電視自動遙控器</title><style>body{font-family:system-ui,sans-serif;background:#f2f5fa;color:#182538;margin:0;padding:24px}main{max-width:390px;margin:12vh auto;background:white;padding:28px;border-radius:18px;box-shadow:0 12px 40px #192c4915}h1{font-size:23px}p{line-height:1.65;color:#536174}label{display:block;margin:20px 0 8px}input,button{box-sizing:border-box;width:100%;padding:13px;font-size:16px;border:1px solid #ccd6e1;border-radius:9px}button{background:#165dcc;color:white;margin-top:18px;border:0}small{display:block;margin-top:18px;color:#64748b;line-height:1.6}</style></head><body><main><h1>電視自動遙控器</h1><p>登入本機管理頁面。</p><form action="/login" method="post"><label for="password">管理密碼</label><input id="password" type="password" name="password" minlength="8" maxlength="63" required autocomplete="current-password"><button>登入</button></form><small>忘記密碼？開機後按住正面大按鍵 10 秒，網頁恢復免密碼，熱點 SSID／密碼均恢復 ATOMLITE；其他設定保留。真正的 RST／EN 重置鍵無法使用此操作。</small></main></body></html>)LOGIN";

static void handleLoginPage() {
  responseHeaders();
  if (!accessSettings.requirePassword) {
    server.sendHeader("Location", "/");
    server.send(303);
    return;
  }
  server.send_P(200, "text/html; charset=utf-8", LOGIN_PAGE);
}

static void handleLogin() {
  if (!accessSettings.requirePassword) {
    createSession();
    responseHeaders();
    server.sendHeader("Location", "/");
    server.send(303);
    return;
  }
  const uint32_t now = millis();
  if (failedLogins >= 5 && now - lastLoginFailureAt < 30000) {
    responseHeaders();
    server.send(429, "text/plain; charset=utf-8", "登入失敗次數過多，請稍候 30 秒再試。"); return;
  }
  const String password = server.arg("password");
  if (password.length() > 63 || !equalSecret(password, String(accessSettings.password))) {
    if (now - lastLoginFailureAt > 30000) failedLogins = 0;
    if (failedLogins < 250) ++failedLogins;
    lastLoginFailureAt = now;
    responseHeaders();
    server.send(401, "text/html; charset=utf-8", "<!doctype html><meta charset='utf-8'><p>管理密碼不正確。</p><a href='/login'>返回登入</a>"); return;
  }
  failedLogins = 0;
  createSession();
  responseHeaders();
  server.sendHeader("Location", "/");
  server.send(303);
}

static void handleRoot() {
  if (sessionIndex() < 0) {
    if (accessSettings.requirePassword) { handleLoginPage(); return; }
    createSession();
  }
  responseHeaders();
  server.send_P(200, "text/html; charset=utf-8", WEB_UI);
}

static void configureWebServer() {
  const char *headers[] = {"Cookie", "X-CSRF-Token", "Origin"};
  server.collectHeaders(headers, 3);
  server.on("/", HTTP_GET, handleRoot);
  server.on("/login", HTTP_GET, handleLoginPage);
  server.on("/login", HTTP_POST, handleLogin);
  server.on("/api/state", HTTP_GET, handleState);
  server.on("/api/wifi", HTTP_POST, handleWifi);
  server.on("/api/schedules", HTTP_POST, handleSchedules);
  server.on("/api/ir", HTTP_POST, handleIrSettings);
  server.on("/api/command", HTTP_POST, handleCommand);
  server.on("/api/run", HTTP_POST, handleRun);
  server.on("/api/led", HTTP_POST, handleLed);
  server.on("/api/stop", HTTP_POST, []() {
    if (requireSession(true) < 0) return;
    stopSequences("使用者停止");
    replyJson(200, true, "已停止目前序列與全部待執行項目；未來每週排程仍保留。");
  });
  server.on("/api/time", HTTP_POST, handleTime);
  server.on("/api/calibrate", HTTP_POST, handleCalibrate);
  server.on("/api/offline", HTTP_POST, handleOffline);
  server.on("/api/rebase", HTTP_POST, handleRebase);
  server.on("/api/password", HTTP_POST, handlePassword);
  server.on("/api/ap", HTTP_POST, handleAccessPointSettings);
  server.on("/api/factory-reset", HTTP_POST, handleFactoryReset);
  server.on("/api/logout", HTTP_POST, []() {
    const int idx = requireSession(true);
    if (idx < 0) return;
    sessions[idx] = Session{};
    server.sendHeader("Set-Cookie", "tvsession=; Path=/; Max-Age=0; HttpOnly; SameSite=Strict");
    replyJson(200, true, "已登出。");
  });
  server.onNotFound([]() {
    if (server.uri().startsWith("/api/")) { replyJson(404, false, "找不到此操作或 HTTP 方法不正確。"); return; }
    if (apRunning && server.method() == HTTP_GET) {
      // Common captive checks use HTTP; HTTPS probes cannot be redirected safely.
      responseHeaders();
      server.sendHeader("Location", "http://" + WiFi.softAPIP().toString() + "/");
      server.send(302);
    } else {
      server.send(404, "text/plain; charset=utf-8", "找不到頁面。");
    }
  });
  server.begin();
}

void setup() {
  Serial.begin(115200);
  pinMode(BUTTON_PIN, INPUT);  // GPIO39 has NO internal pull-up; ATOM has R3.
  irsend.begin();
  setenv("TZ", TZ_TAIWAN, 1);
  tzset();
  WiFi.persistent(false);
  WiFi.setHostname(HOST_NAME);
  WiFi.setAutoReconnect(false);  // One explicit non-blocking retry policy.
  WiFi.onEvent(onStationEvent);
  WiFi.mode(WIFI_STA);          // Radio enables a high-quality esp_random source.
  loadStorage();
  sntp_set_time_sync_notification_cb(onNtpTime);
  turnOffStation();
  configureWebServer();
  logEvent("離線模式就緒：開機要求校時，成功後每天校時，失敗每小時重試；不自動開熱點。長按 3 秒可管理。");
}

void loop() {
  irRecentlyUsed();  // Expire the guard even if no IR is requested for months.
  expireSessions();
  serviceNetwork();
  if (apRunning) dns.processNextRequest();
  serviceClock();
  serviceScheduler();
  serviceSequence();
  serviceButton();
  server.handleClient();
  if (Serial.available()) {
    const char c = Serial.read();
    if (c == 'p' || c == 'P') {
      Serial.print("Local WEB administrator password: ");
      Serial.println(accessSettings.requirePassword ? accessSettings.password :
                     "Password protection is disabled.");
    }
  }
  refreshLed();
  delay(1);  // Yield to the ESP32 network tasks; no Wi-Fi/button polling loops.
}
