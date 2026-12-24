#pragma once

#include <EpdFontFamily.h>

#include <memory>
#include <string>
#include <vector>

#include "activities/Activity.h"
#include "util/ButtonNavigator.h"

struct Rect;
namespace freeink {
class SecureHttpClient;
}
namespace minimux {
class LibrarySync;
}

// Ask Mini (MiniMux reading companion). Three ways in:
// - Handoff: a one-shot screen the reader or Home replaces itself with, so ActivityManager runs their onExit()
//   before the restart into the ASK_MINI network boot (the KOReader Sync pattern).
// - Network: the network boot. Joins Wi-Fi, sends the saved request (minimux/AskMini.h), shows the answer, and on
//   Back restarts into the book or Home. "Ask more" types a follow-up and sends it on the same connection.
// - LastAnswer: shows the answer saved by the last question, without the network; "Ask more" restarts into the
//   network boot with the follow-up.
class AskMiniActivity final : public Activity {
 public:
  enum class Mode : uint8_t { Handoff, Network, LastAnswer };
  // `origin` is AskMini::FROM_READER or AskMini::FROM_HOME.
  AskMiniActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, Mode mode, uint32_t origin);
  ~AskMiniActivity() override;

  void onEnter() override;
  void onExit() override;
  void loop() override;
  void render(RenderLock&&) override;
  bool preventAutoSleep() override { return state == State::Joining || state == State::Asking; }

 private:
  enum class State : uint8_t { Starting, Joining, Connecting, Syncing, Asking, Answer, Failed };
  const Mode mode;
  const uint32_t origin;
  State state = State::Starting;
  bool wifiActivated = false;
  bool restartArmed = false;
  std::string label;     // the question as shown above the answer
  std::string request;   // JSON body, loaded from SD
  std::string answer;    // reply text, or the error text in Failed
  std::string costLine;  // under the answer: what it cost and today's total, from the brain's reply
  std::vector<std::string> lines;
  size_t labelLineCount = 0;  // the first lines, drawn bold
  std::vector<std::vector<std::string>> pages;
  int page = 0;
  int layoutWidth = 0;
  int layoutHeight = 0;
  ButtonNavigator buttonNavigator;
  // The answer is set in the book's look (minimux/AskMini.h Look); UI_12 until it is loaded.
  int bodyFont = 0;
  int bodyLineHeight = 0;
  int sideMargin = 0;
  uint8_t alignment = 0;          // the book's paragraph alignment
  std::vector<uint8_t> lineEnds;  // per line: 1 when it ends a paragraph (never stretched)
  bool lookLoaded = false;
  unsigned long joinStarted = 0;  // Joining: when the direct join to the last network began
  bool joinUsedBssid = false;     // Joining: the remembered access point and channel were used
  // Kept open on the network boot so "Ask more" skips the TLS handshake.
  std::unique_ptr<freeink::SecureHttpClient> http;
  // Library sync (minimux/LibrarySync.h): once per network boot, after the answer or, for "What should I read
  // next?", before the question.
  std::unique_ptr<minimux::LibrarySync> library;
  bool libraryDone = false;

  void fail(std::string message);
  void connect();
  bool startQuickJoin();
  void syncLibraryNow();
  void syncLibraryStep();
  bool postLibrary(const std::string& body);
  void endLibrarySync();
  void pollQuickJoin();
  void openWifiScreen();
  void ask();
  void layout();
  void leave();
  void askMore();
  void loadBookLook();
  void releaseBookLook();
  void drawLine(int font, int x, int width, int y, const std::string& text, EpdFontFamily::Style style,
                bool endsParagraph) const;
  void sendFollowUp(const std::string& typed);
  Rect askMoreRect() const;  // the touch button under the answer
  void nextPage();
  void previousPage();
};
