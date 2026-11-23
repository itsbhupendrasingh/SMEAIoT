#pragma once

#include <Arduino.h>
#include "../SMEConfig.h"
#include "../sync/SMESyncEngine.h"

// Keeps the latest value of every pin in flash so a reboot or power cut does not
// lose it. The whole snapshot is written as one small file, at most once every
// SME_STATE_SAVE_INTERVAL and only after something changed, which keeps flash
// wear negligible. The write is atomic (temp file + rename), so a power cut mid
// write never corrupts the good copy.
class SMEStore {
public:
  bool begin();                        // mount the filesystem
  bool load(SMESyncEngine& engine);    // restore the saved values on boot
  void markChanged() { _changed = true; }
  void maybeSave(SMESyncEngine& engine);   // debounced, only when changed

private:
  bool saveNow(SMESyncEngine& engine);

  bool          _mounted = false;
  bool          _changed = false;
  unsigned long _lastSave = 0;
};
