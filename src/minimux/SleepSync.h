#pragma once

#include <string>

// MiniMux sync at sleep (2026-12-24). When the device goes to sleep, after the reader has saved and the sleep screen
// is up, the books that changed since MiniMux last had them (the book just read, books rated or marked finished in
// the Library) go to the brain as one small POST /library. The current EPUB's newly finished chapters go up as
// POST /story on the same connection, and the story so far that comes back is kept on SD (minimux/StoryMemory.h). It
// uses the Wi-Fi connection sleep plugins such as KOSync opened, or joins the last network itself. CrossInk's own Sync
// on Sleep runs after it and reuses that connection (see run()), so one sleep joins Wi-Fi at most once. Nothing is
// asked of the model, so it is quick and costs nothing.
//
// Skipped when: Ask MiniMux is not set up, "sleep_sync": false in /.crossmux/minimux.json, the battery is under
// 20%, the last sleep sync was under 15 minutes ago, nothing changed, or there is no Wi-Fi within 8 seconds. Books
// not sent wait for the next sleep (and the full sync after each Ask still runs).
namespace minimux::SleepSync {
// Remembers a book to send at the next sleep (rated, marked finished, or otherwise changed outside the reader).
void markChanged(const std::string& path);
struct RunResult {
  bool joinAttempted = false;  // it tried to join Wi-Fi itself (no connection was up)
  bool keptWifi = false;       // it joined and left the connection up for the next sync
};
// Called by ActivityManager::goToSleep. `currentBookPath`: the book open when sleep began, if any.
// `keepWifiForNextSync`: Sync on Sleep runs next, so leave a connection this joined up for it to reuse
// (main.cpp turns it off afterwards through takeKeptWifi()).
RunResult run(const std::string& currentBookPath, bool keepWifiForNextSync = false);
// True once if the last run() left its own connection up; the caller must turn Wi-Fi off.
bool takeKeptWifi();
// When the last sleep sync reached MiniMux (epoch seconds; 0: not since the last restart). For MiniMux Status.
int64_t lastSyncTime();
// Sync Now reached MiniMux at `epochSeconds` (shown in MiniMux Status; the next sleep sync waits its 15 minutes).
void noteSynced(int64_t epochSeconds);
}  // namespace minimux::SleepSync
