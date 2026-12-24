#include "BookRatings.h"

#include <ArduinoJson.h>
#include <HalStorage.h>
#include <Logging.h>

#include <algorithm>
#include <cctype>
#include <cstdlib>

namespace BookRatings {
namespace {
constexpr size_t FILE_CAP = 256 * 1024;

std::string fold(const std::string& s) {
  std::string out;
  out.reserve(s.size());
  bool space = false;
  for (const char c : s) {
    const auto u = static_cast<unsigned char>(c);
    if (u < 0x80 && std::ispunct(u)) continue;
    if (std::isspace(u)) {
      space = !out.empty();
      continue;
    }
    if (space) out.push_back(' ');
    space = false;
    out.push_back(static_cast<char>(u < 0x80 ? std::tolower(u) : u));
  }
  return out;
}

bool readAll(JsonDocument& doc) {
  std::string raw;
  if (!Storage.exists(PATH) || !Storage.readFileToString("RATE", PATH, FILE_CAP, raw)) return false;
  return deserializeJson(doc, raw) == DeserializationError::Ok && doc.is<JsonObject>();
}
}  // namespace

std::string bookId(const std::string& title) {
  const std::string key = fold(title);
  uint64_t h = 14695981039346656037ull;  // FNV-1a 64
  for (const char c : key) h = (h ^ static_cast<uint8_t>(c)) * 1099511628211ull;
  char out[17];
  snprintf(out, sizeof(out), "%016llx", static_cast<unsigned long long>(h));
  return out;
}

bool load(const std::string& id, Rating& out) {
  JsonDocument doc;
  if (!readAll(doc)) return false;
  const JsonObjectConst entry = doc[id];
  if (entry.isNull()) return false;
  out.reaction = entry["r"] | 0;
  out.dropped = entry["d"] | false;
  out.note = entry["n"] | "";
  out.at = entry["at"] | 0u;
  out.asked = entry["asked"] | false;
  out.elsewhere = entry["e"] | false;
  return true;
}

bool save(const std::string& id, const Rating& rating) {
  JsonDocument doc;
  if (!readAll(doc)) doc.to<JsonObject>();
  JsonObject entry = doc[id].to<JsonObject>();
  if (rating.reaction != None) entry["r"] = rating.reaction;
  if (rating.dropped) entry["d"] = true;
  if (!rating.note.empty()) entry["n"] = rating.note;
  if (rating.at) entry["at"] = rating.at;
  if (rating.asked) entry["asked"] = true;
  if (rating.elsewhere) entry["e"] = true;
  std::string out;
  serializeJson(doc, out);
  if (!Storage.exists(DIR_PATH) && !Storage.mkdir(DIR_PATH, true)) {
    LOG_ERR("RATE", "Cannot create %s", DIR_PATH);
    return false;
  }
  HalFile file;
  if (!Storage.openFileForWrite("RATE", PATH, file)) return false;
  const size_t written = file.write(out.data(), out.size());
  return file.close() && written == out.size();
}

std::vector<Mark> loadMarks() {
  std::vector<Mark> out;
  JsonDocument doc;
  if (!readAll(doc)) return out;
  for (const JsonPairConst entry : doc.as<JsonObjectConst>()) {
    const uint8_t reaction = entry.value()["r"] | 0;
    const bool dropped = entry.value()["d"] | false;
    if (!reaction && !dropped) continue;  // only asked, never answered
    out.push_back({strtoull(entry.key().c_str(), nullptr, 16), dropped ? DROPPED_MARK : reaction});
  }
  std::sort(out.begin(), out.end(), [](const Mark& a, const Mark& b) { return a.id < b.id; });
  return out;
}

bool readElsewhere(const std::string& title) {
  Rating rating;
  return load(bookId(title), rating) && rating.elsewhere;
}

bool setReadElsewhere(const std::string& title, const bool elsewhere) {
  const std::string id = bookId(title);
  Rating rating;
  load(id, rating);
  rating.elsewhere = elsewhere;
  return save(id, rating);
}

uint8_t markFor(const std::vector<Mark>& marks, const std::string& title) {
  if (marks.empty()) return 0;
  const uint64_t id = strtoull(bookId(title).c_str(), nullptr, 16);
  const auto it =
      std::lower_bound(marks.begin(), marks.end(), id, [](const Mark& m, const uint64_t key) { return m.id < key; });
  return it != marks.end() && it->id == id ? it->mark : 0;
}
}  // namespace BookRatings
