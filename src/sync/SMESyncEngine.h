#pragma once

#include <Arduino.h>
#include <ArduinoJson.h>
#include "../SMEConfig.h"
#include "../SMETypes.h"

// Holds the latest value of every TP pin the sketch has written and turns them
// into one batched payload. One flush carries one pin or a hundred, each as its
// own type. Storage is a fixed slot array: no runtime allocation.
//
// Default behaviour is faithful — every publish is queued and the latest value
// per pin goes out on each flush. The developer may opt in to smart filtering:
//  - deadband: skip changes smaller than a threshold (0 = only exact changes),
//  - min-interval: cap how often a pin may be sent.
// Both are off by default, set globally or per pin. A periodic staggered resync
// re-sends the full state so the dashboard never drifts even with filtering on.
class SMESyncEngine {
public:
  void begin();

  bool set(uint8_t pin, long value);
  bool set(uint8_t pin, float value);
  bool set(uint8_t pin, const String& value);

  bool hasDirty() const { return _dirtyCount > 0; }

  // Developer policy knobs. Global applies to every pin; per-pin overrides it.
  void setDeadband(float delta)                 { _gHasDeadband = true;  _gDeadband = delta; }
  void setDeadband(uint8_t pin, float delta);
  void setMinInterval(uint32_t ms)              { _gMinInterval = ms; }
  void setMinInterval(uint8_t pin, uint32_t ms);

  // Send pins that are due (changed past deadband AND min-interval elapsed).
  size_t flushDirty(JsonObject& tp, uint32_t now);

  // Staggered full-state resync: emit up to maxEmit pins starting at `idx`,
  // advancing it. The caller runs this across flushes until idx reaches the end.
  size_t flushSlice(JsonObject& tp, size_t& idx, size_t maxEmit, uint32_t now);

  // For persistence.
  bool snapshot(size_t idx, uint8_t& pin, uint8_t& type,
                long& i, float& f, char* s, size_t sCap) const;
  static size_t slotCapacity() { return SME_SYNC_SLOTS; }

private:
  struct Slot {
    uint8_t      pin;
    SMEValueType type;
    bool         used;
    bool         dirty;
    long         i;
    float        f;
    char         s[SME_STR_MAX];

    bool         hasDeadband;
    float        deadband;
    uint32_t     minInterval;

    bool         hasLastSent;
    float        lastSentNum;    // baseline for numeric deadband
    uint32_t     lastSentAt;
  };

  int    find(uint8_t pin) const;
  int    findOrAlloc(uint8_t pin);
  float  effDeadband(const Slot& s) const;   // < 0 means faithful (no deadband)
  uint32_t effMinInterval(const Slot& s) const;
  size_t entryCost(const Slot& s) const;
  bool   emit(JsonObject& tp, Slot& s, size_t& used);
  void   markSent(Slot& s, uint32_t now);

  Slot   _slots[SME_SYNC_SLOTS];
  size_t _dirtyCount = 0;

  bool     _gHasDeadband = false;
  float    _gDeadband    = 0.0f;
  uint32_t _gMinInterval = 0;
};
