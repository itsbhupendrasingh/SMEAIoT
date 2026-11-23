#include "SMESyncEngine.h"
#include <math.h>

void SMESyncEngine::begin() {
  for (size_t i = 0; i < SME_SYNC_SLOTS; i++) {
    Slot& s = _slots[i];
    s.used = false; s.dirty = false; s.type = SME_VAL_NONE;
    s.hasDeadband = false; s.deadband = 0.0f; s.minInterval = 0;
    s.hasLastSent = false; s.lastSentNum = 0.0f; s.lastSentAt = 0;
  }
  _dirtyCount = 0;
}

int SMESyncEngine::find(uint8_t pin) const {
  for (size_t i = 0; i < SME_SYNC_SLOTS; i++)
    if (_slots[i].used && _slots[i].pin == pin) return (int)i;
  return -1;
}

int SMESyncEngine::findOrAlloc(uint8_t pin) {
  int at = find(pin);
  if (at >= 0) return at;
  for (size_t i = 0; i < SME_SYNC_SLOTS; i++) {
    if (!_slots[i].used) {
      Slot& s = _slots[i];
      s.used = true; s.pin = pin; s.dirty = false; s.type = SME_VAL_NONE;
      s.hasDeadband = false; s.deadband = 0.0f; s.minInterval = 0;
      s.hasLastSent = false; s.lastSentNum = 0.0f; s.lastSentAt = 0;
      return (int)i;
    }
  }
  return -1;
}

float SMESyncEngine::effDeadband(const Slot& s) const {
  if (s.hasDeadband) return s.deadband;
  if (_gHasDeadband) return _gDeadband;
  return -1.0f;                      // faithful: no deadband
}

uint32_t SMESyncEngine::effMinInterval(const Slot& s) const {
  return s.minInterval > 0 ? s.minInterval : _gMinInterval;
}

void SMESyncEngine::setDeadband(uint8_t pin, float delta) {
  int at = findOrAlloc(pin);
  if (at < 0) return;
  _slots[at].hasDeadband = true;
  _slots[at].deadband    = delta;
}

void SMESyncEngine::setMinInterval(uint8_t pin, uint32_t ms) {
  int at = findOrAlloc(pin);
  if (at < 0) return;
  _slots[at].minInterval = ms;
}

static void markDirty(bool& dirty, size_t& count) {
  if (!dirty) { dirty = true; count++; }
}

bool SMESyncEngine::set(uint8_t pin, long value) {
  if (pin >= SME_MAX_PINS) return false;
  int at = findOrAlloc(pin);
  if (at < 0) return false;
  Slot& s = _slots[at];

  s.type = SME_VAL_INT;
  s.i    = value;

  float d = effDeadband(s);
  bool dirty = (d < 0) || !s.hasLastSent || (fabsf((float)value - s.lastSentNum) >= d);
  if (dirty) markDirty(s.dirty, _dirtyCount);
  return true;
}

bool SMESyncEngine::set(uint8_t pin, float value) {
  if (pin >= SME_MAX_PINS) return false;
  int at = findOrAlloc(pin);
  if (at < 0) return false;
  Slot& s = _slots[at];

  s.type = SME_VAL_FLOAT;
  s.f    = value;

  float d = effDeadband(s);
  bool dirty = (d < 0) || !s.hasLastSent || (fabsf(value - s.lastSentNum) >= d);
  if (dirty) markDirty(s.dirty, _dirtyCount);
  return true;
}

bool SMESyncEngine::set(uint8_t pin, const String& value) {
  if (pin >= SME_MAX_PINS) return false;
  int at = findOrAlloc(pin);
  if (at < 0) return false;
  Slot& s = _slots[at];

  // Compare against the current (last) string before overwriting it.
  bool changed = (!s.hasLastSent) || (s.type != SME_VAL_STRING) ||
                 (strncmp(s.s, value.c_str(), SME_STR_MAX) != 0);

  s.type = SME_VAL_STRING;
  strncpy(s.s, value.c_str(), SME_STR_MAX - 1);
  s.s[SME_STR_MAX - 1] = '\0';

  // For text, "deadband enabled" just means send-on-change.
  bool changeOnly = s.hasDeadband || _gHasDeadband;
  if (!changeOnly || changed) markDirty(s.dirty, _dirtyCount);
  return true;
}

void SMESyncEngine::markSent(Slot& s, uint32_t now) {
  s.hasLastSent = true;
  s.lastSentAt  = now;
  if (s.type == SME_VAL_INT)        s.lastSentNum = (float)s.i;
  else if (s.type == SME_VAL_FLOAT) s.lastSentNum = s.f;
}

size_t SMESyncEngine::entryCost(const Slot& s) const {
  size_t key = 6;
  switch (s.type) {
    case SME_VAL_STRING: return key + strlen(s.s) * 2 + 2;
    case SME_VAL_FLOAT:  return key + 16;
    default:             return key + 12;
  }
}

bool SMESyncEngine::emit(JsonObject& tp, Slot& s, size_t& used) {
  size_t cost = entryCost(s);
  if (used + cost > SME_JSON_CAPACITY - 16) return false;

  char key[4];
  snprintf(key, sizeof(key), "%u", s.pin);

  switch (s.type) {
    case SME_VAL_INT:    tp[key] = s.i; break;
    case SME_VAL_FLOAT:  tp[key] = s.f; break;
    case SME_VAL_STRING: tp[key] = s.s; break;
    default: return true;
  }
  used += cost;
  return true;
}

size_t SMESyncEngine::flushDirty(JsonObject& tp, uint32_t now) {
  size_t used = 14, written = 0;
  for (size_t i = 0; i < SME_SYNC_SLOTS; i++) {
    Slot& s = _slots[i];
    if (!s.used || !s.dirty) continue;

    uint32_t mi = effMinInterval(s);
    if (mi > 0 && s.hasLastSent && (now - s.lastSentAt) < mi) continue;   // throttle, stay dirty

    if (!emit(tp, s, used)) break;   // out of budget, rest stays dirty

    s.dirty = false;
    if (_dirtyCount > 0) _dirtyCount--;
    markSent(s, now);
    written++;
  }
  return written;
}

size_t SMESyncEngine::flushSlice(JsonObject& tp, size_t& idx, size_t maxEmit, uint32_t now) {
  size_t used = 14, emitted = 0;
  while (idx < SME_SYNC_SLOTS && emitted < maxEmit) {
    Slot& s = _slots[idx];
    if (s.used && s.type != SME_VAL_NONE) {
      if (!emit(tp, s, used)) break;   // budget hit — retry this slot next flush (idx not advanced)
      if (s.dirty) { s.dirty = false; if (_dirtyCount > 0) _dirtyCount--; }
      markSent(s, now);
      emitted++;
    }
    idx++;
  }
  return emitted;
}

bool SMESyncEngine::snapshot(size_t idx, uint8_t& pin, uint8_t& type,
                             long& i, float& f, char* s, size_t sCap) const {
  if (idx >= SME_SYNC_SLOTS) return false;
  const Slot& sl = _slots[idx];
  if (!sl.used || sl.type == SME_VAL_NONE) return false;

  pin  = sl.pin;
  type = (uint8_t)sl.type;
  i    = sl.i;
  f    = sl.f;
  if (s && sCap > 0) {
    if (sl.type == SME_VAL_STRING) { strncpy(s, sl.s, sCap - 1); s[sCap - 1] = '\0'; }
    else                           { s[0] = '\0'; }
  }
  return true;
}
