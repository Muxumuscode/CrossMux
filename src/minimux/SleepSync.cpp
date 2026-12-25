#include "SleepSync.h"

#include <FsHelpers.h>
#include <HalPowerManager.h>
#include <HalStorage.h>
#include <I18n.h>
#include <Logging.h>
#include <Memory.h>
#include <SecureHttpClient.h>
#include <TrustedTime.h>
#include <WiFi.h>
#include <esp_attr.h>

#include <algorithm>
#include <utility>
#include <vector>

#include "CrossPointSettings.h"
#include "CrossPointState.h"
#include "InkMuxBuild.h"
#include "WifiCredentialStore.h"
#include "minimux/AskMini.h"
#include "minimux/BookRatings.h"
#include "minimux/Direct.h"
#include "minimux/LibrarySync.h"
#include "minimux/StoryMemory.h"

namespace minimux::SleepSync {
namespace {
constexpr const char* CHANGED_PATH = "/.crossmux/library/changed.txt";
constexpr size_t MAX_CHANGED = library::LibraryIndexFile::MAX_IDENTITY_LOOKUPS;
constexpr int64_t MIN_INTERVAL_S = 15 * 60;
constexpr uint32_t JOIN_TIMEOUT_MS = 8000;
constexpr uint32_t REQUEST_TIMEOUT_MS = 8000;
constexpr uint32_t STORY_TIMEOUT_MS = 25000;  // chapters go up, and "this chapter so far" comes back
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

// POSTs `body` to `route` ("/library", "/story") next to the configured /ask URL. One client serves every request
// of a sleep, so the second one reuses the TLS connection. `reply`, when given, receives the response body.
int post(freeink::SecureHttpClient& http, const AskMini::Config& config, const char* route, const std::string& body,
         const uint32_t timeoutMs, std::string* reply = nullptr) {
  std::string url = config.url;
  const size_t at = url.rfind("/ask");
  if (at == std::string::npos || at + 4 != url.size()) return -1;
  url.replace(at, 4, route);
  http.setInsecure();
  http.setTimeout(timeoutMs);
  if (!http.begin(url)) return -1;
  http.addHeader("Content-Type", "application/json");
  http.addHeader("x-pod-device", "crossmux-t5");
  http.addHeader(config.header, config.token);
  trustedtime::stopSync();  // no background SNTP lookup while this task resolves hosts (see AskMiniActivity::ask)
  const int status = http.POST(body);
  if (reply && status == 200) *reply = http.getString();
  return status;
}

// The EPUB whose finished chapters go to MiniMux: the one open at sleep, else the last one opened.
std::string storyBookPath(const std::string& currentBookPath) {
  if (FsHelpers::hasEpubExtension(currentBookPath)) return currentBookPath;
  const std::string& last = APP_STATE.openEpubPath;
  return FsHelpers::hasEpubExtension(last) && Storage.exists(last.c_str()) ? last : std::string();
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

int64_t lastSyncTime() { return lastSyncAt; }

void noteSynced(const int64_t epochSeconds) {
  if (epochSeconds > 0) lastSyncAt = epochSeconds;
}

namespace {
// On an OpenRouter key (minimux/Direct.h): no library, nothing to forget anywhere else, and the chapters are read
// into the memory here, with the device's own calls. Wi-Fi is joined only when there is a call to make.
RunResult runDirect(const AskMini::Config& config, const std::string& storyPath, const bool chapters,
                    const bool current, const std::vector<std::string>& forgets, const int64_t now,
                    const bool keepWifiForNextSync, const uint32_t t0) {
  RunResult result;
  if (!forgets.empty()) StoryMemory::forgotten(forgets);
  if (storyPath.empty()) return result;
  auto http = makeUniqueNoThrow<freeink::SecureHttpClient>();
  if (!http) return result;
  const bool wasConnected = WiFi.status() == WL_CONNECTED;
  bool tried = false, joined = false;
  double spent = 0;
  const auto model = Direct::storyModel(*http, &spent);
  const StoryMemory::CallModel call = [&](const std::string& system, const std::string& user, const bool json,
                                          const int maxTokens, std::string& out) {
    if (!tried) {
      tried = true;
      result.joinAttempted = !wasConnected;
      joined = joinWifi();
      LOG_INF("STORY", "Sleep story: Wi-Fi %d, free=%u maxAlloc=%u", joined ? 1 : 0, ESP.getFreeHeap(),
              ESP.getMaxAllocHeap());
    }
    if (!joined) {
      out = tr(STR_ASK_MINI_NETWORK_ERROR);
      return false;
    }
    return model(system, user, json, maxTokens, out);
  };
  const auto story =
      StoryMemory::directSleep(storyPath, config.spanish, chapters, current, Direct::chapterBytes(), call);
  http->end();
  http.reset();
  if ((story.read > 0 || story.current) && now > 0) lastSyncAt = now;
  if (tried && !wasConnected && joined && keepWifiForNextSync) {
    keptWifi = result.keptWifi = true;  // Sync on Sleep reuses it; main.cpp turns it off
  } else if (tried && !wasConnected) {
    WiFi.disconnect(true);
    WiFi.mode(WIFI_OFF);
  }
  LOG_INF("LIB", "Sleep story here: %d chapters, current %d, $%.4f, %u ms", story.read, story.current ? 1 : 0, spent,
          static_cast<unsigned>(millis() - t0));
  return result;
}
}  // namespace

RunResult run(const std::string& currentBookPath, const bool keepWifiForNextSync) {
  RunResult result;
  keptWifi = false;
  const uint32_t t0 = millis();
  AskMini::Config config;
  if (!AskMini::loadConfig(config)) return result;  // the brain (InkMux Prime) or an OpenRouter key
  // Settings > MiniMux: Sync at Sleep (the library; "sleep_sync": false in the setup file also turns it off), Story
  // Memory and This Chapter So Far (the story).
  const bool librarySync = config.sleepSync && SETTINGS.minimuxSleepSync;
  const bool storyChapters = SETTINGS.minimuxStory;
  const bool storyCurrent = SETTINGS.minimuxCurrent;

  std::vector<std::string> paths = librarySync ? loadChanged() : std::vector<std::string>{};
  if (librarySync && isBook(currentBookPath) && std::find(paths.begin(), paths.end(), currentBookPath) == paths.end()) {
    paths.push_back(currentBookPath);
  }
  const std::string storyPath = storyChapters || storyCurrent ? storyBookPath(currentBookPath) : std::string();
  const std::vector<std::string> forgets = StoryMemory::pendingForgets();
  if (paths.empty() && storyPath.empty() && forgets.empty()) return result;

  const int64_t now = trustedtime::trustedNow();
  if (powerManager.getBatteryPercentage() < MIN_BATTERY ||
      (now > 0 && lastSyncAt > 0 && now >= lastSyncAt && now - lastSyncAt < MIN_INTERVAL_S)) {
    if (!paths.empty()) saveChanged(paths);  // sent at a later sleep
    LOG_INF("LIB", "Sleep sync later: %u books waiting", static_cast<unsigned>(paths.size()));
    return result;
  }
  if (config.direct)
    return runDirect(config, storyPath, storyChapters, storyCurrent, forgets, now, keepWifiForNextSync, t0);
  if (paths.size() > MAX_CHANGED) paths.erase(paths.begin(), paths.end() - MAX_CHANGED);

  // The library: books whose status, progress or rating changed.
  LibrarySync sync;
  bool libraryReady = false;
  if (!paths.empty()) {
    if (!sync.beginBooks(paths)) {
      // Not in the library index (no index yet, or the books are gone): the full sync handles them.
      sync.finish();
      saveChanged({});
    } else {
      while (sync.walk(MAX_CHANGED)) {
      }
      libraryReady = sync.hasBatch();
      if (!libraryReady) {
        sync.finish();
        saveChanged({});
        LOG_INF("LIB", "Sleep sync: nothing new (%u ms)", static_cast<unsigned>(millis() - t0));
      }
    }
  }

  // The story so far: the current book's newly finished chapters (minimux/StoryMemory.h).
  std::string storyBody, storyId;
  if (!storyPath.empty()) {
    StoryMemory::buildRequest(storyPath, config.spanish, storyChapters, storyCurrent, storyBody, storyId);
  }
  if (!libraryReady && storyBody.empty() && forgets.empty()) return result;

  const bool wasConnected = WiFi.status() == WL_CONNECTED;
  result.joinAttempted = !wasConnected;
  int status = 0, storyStatus = 0;
  const bool joined = joinWifi();
  if (joined) {
    auto http = makeUniqueNoThrow<freeink::SecureHttpClient>();
    if (http) {
      if (libraryReady) {
        status = post(*http, config, "/library", sync.takeBatch(), REQUEST_TIMEOUT_MS);
        if (status == 200) sync.sent();
      }
      // Books forgotten in Settings > MiniMux, before the story so a forgotten book starts over.
      std::vector<std::string> sentForgets;
      for (const auto& id : forgets) {
        const std::string forgetBody = "{\"forget\":true,\"book\":{\"id\":\"" + id + "\"}}";
        if (post(*http, config, "/story", forgetBody, REQUEST_TIMEOUT_MS) == 200) sentForgets.push_back(id);
      }
      if (!sentForgets.empty()) StoryMemory::forgotten(sentForgets);
      if (!storyBody.empty()) {
        std::string reply;
        storyStatus = post(*http, config, "/story", storyBody, STORY_TIMEOUT_MS, &reply);
        storyBody.clear();
        storyBody.shrink_to_fit();
        if (storyStatus == 200 && !StoryMemory::applyReply(storyId, reply)) {
          LOG_ERR("STORY", "Story reply not kept");
        }
      }
      http->end();
    }
  }
  uint16_t books = 0;
  if (libraryReady) {
    books = sync.changedCount();
    sync.finish();  // books MiniMux did not take stay unsent and go next time
    saveChanged(status == 200 ? std::vector<std::string>{} : paths);
  }
  if ((status == 200 || storyStatus == 200) && now > 0) lastSyncAt = now;
  if (!wasConnected && joined && keepWifiForNextSync) {
    keptWifi = result.keptWifi = true;  // Sync on Sleep reuses it; main.cpp turns it off
  } else if (!wasConnected) {
    WiFi.disconnect(true);
    WiFi.mode(WIFI_OFF);
  }
  LOG_INF("LIB", "Sleep sync: %u books HTTP %d, story HTTP %d, %s, %u ms", books, status, storyStatus,
          wasConnected ? "plugin Wi-Fi" : "own Wi-Fi", static_cast<unsigned>(millis() - t0));
  return result;
}
}  // namespace minimux::SleepSync
