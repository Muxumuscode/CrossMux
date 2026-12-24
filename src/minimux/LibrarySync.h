#pragma once

#include <LibraryIndexFile.h>

#include <cstdint>
#include <string>
#include <vector>

// Library and reading sync with MiniMux (2026-12-24). Walks the library index a few books at a time, works out
// each book's status (unread, reading, finished, did not finish), progress, reading time, dates and the owner's
// reaction (BookRatings), and queues only the books that changed since the last sync. Books no longer on the card
// go as `removed`. The Ask MiniMux network boot sends the batches as POST /library on its open connection
// (AskMiniActivity), so a sync costs no extra restart.
namespace minimux {
class LibrarySync {
 public:
  static constexpr size_t BATCH_BOOKS = 50;

  // false when there is no library index yet (the Library screen builds it).
  bool begin();
  // Only these books (the sleep sync, minimux/SleepSync.h): no removed books are reported, and books not walked
  // keep what MiniMux had. At most library::LibraryIndexFile::MAX_IDENTITY_LOOKUPS paths; false when none of them
  // is in the index.
  bool beginBooks(const std::vector<std::string>& paths);
  // Looks at up to `count` more books. Returns true while books remain.
  bool walk(uint16_t count);
  bool walking() const { return next < total; }
  // A batch is ready: a full one, or the rest once the walk is over.
  bool hasBatch() const;
  // The next POST /library body; call sent() once the brain took it.
  std::string takeBatch();
  void sent();
  // After the last batch: remembers what the brain has, for the next sync's change check.
  bool finish();
  uint16_t changedCount() const { return changed; }

  struct Seen {
    uint64_t id;
    uint32_t hash;
  };

 private:
  library::LibraryIndexFile index;
  uint16_t next = 0;
  uint16_t total = 0;
  uint16_t changed = 0;
  bool partial = false;             // beginBooks(): only `focus` is walked
  std::vector<uint16_t> focus;      // their record ordinals
  std::vector<Seen> previous;       // what the brain had after the last sync, sorted by id
  std::vector<Seen> current;        // this walk
  std::vector<std::string> queued;  // JSON objects of changed books not yet sent
  std::vector<Seen> queuedSeen;     // their ids and hashes
  size_t batchCount = 0;            // books in the batch handed out by takeBatch()
  bool removedQueued = false;
  bool removedSent = false;

  void addBook(uint16_t ordinal);
  std::vector<uint64_t> removedIds() const;
};
}  // namespace minimux
