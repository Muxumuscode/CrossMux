#pragma once

#include <string>

// MiniMux sync at sleep (2026-12-24). When the device goes to sleep, after the reader has saved and the sleep screen
// is up, the books that changed since MiniMux last had them (the book just read, books rated or marked finished in
// the Library) go to the brain as one small POST /library. It uses the Wi-Fi connection sleep plugins such as
// KOSync opened, or joins the last network itself. Nothing is asked of the model, so it is quick and costs nothing.
//
// Skipped when: Ask MiniMux is not set up, "sleep_sync": false in /.crossmux/minimux.json, the battery is under
// 20%, the last sleep sync was under 15 minutes ago, nothing changed, or there is no Wi-Fi within 8 seconds. Books
// not sent wait for the next sleep (and the full sync after each Ask still runs).
namespace minimux::SleepSync {
// Remembers a book to send at the next sleep (rated, marked finished, or otherwise changed outside the reader).
void markChanged(const std::string& path);
// Called by ActivityManager::goToSleep. `currentBookPath`: the book open when sleep began, if any.
void run(const std::string& currentBookPath);
}  // namespace minimux::SleepSync
