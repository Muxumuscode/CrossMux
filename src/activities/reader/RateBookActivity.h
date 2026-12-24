#pragma once

#include <string>

#include "activities/Activity.h"

// "How was this book?" (2026-12-24): four reactions and "Didn't finish it", then an optional note in the owner's
// words. Saved on the SD card (minimux/BookRatings.h) and sent to MiniMux with the next library sync, so it learns
// what they like. Opened from the reader's Ask MiniMux menu, and once by itself at the end of a book.
class RateBookActivity final : public Activity {
 public:
  RateBookActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, std::string title, std::string author,
                   bool readerMode);
  void onEnter() override;

 private:
  const std::string title;
  const std::string author;
  const bool readerMode;
  void askNote(uint8_t reaction, bool dropped);
  void store(uint8_t reaction, bool dropped, std::string note);
};
