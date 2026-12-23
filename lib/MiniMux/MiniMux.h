#pragma once
// MiniMux client core: the part of "Ask Mini" that does not depend on the board, so it can move to another device
// unchanged (LilyGo T5 now, Metalio E-Ink 4 Plus later) and is tested on a computer. Plain C++17: no Arduino, no
// ArduinoJson, no renderer.
//
// The brain is the owner's MiniMux Worker. A question is one JSON POST to its /ask:
//   { "text": "<optional typed question>",
//     "audio": "<optional base64 16 kHz mono 16-bit WAV>",
//     "reading": { "title", "author", "chapter", "progress": 0-100, "text": "<last ~12k bytes up to the reader>",
//                  "preset": "going_on|explain|characters", "lang": "en|es" } }
// and the reply is JSON with "text" (plain text, up to about 1,100 characters) or "error".
#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

namespace minimux {

enum class Preset : uint8_t { None, GoingOn, Explain, Characters };
const char* presetId(Preset p);  // "" for None

struct ReadingContext {
  std::string title, author, chapter;
  int progress = -1;    // percent 0-100, -1 unknown
  std::string passage;  // already clipped (see clipPassage)
  Preset preset = Preset::None;
  bool spanish = false;
};

// Where a question comes from. The touch keyboard and the preset buttons today, a microphone / push-to-talk later: the
// activity asks a source and sends whatever it returns, so text and voice share one send path.
struct Question {
  std::string text;          // typed words; may be empty when preset or audio is set
  std::vector<uint8_t> wav;  // 16 kHz mono 16-bit WAV, empty for a typed question
  Preset preset = Preset::None;
  bool empty() const { return text.empty() && wav.empty() && preset == Preset::None; }
};
class QuestionSource {
 public:
  virtual ~QuestionSource() = default;
  virtual const char* name() const = 0;  // "keyboard", "preset", "microphone"
  virtual bool available() const = 0;    // false when the hardware is not there
};

constexpr size_t kPassageBytes =
    12000;  // what "What is going on" sends: the end of the text before the reader's position

// The last maxBytes of `text`, never starting inside a UTF-8 character, preferring to start at a word boundary.
std::string clipPassage(std::string_view text, size_t maxBytes = kPassageBytes);

// Escapes for a JSON string (quotes, backslash, control characters; UTF-8 passes through, invalid bytes become U+FFFD).
void appendJsonString(std::string& out, std::string_view s);

void base64Encode(const uint8_t* data, size_t len, std::string& out);

// The request body. `reading` may be null for a plain question with no book.
std::string buildAskJson(const Question& q, const ReadingContext* reading);

struct Answer {
  bool ok = false;
  std::string text;  // the reply, or the error message when !ok
  int status = 0;    // HTTP status when known
};
// Reads "text" or "error" from the brain's reply (a flat JSON object, other keys and nesting skipped).
Answer parseAnswer(std::string_view json, int httpStatus = 0);

// Screen paging. `measure` returns the pixel width of a string, so the same code works for any font and screen.
std::vector<std::string> wrapLines(std::string_view text, int maxWidth,
                                   const std::function<int(const std::string&)>& measure);
std::vector<std::vector<std::string>> paginate(const std::vector<std::string>& lines, size_t linesPerPage);

}  // namespace minimux
