#include "bm_config.h"
#include "Events.h"
#include <LittleFS.h>
#include <time.h>

void Events::begin() {
  count_ = head_ = 0;
  nextId_ = 1;
  File f = LittleFS.open(BM_EVENTS_FILE, "r");
  if (!f) return;
  JsonDocument doc;
  DeserializationError err = deserializeJson(doc, f);
  f.close();
  if (err) return;
  for (JsonObjectConst e : doc.as<JsonArrayConst>()) {
    if (count_ >= BM_MAX_EVENTS) break;
    uint16_t idx = (head_ + count_) % BM_MAX_EVENTS;
    buf_[idx].id = e["id"].as<uint32_t>();
    buf_[idx].type = e["type"].as<String>();
    buf_[idx].t = e["t"].as<uint32_t>();
    if (buf_[idx].id >= nextId_) nextId_ = buf_[idx].id + 1;
    count_++;
  }
}

void Events::add(const String& type) {
  uint32_t now = (uint32_t)time(nullptr);
  uint16_t idx;
  if (count_ < BM_MAX_EVENTS) {
    idx = (head_ + count_) % BM_MAX_EVENTS;
    count_++;
  } else {
    idx = head_;                       // overwrite oldest (ring buffer)
    head_ = (head_ + 1) % BM_MAX_EVENTS;
  }
  buf_[idx].id = nextId_++;
  buf_[idx].type = type;
  buf_[idx].t = now;
  persist();
}

bool Events::matchesFilter(const String& type, const String& filter) const {
  if (filter == "all") return true;
  if (filter == "mixed")
    return type == "crying_and_babbling" || type == "crying_or_babbling";
  return type == filter;
}

void Events::toJson(JsonArray out, const String& filter, int limit) const {
  int added = 0;
  // Walk newest -> oldest.
  for (int i = count_ - 1; i >= 0 && added < limit; --i) {
    uint16_t idx = (head_ + i) % BM_MAX_EVENTS;
    if (!matchesFilter(buf_[idx].type, filter)) continue;
    JsonObject e = out.add<JsonObject>();
    e["id"] = buf_[idx].id;
    e["type"] = buf_[idx].type;
    e["t"] = buf_[idx].t;
    added++;
  }
}

void Events::clear() {
  count_ = head_ = 0;
  LittleFS.remove(BM_EVENTS_FILE);
}

void Events::persist() {
  JsonDocument doc;
  JsonArray arr = doc.to<JsonArray>();
  for (uint16_t i = 0; i < count_; ++i) {
    uint16_t idx = (head_ + i) % BM_MAX_EVENTS;
    JsonObject e = arr.add<JsonObject>();
    e["id"] = buf_[idx].id;
    e["type"] = buf_[idx].type;
    e["t"] = buf_[idx].t;
  }
  File f = LittleFS.open(BM_EVENTS_FILE, "w");
  if (!f) return;
  serializeJson(doc, f);
  f.close();
}
