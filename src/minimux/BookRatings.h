#pragma once

#include <cstdint>
#include <string>
#include <vector>

// The owner's reactions to books (2026-12-24), kept on the SD card and sent to MiniMux with the library
// (minimux/LibrarySync.h) so it learns what they like. Four reactions plus "did not finish", and an optional note.
namespace BookRatings {
inline constexpr const char* DIR_PATH = "/.crossmux/library";
inline constexpr const char* PATH = "/.crossmux/library/ratings.json";

// Best first, as the brain reads them (library.js REACTIONS). None: not rated.
enum Reaction : uint8_t { None = 0, Disliked = 1, Okay = 2, Liked = 3, Loved = 4 };

struct Rating {
  uint8_t reaction = None;
  bool dropped = false;    // "Didn't finish it"
  std::string note;        // what stood out, in the owner's words
  uint32_t at = 0;         // epoch seconds, 0 when the clock was unknown
  bool asked = false;      // the end-of-book prompt was shown (answered or skipped)
  bool elsewhere = false;  // read on another device: MiniMux counts it read; this device's finished count does not
};

// A book's id: 16 hex digits of a hash of its title, folded (case, spacing and punctuation ignored), so it survives
// renames and moves. Only the title: the library index harmonises author spellings across books, so the reader's
// author and the index's can differ for the same book.
std::string bookId(const std::string& title);

bool load(const std::string& id, Rating& out);  // false when the book has no entry
bool save(const std::string& id, const Rating& rating);

// Every rated book as a small mark, sorted by id, for drawing ratings on Library rows without reading the file per
// row. mark: 1..4 the reaction, DROPPED_MARK for "didn't finish it".
inline constexpr uint8_t DROPPED_MARK = 5;
struct Mark {
  uint64_t id;
  uint8_t mark;
};
std::vector<Mark> loadMarks();
// Read on another device (Library: Mark as Finished, On another device).
bool readElsewhere(const std::string& title);
bool setReadElsewhere(const std::string& title, bool elsewhere);
// The mark for a title in `marks` (from loadMarks), 0 when not rated.
uint8_t markFor(const std::vector<Mark>& marks, const std::string& title);
}  // namespace BookRatings
