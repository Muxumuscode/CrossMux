#include "LibrarySync.h"

#include <ArduinoJson.h>
#include <Epub.h>
#include <FsHelpers.h>
#include <HalStorage.h>
#include <LibraryBuilder.h>
#include <LibraryFormat.h>
#include <Logging.h>
#include <Xtc.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "RecentBooksStore.h"
#include "activities/home/RecentBookProgress.h"
#include "activities/reader/BookReadingStats.h"
#include "minimux/BookRatings.h"

namespace minimux {
namespace {
constexpr const char* SENT_PATH = "/.crossmux/library/sent.bin";
constexpr uint32_t SENT_MAGIC = 0x4C534E31;  // "LSN1"

uint32_t fnv32(const std::string& s) {
  uint32_t h = 2166136261u;
  for (const char c : s) h = (h ^ static_cast<uint8_t>(c)) * 16777619u;
  return h;
}

std::string dateText(const ReadingStatsDate& d) {
  if (!d.isValid()) return "";
  char out[11];
  snprintf(out, sizeof(out), "%04u-%02u-%02u", d.year, d.month, d.day);
  return out;
}

bool loadSent(std::vector<LibrarySync::Seen>& out);
}  // namespace

bool LibrarySync::begin() {
  if (!index.open(library::libraryIndexPath())) {
    LOG_INF("LIB", "No library index yet; nothing to sync");
    return false;
  }
  total = index.bookCount();
  next = 0;
  changed = 0;
  current.clear();
  current.reserve(total);
  queued.clear();
  queuedSeen.clear();
  removedQueued = removedSent = false;
  partial = false;
  focus.clear();
  previous.clear();
  loadSent(previous);
  std::sort(previous.begin(), previous.end(), [](const Seen& a, const Seen& b) { return a.id < b.id; });
  LOG_INF("LIB", "Library sync: %u books, %u known to MiniMux", total, static_cast<unsigned>(previous.size()));
  return true;
}

bool LibrarySync::beginBooks(const std::vector<std::string>& paths) {
  if (!begin()) return false;
  partial = true;
  library::BookIdentity books[library::LibraryIndexFile::MAX_IDENTITY_LOOKUPS];
  uint16_t rows[library::LibraryIndexFile::MAX_IDENTITY_LOOKUPS];
  const size_t count = std::min(paths.size(), library::LibraryIndexFile::MAX_IDENTITY_LOOKUPS);
  for (size_t i = 0; i < count; ++i) {
    // Size 0: the index decides by the path alone.
    books[i] = {library::clixPathHash(paths[i].data(), paths[i].size()), 0};
    rows[i] = 0xFFFF;
  }
  if (count == 0 || !index.recentRowsFor(books, count, rows)) return false;
  for (size_t i = 0; i < count; ++i) {
    if (rows[i] == 0xFFFF) continue;
    const uint16_t ordinal = index.ordinalForRow(library::SortOrder::RecentAsc, rows[i]);
    if (ordinal != 0xFFFF && std::find(focus.begin(), focus.end(), ordinal) == focus.end()) focus.push_back(ordinal);
  }
  total = static_cast<uint16_t>(focus.size());
  return total > 0;
}

bool LibrarySync::walk(const uint16_t count) {
  for (uint16_t i = 0; i < count && next < total; ++i) {
    const uint16_t at = next++;
    addBook(partial ? focus[at] : at);
  }
  if (next >= total && !removedQueued) {
    removedQueued = true;
    std::sort(current.begin(), current.end(), [](const Seen& a, const Seen& b) { return a.id < b.id; });
  }
  return next < total;
}

void LibrarySync::addBook(const uint16_t ordinal) {
  library::ClixRecord record{};
  std::string title, author, path, series, genre;
  if (!index.readRecord(ordinal, record) || !index.readDisplayText(record, title, author) ||
      !index.readPath(record, path)) {
    return;
  }
  index.readSeries(record, series);
  index.readGenre(record, genre);
  // The book's number in its series (V6 sortable float bits, see LibraryBuilder parseSeriesPosition), so MiniMux
  // can tell which book of a series comes next. 0: unknown.
  float seriesNumber = 0;
  uint32_t positionBits = library::CLIX_UNKNOWN_SERIES_POSITION;
  if (!series.empty() && index.readSeriesPosition(record, positionBits) &&
      positionBits != library::CLIX_UNKNOWN_SERIES_POSITION) {
    const uint32_t bits = positionBits & 0x80000000u ? positionBits ^ 0x80000000u : ~positionBits;
    memcpy(&seriesNumber, &bits, sizeof(seriesNumber));
    if (!std::isfinite(seriesNumber) || seriesNumber < 0) seriesNumber = 0;
  }
  const std::string idText = BookRatings::bookId(title);
  const uint64_t id = strtoull(idText.c_str(), nullptr, 16);
  for (const Seen& s : current) {
    if (s.id == id) return;  // the same book twice on the card
  }

  // Progress and reading time from the reader's own caches; a book never opened has neither.
  int progress = 0;
  uint32_t seconds = 0;
  bool completed = false;
  std::string started, finished;
  std::string cachePath;
  if (FsHelpers::hasEpubExtension(path)) {
    cachePath = Epub(path, "/.crosspoint").getCachePath();
  } else if (FsHelpers::hasXtcExtension(path)) {
    cachePath = Xtc(path, "/.crosspoint").getCachePath();
  }
  if (!cachePath.empty() && Storage.exists(cachePath.c_str())) {
    const RecentBook book{path, title, author, {}};
    const float percent = FsHelpers::hasEpubExtension(path) ? RecentBookProgress::loadCachedEpubPercent(book)
                                                            : RecentBookProgress::loadPercent(book);
    if (percent > 0) progress = std::min(100, static_cast<int>(std::lround(percent)));
    const BookReadingStats stats = BookReadingStats::load(cachePath);
    seconds = stats.totalReadingSeconds;
    completed = stats.isCompleted;
    started = dateText(stats.startDate);
    finished = dateText(stats.finishedDate);
  }
  BookRatings::Rating rating;
  BookRatings::load(idText, rating);

  const char* status = "unread";
  if (rating.dropped) {
    status = "abandoned";
  } else if (completed || rating.elsewhere) {
    status = "finished";
  } else if (progress >= 1 || seconds >= 120) {
    status = "reading";
  }

  JsonDocument doc;
  doc["id"] = idText;
  doc["title"] = title;
  if (!author.empty()) doc["author"] = author;
  if (!series.empty()) doc["series"] = series;
  if (seriesNumber > 0) doc["seriesNumber"] = std::lround(seriesNumber * 100) / 100.0;
  if (!genre.empty()) doc["genre"] = genre;
  doc["status"] = status;
  if (progress) doc["progress"] = progress;
  if (seconds) doc["seconds"] = seconds;
  if (!started.empty()) doc["started"] = started;
  if (!finished.empty()) doc["finished"] = finished;
  if (rating.reaction) {
    doc["rating"] = rating.reaction;
    if (!rating.note.empty()) doc["note"] = rating.note;
    if (rating.at) doc["ratedAt"] = rating.at;
  }
  std::string json;
  serializeJson(doc, json);
  const Seen seen{id, fnv32(json)};
  current.push_back(seen);

  const auto it = std::lower_bound(previous.begin(), previous.end(), id,
                                   [](const Seen& s, const uint64_t key) { return s.id < key; });
  if (it != previous.end() && it->id == id && it->hash == seen.hash) return;  // MiniMux already has this
  queued.push_back(std::move(json));
  queuedSeen.push_back(seen);
  ++changed;
}

std::vector<uint64_t> LibrarySync::removedIds() const {
  std::vector<uint64_t> out;
  for (const Seen& p : previous) {
    const bool present =
        std::binary_search(current.begin(), current.end(), p, [](const Seen& a, const Seen& b) { return a.id < b.id; });
    if (!present) out.push_back(p.id);
  }
  return out;
}

bool LibrarySync::hasBatch() const {
  if (queued.size() >= BATCH_BOOKS) return true;
  if (next < total) return false;
  return !queued.empty() || (!partial && removedQueued && !removedSent && !removedIds().empty());
}

std::string LibrarySync::takeBatch() {
  batchCount = std::min(queued.size(), BATCH_BOOKS);
  std::string body = "{\"device\":\"crossmux-t5\",\"books\":[";
  for (size_t i = 0; i < batchCount; ++i) {
    if (i) body += ',';
    body += queued[i];
  }
  body += ']';
  // The last batch says which books left the card.
  if (!partial && next >= total && batchCount == queued.size()) {
    const auto removed = removedIds();
    if (!removed.empty()) {
      body += ",\"removed\":[";
      for (size_t i = 0; i < removed.size() && i < 500; ++i) {
        char id[20];
        snprintf(id, sizeof(id), "%s\"%016llx\"", i ? "," : "", static_cast<unsigned long long>(removed[i]));
        body += id;
      }
      body += ']';
    }
  }
  body += '}';
  return body;
}

void LibrarySync::sent() {
  queued.erase(queued.begin(), queued.begin() + static_cast<std::ptrdiff_t>(batchCount));
  queuedSeen.erase(queuedSeen.begin(), queuedSeen.begin() + static_cast<std::ptrdiff_t>(batchCount));
  if (next >= total && queued.empty()) removedSent = true;
  batchCount = 0;
}

bool LibrarySync::finish() {
  index.close();
  // What MiniMux has now: this walk, minus books still waiting (a failed batch is re-sent next time).
  std::vector<Seen> known = partial ? previous : current;
  if (partial) {
    // Only some books were walked: the ones MiniMux took replace their old entries, the rest stay as they were.
    for (const Seen& c : current) {
      const bool waiting =
          std::any_of(queuedSeen.begin(), queuedSeen.end(), [&](const Seen& q) { return q.id == c.id; });
      if (waiting) continue;
      const auto it = std::find_if(known.begin(), known.end(), [&](const Seen& s) { return s.id == c.id; });
      if (it != known.end()) {
        it->hash = c.hash;
      } else {
        known.push_back(c);
      }
    }
  } else {
    for (const Seen& q : queuedSeen) {
      known.erase(std::remove_if(known.begin(), known.end(), [&](const Seen& s) { return s.id == q.id; }), known.end());
    }
  }
  if (!partial && !removedSent) {
    // books that left the card but were never reported stay "known", so the next sync reports them
    for (const uint64_t id : removedIds()) {
      const auto it = std::find_if(previous.begin(), previous.end(), [&](const Seen& s) { return s.id == id; });
      if (it != previous.end()) known.push_back(*it);
    }
  }
  if (!Storage.exists(BookRatings::DIR_PATH) && !Storage.mkdir(BookRatings::DIR_PATH, true)) return false;
  HalFile file;
  if (!Storage.openFileForWrite("LIB", SENT_PATH, file)) return false;
  const uint32_t header[2] = {SENT_MAGIC, static_cast<uint32_t>(known.size())};
  bool ok = file.write(reinterpret_cast<const uint8_t*>(header), sizeof(header)) == sizeof(header);
  for (const Seen& s : known) {
    ok = ok && file.write(reinterpret_cast<const uint8_t*>(&s), sizeof(s)) == sizeof(s);
  }
  ok = file.close() && ok;
  LOG_INF("LIB", "Library sync done: %u changed, %u books known to MiniMux", changed,
          static_cast<unsigned>(known.size()));
  return ok;
}

namespace {
bool loadSent(std::vector<LibrarySync::Seen>& out) {
  if (!Storage.exists(SENT_PATH)) return false;
  HalFile file;
  if (!Storage.openFileForRead("LIB", SENT_PATH, file)) return false;
  uint32_t header[2] = {};
  bool ok = file.read(header, sizeof(header)) == static_cast<int>(sizeof(header)) && header[0] == SENT_MAGIC &&
            header[1] <= 20000;
  if (ok) {
    out.resize(header[1]);
    const size_t bytes = out.size() * sizeof(LibrarySync::Seen);
    ok = bytes == 0 || file.read(out.data(), bytes) == static_cast<int>(bytes);
  }
  file.close();
  if (!ok) out.clear();  // a damaged file means a full resend, never a wrong "already sent"
  return ok;
}
}  // namespace
}  // namespace minimux
