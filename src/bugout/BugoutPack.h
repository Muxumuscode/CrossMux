#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "InkMuxBuild.h"

// Bugout Ink (2026-12-26): the Bugout Kit emergency cards and numbers, read from /bugout/ on the SD card.
// The files are Bugout Kit's own (mux/web/cards.json, cards-es.json, emergency.json), copied unchanged. The reader
// only shows what they say: no text is shortened, reworded or generated here, and a file that is missing or does
// not read as a whole is reported instead of showing part of a card.
//
// All text sits in one buffer per file (one large allocation, which goes to PSRAM on the T5) with offsets into it,
// instead of hundreds of small strings in internal RAM.
namespace bugout {

enum class Lang : uint8_t { En = 0, Es = 1 };
enum class FileState : uint8_t { Ok, Missing, Damaged };

constexpr const char* kDir = "/bugout";
constexpr const char* kCardsEn = "/bugout/cards.json";
constexpr const char* kCardsEs = "/bugout/cards-es.json";
constexpr const char* kNumbers = "/bugout/emergency.json";

// A list of strings inside a Text buffer: `count` entries of `Text::refs` from `first`.
struct Span {
  uint16_t first = 0;
  uint16_t count = 0;
};

struct Text {
  std::string chars;           // every string, each ending in '\0'
  std::vector<uint32_t> refs;  // offsets of list entries into chars
  uint32_t add(const char* s);
  Span addList(const std::vector<const char*>& items);
  const char* at(uint32_t offset) const { return chars.c_str() + offset; }
  const char* item(const Span& span, int i) const { return at(refs[span.first + i]); }
  void clear();
};

struct Card {
  uint32_t title = 0;
  bool emergency = false;
  Span steps, dont, help, sources;
  Span keys, loose, unless;  // search words: the card's own keys, weaker words, and what rules it out (tab = and)
};

// One language's cards, in cards.json's order (Spanish ones follow the English ids).
struct CardSet {
  FileState state = FileState::Missing;
  const char* file = kCardsEn;  // the file to blame when state is not Ok
  Text text;
  std::vector<Card> cards;
  uint32_t disclaimer = 0;
};

struct Country {
  uint32_t name, police, ambulance, fire, note;
};

struct Numbers {
  FileState state = FileState::Missing;
  Text text;
  std::vector<Country> countries;
  uint32_t source = 0, tip = 0;
};

class Pack {
 public:
  // Reads all three files. Each is checked on its own: Spanish needs both card files, numbers need only theirs.
  void load();
  void release();

  const CardSet& cards(Lang lang) const { return lang == Lang::Es ? es : en; }
  const Numbers& numbers() const { return nums; }
  // cards.json's "version" date ("2026-12-26" from "2026-12-26g"), or empty when it has none.
  const std::string& date() const { return cardDate; }
  // cards.json's "checked" note, word for word (English only: cards-es.json has none).
  const char* checkedNote() const { return en.text.at(checked); }

  // Indexes of the cards for the list: emergencies first, then the rest, each in the file's order.
  std::vector<int> listOrder() const;
  // Cards whose own words match the typed ones, in either language: first those matched by a keyword or the
  // title, then those matched only by a weaker word, each group as listOrder() orders it. Nothing means not covered.
  std::vector<int> search(const std::string& query) const;

 private:
  CardSet en, es;
  Numbers nums;
  std::string cardDate;
  uint32_t checked = 0;
};

// Lowercase, accents folded (á -> a, ñ -> n), apostrophes dropped, everything else not a letter or digit a single
// space, with a space at each end: " cant breathe ". Bugout Kit folds questions the same way.
std::string fold(const char* text);

// The owner's choices, kept in /.crossmux/bugout.json.
struct Prefs {
  std::string country;
  Lang lang = Lang::En;
  static Prefs load();
  bool save() const;
};

}  // namespace bugout
