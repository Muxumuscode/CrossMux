#include "SleepSync.h"

#include <FsHelpers.h>
#include <HalPowerManager.h>
#include <HalStorage.h>
#include <Logging.h>
#include <Memory.h>
#include <SecureHttpClient.h>
#include <TrustedTime.h>
#include <WiFi.h>
#include <esp_attr.h>

#include <algorithm>
#include <utility>
#include <vector>

#include "WifiCredentialStore.h"
#include "minimux/AskMini.h"
#include "minimux/BookRatings.h"
#include "minimux/LibrarySync.h"

namespace minimux::SleepSync {
namespace {
constexpr const char* CHANGED_PATH = "/.crossmux/library/changed.txt";
constexpr size_t MAX_CHANGED = library::LibraryIndexFile::MAX_IDENTITY_LOOKUPS;
constexpr int64_t MIN_INTERVAL_S = 15 * 60;
constexpr uint32_t JOIN_TIMEOUT_MS = 8000;
constexpr uint32_t REQUEST_TIMEOUT_MS = 8000;
constexpr uint8_t MIN_BATTERY = 20;

// Survives deep sleep: when the last sleep sync reached MiniMux (epoch seconds).
RTC_DATA_ATTR int64_t lastSyncAt = 0;

bool isBook(const std::string& path) { return FsHelpers::hasEpubExtension(path) || FsHelpers::hasXtcExtension(path); }

std::vector<std::string> loadChanged() {
  std::vector<std::string> out;
  std::string raw;
  if (!Storage.exists(CHANGED_PATH) || !Storage.readFileToString("LIB", CHANGED_PATH, 8192, raw)) return out;
  size_t start = 0;
  while (start < raw.size()) {
    size_t end = raw.find('\n', start);
    if (end == std::string::npos) end = raw.size();
    std::string line = raw.substr(start, end - start);
    if (!line.empty() && line.back() == '\r') line.pop_back();
    if (!line.empty() && std::find(out.begin(), out.end(), line) == out.end()) out.push_back(line);
    start = end + 1;
  }
  return out;
}

bool saveChanged(const std::vector<std::string>& paths) {
  if (paths.empty()) return !Storage.exists(CHANGED_PATH) || Storage.remove(CHANGED_PATH);
  if (!Storage.exists(BookRatings::DIR_PATH) && !Storage.mkdir(BookRatings::DIR_PATH, true)) return false;
  std::string raw;
  // the newest MAX_CHANGED; older ones still reach MiniMux with the full sync after the next Ask
  const size_t from = paths.size() > MAX_CHANGED ? paths.size() - MAX_CHANGED : 0;
  for (size_t i = from; i < paths.size(); ++i) raw += paths[i] + "\n";
  HalFile file;
  if (!Storage.openFileForWrite("LIB", CHANGED_PATH, file)) return false;
  const bool ok = file.write(reinterpret_cast<const uint8_t*>(raw.data()), raw.size()) == raw.size();
  return file.close() && ok;
}

bool joinWifi() {
  if (WiFi.status() == WL_CONNECTED) return true;
  const auto credential = WIFI_STORE.findCredential(WIFI_STORE.getLastConnectedSsid());
  if (!credential) return false;
  WiFi.mode(WIFI_STA);
  WiFi.begin(credential->ssid.c_str(), credential->password.c_str());
  const uint32_t start = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - start < JOIN_TIMEOUT_MS) delay(50);
  return WiFi.status() == WL_CONNECTED;
}

int post(const AskMini::Config& config, const std::string& body) {
  std::string url = config.url;
  const size_t at = url.rfind("/ask");
  if (at == std::string::npos || at + 4 != url.size()) return -1;
  url.replace(at, 4, "/library");
  auto http = makeUniqueNoThrow<freeink::SecureHttpClient>();
  if (!http) return -1;
  http->setInsecure();
  http->setTimeout(REQUEST_TIMEOUT_MS);
  if (!http->begin(url)) return -1;
  http->addHeader("Content-Type", "application/json");
  http->addHeader("x-pod-device", "crossmux-t5");
  http->addHeader(config.header, config.token);
  trustedtime::stopSync();  // no background SNTP lookup while this task resolves hosts (see AskMiniActivity::ask)
  const int status = http->POST(body);
  http->end();
  return status;
}
}  // namespace

void markChanged(const std::string& path) {
  if (!isBook(path)) return;
  std::vector<std::string> paths = loadChanged();
  paths.erase(std::remove(paths.begin(), paths.end(), path), paths.end());
  paths.push_back(path);
  if (!saveChanged(paths)) LOG_ERR("LIB", "Could not note a changed book for MiniMux");
}

static bool keptWifi = false;  // set when run() left its own connection up

bool takeKeptWifi() { return std::exchange(keptWifi, false); }

RunResult run(const std::string& currentBookPath, const bool keepWifiForNextSync) {
  RunResult result;
  keptWifi = false;
  const uint32_t t0 = millis();
  AskMini::Config config;
  if (!Storage.exists(AskMini::CONFIG_PATH) || !AskMini::loadConfig(config) || !config.sleepSync) return result;

  std::vector<std::string> paths = loadChanged();
  if (isBook(currentBookPath) && std::find(paths.begin(), paths.end(), currentBookPath) == paths.end()) {
    paths.push_back(currentBookPath);
  }
  if (paths.empty()) return result;

  const int64_t now = trustedtime::trustedNow();
  if (powerManager.getBatteryPercentage() < MIN_BATTERY ||
      (now > 0 && lastSyncAt > 0 && now >= lastSyncAt && now - lastSyncAt < MIN_INTERVAL_S)) {
    saveChanged(paths);  // sent at a later sleep
    LOG_INF("LIB", "Sleep sync later: %u books waiting", static_cast<unsigned>(paths.size()));
    return result;
  }
  if (paths.size() > MAX_CHANGED) paths.erase(paths.begin(), paths.end() - MAX_CHANGED);

  LibrarySync sync;
  if (!sync.beginBooks(paths)) {
    // Not in the library index (no index yet, or the books are gone): the full sync handles them.
    sync.finish();
    saveChanged({});
    return result;
  }
  while (sync.walk(MAX_CHANGED)) {
  }
  if (!sync.hasBatch()) {
    sync.finish();
    saveChanged({});
    LOG_INF("LIB", "Sleep sync: nothing new (%u ms)", static_cast<unsigned>(millis() - t0));
    return result;
  }

  const bool wasConnected = WiFi.status() == WL_CONNECTED;
  result.joinAttempted = !wasConnected;
  int status = 0;
  const bool joined = joinWifi();
  if (joined) {
    status = post(config, sync.takeBatch());
    if (status == 200) sync.sent();
  }
  const uint16_t books = sync.changedCount();
  sync.finish();  // books MiniMux did not take stay unsent and go next time
  if (status == 200) {
    saveChanged({});
    if (now > 0) lastSyncAt = now;
  } else {
    saveChanged(paths);
  }
  if (!wasConnected && joined && keepWifiForNextSync) {
    keptWifi = result.keptWifi = true;  // Sync on Sleep reuses it; main.cpp turns it off
  } else if (!wasConnected) {
    WiFi.disconnect(true);
    WiFi.mode(WIFI_OFF);
  }
  LOG_INF("LIB", "Sleep sync: %u books, %s, HTTP %d, %u ms", books, wasConnected ? "plugin Wi-Fi" : "own Wi-Fi", status,
          static_cast<unsigned>(millis() - t0));
  return result;
}
}  // namespace minimux::SleepSync
