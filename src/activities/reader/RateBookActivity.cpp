#include "RateBookActivity.h"

#include <I18n.h>
#include <Logging.h>
#include <Memory.h>
#include <TrustedTime.h>

#include <vector>

#include "activities/ActivityResult.h"
#include "activities/util/KeyboardEntryActivity.h"
#include "activities/util/OptionSelectionActivity.h"
#include "minimux/BookRatings.h"

namespace {
constexpr size_t RATING_NOTE_MAX = 300;
// Rows of the picker, best first; the last is "Didn't finish it".
constexpr uint8_t REACTION_FOR_ROW[] = {BookRatings::Loved, BookRatings::Liked, BookRatings::Okay,
                                        BookRatings::Disliked};
constexpr int DROPPED_ROW = 4;
}  // namespace

RateBookActivity::RateBookActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, std::string title,
                                   std::string author, const bool readerMode)
    : Activity("RateBook", renderer, mappedInput),
      title(std::move(title)),
      author(std::move(author)),
      readerMode(readerMode) {}

void RateBookActivity::onEnter() {
  Activity::onEnter();
  const std::string id = BookRatings::bookId(title);
  BookRatings::Rating existing;
  const bool rated = BookRatings::load(id, existing) && existing.reaction != BookRatings::None;
  // Shown once is enough for the end-of-book prompt, answered or not.
  if (!existing.asked) {
    existing.asked = true;
    if (!BookRatings::save(id, existing)) LOG_ERR("RATE", "Could not note the rating prompt");
  }
  std::vector<std::string> options;
  options.reserve(5);
  options.emplace_back(tr(STR_RATE_LOVED));
  options.emplace_back(tr(STR_RATE_LIKED));
  options.emplace_back(tr(STR_RATE_OKAY));
  options.emplace_back(tr(STR_RATE_DISLIKED));
  options.emplace_back(tr(STR_RATE_DROPPED));
  int selected = 0;
  if (rated) {
    for (int row = 0; row < 4; ++row) {
      if (REACTION_FOR_ROW[row] == existing.reaction) selected = row;
    }
  }
  auto picker =
      makeUniqueNoThrow<OptionSelectionActivity>(renderer, mappedInput, "RateBook", StrId::STR_RATE_BOOK,
                                                 std::move(options), static_cast<uint8_t>(selected), readerMode, true);
  if (!picker) {
    finish();
    return;
  }
  startActivityForResult(std::move(picker), [this](const ActivityResult& result) {
    const auto* choice = result.isCancelled ? nullptr : std::get_if<OptionSelectionResult>(&result.data);
    if (!choice) {
      finish();
      return;
    }
    if (choice->index == DROPPED_ROW) {
      // "Didn't finish it" still asks how it was, so taste is learned from dropped books too.
      auto again = makeUniqueNoThrow<OptionSelectionActivity>(
          renderer, mappedInput, "RateBook", StrId::STR_RATE_DROPPED_HOW,
          std::vector<std::string>{tr(STR_RATE_LIKED), tr(STR_RATE_OKAY), tr(STR_RATE_DISLIKED)}, 2, readerMode, true);
      if (!again) {
        store(BookRatings::Disliked, true, "");
        return;
      }
      startActivityForResult(std::move(again), [this](const ActivityResult& how) {
        const auto* pick = how.isCancelled ? nullptr : std::get_if<OptionSelectionResult>(&how.data);
        const uint8_t reaction = !pick ? BookRatings::Disliked : REACTION_FOR_ROW[pick->index + 1];
        askNote(reaction, true);
      });
      return;
    }
    askNote(REACTION_FOR_ROW[choice->index], false);
  });
}

void RateBookActivity::askNote(const uint8_t reaction, const bool dropped) {
  auto keyboard =
      makeUniqueNoThrow<KeyboardEntryActivity>(renderer, mappedInput, tr(STR_RATE_NOTE), "", RATING_NOTE_MAX);
  if (!keyboard) {
    store(reaction, dropped, "");
    return;
  }
  startActivityForResult(std::move(keyboard), [this, reaction, dropped](const ActivityResult& typed) {
    const auto* text = typed.isCancelled ? nullptr : std::get_if<KeyboardResult>(&typed.data);
    store(reaction, dropped, text ? text->text : std::string());
  });
}

void RateBookActivity::store(const uint8_t reaction, const bool dropped, std::string note) {
  BookRatings::Rating rating;
  BookRatings::load(BookRatings::bookId(title), rating);  // keeps "read elsewhere"
  rating.reaction = reaction;
  rating.dropped = dropped;
  rating.note = std::move(note);
  rating.asked = true;
  const int64_t now = trustedtime::trustedNow();
  rating.at = now > 0 ? static_cast<uint32_t>(now) : 0;
  if (!BookRatings::save(BookRatings::bookId(title), rating)) LOG_ERR("RATE", "Could not save the rating");
  LOG_INF("RATE", "Rated: reaction %u, dropped %d, note %u chars", reaction, dropped,
          static_cast<unsigned>(rating.note.size()));
  finish();
}
