#pragma once
// Ask Mini: the firmware side of the MiniMux reading companion. The board-independent request and reply code is in
// lib/MiniMux; this file owns the SD files that carry a question across the restart into network mode.
//
// Flow: the reader collects the question and its reading context, writes REQUEST_PATH and restarts into the
// ASK_MINI network boot (TLS needs the internal RAM an open book holds). AskMiniActivity sends the request, shows
// the answer, keeps it in ANSWER_PATH and restarts back into the book.
#include <MiniMux.h>

#include <string>

class Section;

namespace AskMini {

// Written by hand or from a computer; never part of the repository. Example:
//   { "url": "https://brain.example.workers.dev/ask", "token": "<device token>",
//     "header": "X-Device-Token", "lang": "en" }
constexpr char CONFIG_PATH[] = "/.crossmux/minimux.json";
constexpr char DIR_PATH[] = "/.crossmux/ask";
constexpr char REQUEST_PATH[] = "/.crossmux/ask/request.json";
constexpr char LABEL_PATH[] = "/.crossmux/ask/question.txt";
constexpr char ANSWER_PATH[] = "/.crossmux/ask/answer.txt";

// Network boot payload: where Back returns to.
constexpr uint32_t FROM_HOME = 0;
constexpr uint32_t FROM_READER = 1;

struct Config {
  std::string url;  // full /ask URL; a bare service address gets "/ask" appended
  std::string token;
  std::string header = "X-Device-Token";
  bool spanish = false;
  bool valid() const { return !url.empty() && !token.empty(); }
};
bool loadConfig(Config& out);
bool isConfigured();

// The text of the current chapter up to the end of `page`, walking back over cached pages until it has about
// minimux::kPassageBytes. Returns an empty string when nothing could be read.
std::string collectPassage(Section& section, int page);

// Writes the request body and the label shown above the answer. False when the SD write failed.
bool saveRequest(const minimux::Question& question, const minimux::ReadingContext* reading, const std::string& label);
bool loadRequest(std::string& body, std::string& label);

bool saveAnswer(const std::string& label, const std::string& text);
bool loadAnswer(std::string& label, std::string& text);

}  // namespace AskMini
