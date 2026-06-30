// ===========================================================================
//  Events - persistent event-history timeline (ports site/src/events.php).
//  Stored as a bounded JSON ring buffer in LittleFS so the history survives
//  reboots. Supports filtering by type, matching the original timeline UI.
// ===========================================================================
#pragma once

#include <Arduino.h>
#include <ArduinoJson.h>

// Event types correspond to the notification labels produced by the detector.
//   "sound"               significant sound level (threshold model)
//   "crying"              NN detected crying (label "bad")
//   "babbling"            NN detected babbling (label "good")
//   "crying_and_babbling" both, alternating
//   "crying_or_babbling"  ambiguous between the two
class Events {
 public:
  void begin();
  // Append an event with the current wall-clock time. No-op if a write fails.
  void add(const String& type);
  // Serialise the (optionally filtered) history, newest first, into `out`.
  // filter: "all" | "sound" | "crying" | "babbling" | "mixed".
  void toJson(JsonArray out, const String& filter = "all", int limit = BM_MAX_EVENTS) const;
  // Remove every recorded event.
  void clear();
  uint32_t count() const { return count_; }

 private:
  bool matchesFilter(const String& type, const String& filter) const;
  void persist();

  // In-memory mirror kept small enough for RAM; the file is the source of truth.
  struct Entry { uint32_t id; String type; uint32_t t; };
  Entry buf_[BM_MAX_EVENTS];
  uint16_t head_ = 0;     // index of oldest entry
  uint16_t count_ = 0;    // number of valid entries
  uint32_t nextId_ = 1;
};
