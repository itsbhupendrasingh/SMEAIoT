#include "SMEStore.h"

// Built whenever the board core has LittleFS (as before). An older ESP32 core
// without it (1.0.x, e.g. the NuttyFi32 board package) skips the flash store, so
// the SDK still compiles there; state saving (SME_STATE_PERSIST 1) needs LittleFS.
#if defined(ESP32)
  #if defined(__has_include)
    #if __has_include(<esp_arduino_version.h>)   // in the core itself (2.x and newer)
      #include <esp_arduino_version.h>
    #endif
  #endif
  #if defined(ESP_ARDUINO_VERSION_MAJOR) && ESP_ARDUINO_VERSION_MAJOR >= 2
    #define SME_STORE_HAS_FS 1                    // ESP32 core 2.x / 3.x: LittleFS built in
  #endif
#elif defined(ARDUINO_ARCH_MBED)
  // Nano RP2040 Connect (Mbed core): no LittleFS here, so no flash store.
  #if SME_STATE_PERSIST
    #error "SME_STATE_PERSIST 1 needs LittleFS, which the Arduino Nano RP2040 Connect (Mbed core) does not have. Leave it at 0."
  #endif
#else
  // NuttyFi 2.0 (ESP8266), the Pico W family (LittleFS in the core: pick a Flash Size
  // with an FS in Tools to use it) and the host tests.
  #define SME_STORE_HAS_FS 1
#endif
#if SME_STATE_PERSIST || defined(SME_STORE_HAS_FS)

#include "../internal/SMELog.h"
#include "../SMETypes.h"
#include <LittleFS.h>
#include <string.h>

static const uint8_t MAGIC[4] = {'S', 'M', 'E', '1'};
static const size_t  REC      = 6 + SME_STR_MAX;        // pin + type + 4-byte value + string
static const char*   FINAL    = SME_STATE_FILE;
static const char*   TMP      = SME_STATE_FILE ".tmp";

static uint16_t crc16(uint16_t crc, const uint8_t* d, size_t n) {
  for (size_t k = 0; k < n; k++) {
    crc ^= (uint16_t)d[k] << 8;
    for (int b = 0; b < 8; b++) crc = (crc & 0x8000) ? (uint16_t)((crc << 1) ^ 0x1021) : (uint16_t)(crc << 1);
  }
  return crc;
}

bool SMEStore::begin() {
  _mounted = LittleFS.begin();
  if (!_mounted && LittleFS.format()) _mounted = LittleFS.begin();
  SME_TAG(_mounted ? F("flash ready") : F("flash mount failed"));
  return _mounted;
}

bool SMEStore::load(SMESyncEngine& engine) {
  if (!_mounted || !LittleFS.exists(FINAL)) return false;

  // Pass 1: check header + CRC before trusting anything.
  File f = LittleFS.open(FINAL, "r");
  if (!f) return false;

  uint8_t hdr[8];
  if (f.read(hdr, 8) != 8 || memcmp(hdr, MAGIC, 4) != 0) { f.close(); return false; }

  uint16_t count = (uint16_t)hdr[4] | ((uint16_t)hdr[5] << 8);
  uint16_t want  = (uint16_t)hdr[6] | ((uint16_t)hdr[7] << 8);

  uint16_t crc = 0xFFFF;
  uint8_t  rec[REC];
  bool     ok = true;
  for (uint16_t n = 0; n < count; n++) {
    if (f.read(rec, REC) != (int)REC) { ok = false; break; }
    crc = crc16(crc, rec, REC);
  }
  f.close();
  if (!ok || crc != want) { SME_TAG(F("saved state corrupt — ignored")); return false; }

  // Pass 2 — apply. engine.set() marks each pin dirty, so the restored values
  // resync to the cloud on the next connect.
  f = LittleFS.open(FINAL, "r");
  if (!f) return false;
  f.read(hdr, 8);
  for (uint16_t n = 0; n < count; n++) {
    if (f.read(rec, REC) != (int)REC) break;
    uint8_t pin = rec[0], type = rec[1];
    if (type == SME_VAL_FLOAT) {
      float v; memcpy(&v, rec + 2, 4); engine.set(pin, v);
    } else if (type == SME_VAL_STRING) {
      char s[SME_STR_MAX]; strncpy(s, (char*)rec + 6, SME_STR_MAX - 1); s[SME_STR_MAX - 1] = '\0';
      engine.set(pin, String(s));
    } else {
      int32_t v; memcpy(&v, rec + 2, 4); engine.set(pin, (long)v);
    }
  }
  f.close();
  SME_LOGF("[SME] restored %u pins from flash\n", count);
  return true;
}

void SMEStore::maybeSave(SMESyncEngine& engine) {
  if (!_mounted || !_changed) return;

  unsigned long now = millis();
  if (now - _lastSave < SME_STATE_SAVE_INTERVAL) return;

  _lastSave = now;                 // claim the window even on failure, so we don't hammer flash
  if (saveNow(engine)) _changed = false;
}

bool SMEStore::saveNow(SMESyncEngine& engine) {
  File f = LittleFS.open(TMP, "w");
  if (!f) return false;

  uint8_t hdr[8] = {MAGIC[0], MAGIC[1], MAGIC[2], MAGIC[3], 0, 0, 0, 0};
  f.write(hdr, 8);                 // placeholder, rewritten with count + crc below

  uint16_t crc = 0xFFFF, count = 0;
  uint8_t  rec[REC];
  uint8_t  pin, type; long i; float fl; char s[SME_STR_MAX];

  for (size_t idx = 0; idx < SMESyncEngine::slotCapacity(); idx++) {
    if (!engine.snapshot(idx, pin, type, i, fl, s, sizeof(s))) continue;

    memset(rec, 0, REC);
    rec[0] = pin;
    rec[1] = type;
    if (type == SME_VAL_FLOAT) { memcpy(rec + 2, &fl, 4); }
    else                       { int32_t v = (int32_t)i; memcpy(rec + 2, &v, 4); }
    if (type == SME_VAL_STRING) { strncpy((char*)rec + 6, s, SME_STR_MAX - 1); }

    f.write(rec, REC);
    crc = crc16(crc, rec, REC);
    count++;
  }

  f.seek(0);
  f.write(MAGIC, 4);
  uint8_t tail[4] = { (uint8_t)(count & 0xFF), (uint8_t)(count >> 8),
                      (uint8_t)(crc & 0xFF),   (uint8_t)(crc >> 8) };
  f.write(tail, 4);
  f.close();

  // Atomic swap: the good file is replaced only once the new one is complete.
  if (!LittleFS.rename(TMP, FINAL)) {
    LittleFS.remove(FINAL);
    if (!LittleFS.rename(TMP, FINAL)) return false;
  }
  return true;
}

#endif  // SME_STATE_PERSIST || SME_STORE_HAS_FS
