#pragma once

#include <string>
#include <vector>

#include "activities/Activity.h"
#include "util/ButtonNavigator.h"

// Ask Mini (MiniMux reading companion). Three ways in:
// - Handoff: a one-shot screen the reader or Home replaces itself with, so ActivityManager runs their onExit()
//   before the restart into the ASK_MINI network boot (the KOReader Sync pattern).
// - Network: the network boot. Joins Wi-Fi, sends the saved request (minimux/AskMini.h), shows the answer, and on
//   Back restarts into the book or Home.
// - LastAnswer: shows the answer saved by the last question, without the network.
class AskMiniActivity final : public Activity {
 public:
  enum class Mode : uint8_t { Handoff, Network, LastAnswer };
  // `origin` is AskMini::FROM_READER or AskMini::FROM_HOME.
  AskMiniActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, Mode mode, uint32_t origin);

  void onEnter() override;
  void onExit() override;
  void loop() override;
  void render(RenderLock&&) override;
  bool preventAutoSleep() override { return state == State::Asking; }

 private:
  enum class State : uint8_t { Starting, Connecting, Asking, Answer, Failed };
  const Mode mode;
  const uint32_t origin;
  State state = State::Starting;
  bool wifiActivated = false;
  bool restartArmed = false;
  std::string label;    // the question as shown above the answer
  std::string request;  // JSON body, loaded from SD
  std::string answer;   // reply text, or the error text in Failed
  std::vector<std::string> lines;
  size_t labelLineCount = 0;  // the first lines, drawn bold
  std::vector<std::vector<std::string>> pages;
  int page = 0;
  int layoutWidth = 0;
  int layoutHeight = 0;
  ButtonNavigator buttonNavigator;

  void fail(std::string message);
  void connect();
  void ask();
  void layout();
  void leave();
  void nextPage();
  void previousPage();
};
