#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

// The story so far (2026-12-24): MiniMux's spoiler-safe memory of each book, kept ready offline.
//
// At sleep (minimux/SleepSync.h) the reader sends, for the current EPUB, read straight from the book file:
// - the chapters the owner has finished (before the saved position, never the chapter being read), at most
//   CHAPTERS_PER_SLEEP per sleep; a book already well under way sends only its last CATCH_UP chapters. The brain
//   reads them into the book's recap, people and places in the background; the new recap comes at the next sleep.
// - the chapter being read, up to the saved position, when that moved by CURRENT_STEP_BYTES or more. The brain
//   answers with a short "this chapter so far" at once.
// The memory comes back and is kept in STORY_DIR/<book id>.json, with "where you left off": the last lines read,
// taken from the reader when it closes. Everything shown is offline:
// - the Previously page when a book is opened after the time set in Settings > Reader > Previously Page away,
// - "Story so far", "What's going on?" and "Who are these characters?" in the reader's Ask MiniMux picker.
namespace minimux::StoryMemory {
constexpr char STORY_DIR[] = "/.crossmux/story";
constexpr size_t CHAPTERS_PER_SLEEP = 2;
constexpr int CATCH_UP = 3;
constexpr size_t MAX_CHAPTER_BYTES = 40000;
constexpr uint32_t CURRENT_STEP_BYTES = 1500;  // about a page and a half
constexpr size_t LEFT_OFF_BYTES = 360;

struct Entry {
  std::string name, note;
};

struct Story {
  std::string id, title, uptoTitle, recap;
  int upto = -1;       // last spine index read into the memory by the brain
  int have = -1;       // last spine index the brain has (read or still waiting)
  int64_t readAt = 0;  // epoch seconds: last time this book was opened or closed on this device
  std::vector<Entry> people, terms;
  // This chapter so far: the brain's summary of chapter `currentSpine` up to `currentOffset` bytes of its text.
  int currentSpine = -1;
  uint32_t currentOffset = 0;
  std::string currentTitle, currentSummary;
  // Where you left off (device only): the last lines read, in chapter `leftOffSpine`.
  int leftOffSpine = -1;
  std::string leftOffChapter, leftOff;

  bool hasRecap() const { return !recap.empty(); }
  // The current chapter's summary, when it is about a chapter not yet in the recap.
  bool hasCurrent() const { return !currentSummary.empty() && currentSpine > upto; }
  // Worth a Previously page: a chapter name alone is not.
  bool hasAnything() const { return hasRecap() || hasCurrent() || !leftOff.empty(); }
};

bool load(const std::string& bookId, Story& out);  // false when there is no file for the book
bool save(const Story& story);

// Story so far: the recap, then the people and the places and things.
std::string displayText(const Story& story);
// Previously and "What's going on?": the recap, this chapter so far, and where you left off. Short on purpose.
std::string previouslyText(const Story& story);
// "Who are these characters?": the people met so far; empty when there are none.
std::string peopleText(const Story& story);
// "Through <chapter>" line for the screen's footer; empty when unknown.
std::string throughLine(const Story& story);

// EPUB chapter markup to plain text: tags dropped, block ends as newlines, entities decoded, whitespace folded.
// Stops at `maxBytes` of output.
std::string htmlToText(const char* html, size_t size, size_t maxBytes = MAX_CHAPTER_BYTES);
// The last `maxBytes` or so of `text`, starting at a sentence (or failing that, a word).
std::string tailFrom(const std::string& text, size_t maxBytes);

// What to send at sleep for the book at `bookPath` (EPUB only). `body` is the POST /story JSON, empty when there is
// nothing to send or fetch. `bookId` is set whenever the book could be read.
// `chapters` / `current`: Settings > MiniMux > Story Memory / This Chapter So Far.
bool buildRequest(const std::string& bookPath, bool spanish, bool chapters, bool current, std::string& body,
                  std::string& bookId);
// Stores the "story" object of a POST /story reply. False when it is not one.
bool applyReply(const std::string& bookId, const std::string& replyJson);

// For the reader, on open: whether to show the Previously page now (by the Previously Page setting), then mark the
// book opened now. `story` is filled when there is a memory to show.
bool takePreviously(const std::string& title, Story& story);
// Settings > MiniMux > Forget This Book's Story: deletes the book's memory here and asks the brain to forget it at
// the next sleep (takeForgets).
bool forget(const std::string& title);
// Book ids waiting to be forgotten by the brain; `sent` removes them once it has.
std::vector<std::string> pendingForgets();
void forgotten(const std::vector<std::string>& ids);
// Books with a memory on this device (MiniMux Status).
int bookCount();
// The title of the EPUB at `path` from its cache, empty when it cannot be read.
std::string titleOf(const std::string& path);

// For the reader, on close: where you left off, and the book closed now.
void noteLeftOff(const std::string& title, int spine, const std::string& chapterTitle, const std::string& lastText);
}  // namespace minimux::StoryMemory
