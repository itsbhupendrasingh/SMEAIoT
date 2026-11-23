// Tests of the SDK's parts on their own: the value type, the rate limiter, the
// batched sync and the flash store. They describe what SDK 0.0.1 does today.

#include "sme_test.h"
#include "../src/SMEAIoT.h"
#include "../src/storage/SMEStore.h"   // the store stays testable with SME_STATE_PERSIST 0
#include "fakes/LittleFS.h"

#include <string>

// ---- helpers ------------------------------------------------------------------

// What one flushDirty() / flushSlice() puts in the batch, as JSON text.
static std::string flushDirtyJson(SMESyncEngine& e, uint32_t now, size_t* written = nullptr) {
  JsonDocument doc;
  JsonObject tp = doc["tpPins"].to<JsonObject>();
  size_t n = e.flushDirty(tp, now);
  if (written) *written = n;
  std::string out;
  serializeJson(doc, out);
  return out;
}

static std::string flushSliceJson(SMESyncEngine& e, size_t& idx, size_t max, uint32_t now) {
  JsonDocument doc;
  JsonObject tp = doc["tpPins"].to<JsonObject>();
  e.flushSlice(tp, idx, max, now);
  std::string out;
  serializeJson(doc, out);
  return out;
}

// ---- SMEData --------------------------------------------------------------------

TEST("SMEData reads the dashboard value as int, float, bool and text") {
  SMEData d(String("42"));
  CHECK_EQ(d.toInt(), 42);
  CHECK(d.toFloat() == 42.0f);
  CHECK(d.toBool());
  CHECK(d.toString() == "42");
  CHECK(!d.isEmpty());

  CHECK(SMEData(String("1")).toBool());
  CHECK(SMEData(String("true")).toBool());
  CHECK(SMEData(String("0.5")).toBool());
  CHECK(!SMEData(String("0")).toBool());
  CHECK(!SMEData(String("false")).toBool());
  CHECK(!SMEData(String("")).toBool());
  CHECK(SMEData().isEmpty());
  CHECK(SMEData(String("23.75")).toFloat() == 23.75f);
}

// ---- rate limiter ---------------------------------------------------------------

TEST("rate limiter: a burst of 8, then 5 a second") {
  fake::now_ms = 1000;
  SMERateLimiter r;
  r.begin();
  int got = 0;
  for (int i = 0; i < 20; i++) got += r.take() ? 1 : 0;
  CHECK_EQ(got, 8);

  fake::now_ms += 1000;
  got = 0;
  for (int i = 0; i < 20; i++) got += r.take() ? 1 : 0;
  CHECK_EQ(got, 5);

  fake::now_ms += 100;   // less than one token's worth (200 ms)
  CHECK(!r.take());
  fake::now_ms += 100;
  CHECK(r.take());
}

TEST("rate limiter: never holds more than the burst, and survives millis() rollover") {
  fake::now_ms = 0xFFFFFF00UL;
  SMERateLimiter r;
  r.begin(3, 2);
  for (int i = 0; i < 3; i++) CHECK(r.take());
  CHECK(!r.take());
  fake::now_ms = 0x00001000UL;   // wrapped around
  int got = 0;
  for (int i = 0; i < 10; i++) got += r.take() ? 1 : 0;
  CHECK_EQ(got, 3);
}

// ---- sync engine -------------------------------------------------------------------

TEST("sync: values of every type leave together in one batch") {
  SMESyncEngine e;
  e.begin();
  CHECK(!e.hasDirty());
  e.set(2, 512L);
  e.set(3, 23.5f);
  e.set(5, String("running"));
  CHECK(e.hasDirty());
  size_t n = 0;
  CHECK_EQ(flushDirtyJson(e, 100, &n), std::string("{\"tpPins\":{\"2\":512,\"3\":23.5,\"5\":\"running\"}}"));
  CHECK_EQ(n, (size_t)3);
  CHECK(!e.hasDirty());
}

TEST("sync: only the latest value per pin goes out, and only changed pins") {
  SMESyncEngine e;
  e.begin();
  e.set(1, 10L);
  e.set(1, 11L);
  e.set(1, 12L);
  e.set(2, 7L);
  CHECK_EQ(flushDirtyJson(e, 0), std::string("{\"tpPins\":{\"1\":12,\"2\":7}}"));
  e.set(2, 8L);
  CHECK_EQ(flushDirtyJson(e, 10), std::string("{\"tpPins\":{\"2\":8}}"));
  size_t n = 99;
  flushDirtyJson(e, 20, &n);
  CHECK_EQ(n, (size_t)0);
}

TEST("sync: by default every publish is sent, even the same value") {
  SMESyncEngine e;
  e.begin();
  e.set(1, 5L);
  flushDirtyJson(e, 0);
  e.set(1, 5L);
  CHECK(e.hasDirty());
}

TEST("sync: a deadband skips small changes (global and per pin)") {
  SMESyncEngine e;
  e.begin();
  e.setDeadband(2, 5.0f);
  e.set(2, 100L);
  flushDirtyJson(e, 0);
  e.set(2, 103L);
  CHECK(!e.hasDirty());          // within 5 of what was sent
  e.set(2, 106L);
  CHECK(e.hasDirty());           // 6 away: sent
  flushDirtyJson(e, 1);

  e.setDeadband(0.5f);           // every pin now
  e.set(9, 1.0f);
  flushDirtyJson(e, 2);
  e.set(9, 1.2f);
  CHECK(!e.hasDirty());
  e.set(9, 1.6f);
  CHECK(e.hasDirty());
}

TEST("sync: with a deadband, text is sent only when it changes") {
  SMESyncEngine e;
  e.begin();
  e.setDeadband(0.0f);
  e.set(4, String("idle"));
  flushDirtyJson(e, 0);
  e.set(4, String("idle"));
  CHECK(!e.hasDirty());
  e.set(4, String("busy"));
  CHECK(e.hasDirty());
}

TEST("sync: a minimum interval holds a pin back but keeps its latest value") {
  SMESyncEngine e;
  e.begin();
  e.setMinInterval(3, 1000);
  e.set(3, 1L);
  CHECK_EQ(flushDirtyJson(e, 5000), std::string("{\"tpPins\":{\"3\":1}}"));
  e.set(3, 2L);
  e.set(3, 3L);
  size_t n = 9;
  flushDirtyJson(e, 5500, &n);
  CHECK_EQ(n, (size_t)0);        // too soon
  CHECK(e.hasDirty());
  CHECK_EQ(flushDirtyJson(e, 6000), std::string("{\"tpPins\":{\"3\":3}}"));
}

TEST("sync: pins that do not fit one batch wait for the next") {
  SMESyncEngine e;
  e.begin();
  std::string longText(SME_STR_MAX - 1, 'x');
  for (uint8_t p = 0; p < 40; p++) e.set(p, String(longText.c_str()));
  size_t first = 0, second = 0;
  flushDirtyJson(e, 0, &first);
  CHECK(first > 0);
  CHECK(first < 40);
  CHECK(e.hasDirty());
  flushDirtyJson(e, 1, &second);
  CHECK(second > 0);
}

TEST("sync: pins 0..127 only; at most SME_SYNC_SLOTS pins at once") {
  SMESyncEngine e;
  e.begin();
  CHECK(!e.set(128, 1L));
  CHECK(!e.set(200, 1L));
  for (int p = 0; p < SME_SYNC_SLOTS; p++) CHECK(e.set((uint8_t)p, (long)p));
  CHECK(!e.set((uint8_t)SME_SYNC_SLOTS, 1L));   // no slot left
  CHECK(e.set(0, 99L));                         // a known pin still updates
}

TEST("sync: text longer than SME_STR_MAX - 1 is clipped") {
  SMESyncEngine e;
  e.begin();
  std::string big(200, 'a');
  e.set(1, String(big.c_str()));
  std::string want = "{\"tpPins\":{\"1\":\"" + std::string(SME_STR_MAX - 1, 'a') + "\"}}";
  CHECK_EQ(flushDirtyJson(e, 0), want);
}

TEST("sync: a full resync goes out in slices of at most the batch size") {
  SMESyncEngine e;
  e.begin();
  for (int p = 0; p < 25; p++) e.set((uint8_t)p, (long)p);
  flushDirtyJson(e, 0);          // all sent once
  const size_t batch = 10;
  size_t idx = 0;
  int slices = 0, pins = 0;
  while (idx < SMESyncEngine::slotCapacity()) {
    JsonDocument doc;
    JsonObject tp = doc["tpPins"].to<JsonObject>();
    pins += (int)e.flushSlice(tp, idx, batch, 10);
    slices++;
    CHECK(tp.size() <= batch);
  }
  CHECK_EQ(pins, 25);
  CHECK(slices >= 3);
}

TEST("sync: with the default SME_RESYNC_BATCH a normal device's snapshot is ONE message") {
  SMESyncEngine e;
  e.begin();
  for (int p = 0; p < 25; p++) e.set((uint8_t)p, (long)p);
  size_t idx = 0;
  JsonDocument doc;
  JsonObject tp = doc["tpPins"].to<JsonObject>();
  CHECK_EQ(e.flushSlice(tp, idx, SME_RESYNC_BATCH, 10), (size_t)25);
}

TEST("sync: a resync also clears pins that were waiting") {
  SMESyncEngine e;
  e.begin();
  e.set(1, 1L);
  size_t idx = 0;
  CHECK_EQ(flushSliceJson(e, idx, 10, 0), std::string("{\"tpPins\":{\"1\":1}}"));
  CHECK(!e.hasDirty());
}

// ---- flash store ---------------------------------------------------------------------

TEST("store: the latest values survive a reboot (int, float, text)") {
  SMESyncEngine e;
  e.begin();
  e.set(1, 42L);
  e.set(2, 3.25f);
  e.set(7, String("hello"));
  {
    SMEStore s;
    CHECK(s.begin());
    s.markChanged();
    fake::now_ms = SME_STATE_SAVE_INTERVAL;   // the first save is allowed after one interval
    s.maybeSave(e);
  }
  CHECK(fake::files.count(SME_STATE_FILE) == 1);
  CHECK(fake::files.count(SME_STATE_FILE ".tmp") == 0);

  SMESyncEngine back;
  back.begin();
  SMEStore s2;
  CHECK(s2.begin());
  CHECK(s2.load(back));
  CHECK(back.hasDirty());                     // restored values go out on connect
  CHECK_EQ(flushDirtyJson(back, 0), std::string("{\"tpPins\":{\"1\":42,\"2\":3.25,\"7\":\"hello\"}}"));
}

TEST("store: saves at most once per SME_STATE_SAVE_INTERVAL, and only after a change") {
  SMESyncEngine e;
  e.begin();
  e.set(1, 1L);
  SMEStore s;
  s.begin();
  fake::now_ms = SME_STATE_SAVE_INTERVAL;
  s.maybeSave(e);
  CHECK_EQ(fake::write_opens, 0);             // nothing marked as changed
  s.markChanged();
  s.maybeSave(e);
  CHECK_EQ(fake::write_opens, 1);
  s.markChanged();
  fake::now_ms += 1000;
  s.maybeSave(e);
  CHECK_EQ(fake::write_opens, 1);             // too soon
  fake::now_ms += SME_STATE_SAVE_INTERVAL;
  s.maybeSave(e);
  CHECK_EQ(fake::write_opens, 2);
}

TEST("store: a damaged file is ignored, not loaded") {
  SMESyncEngine e;
  e.begin();
  e.set(1, 42L);
  SMEStore s;
  s.begin();
  s.markChanged();
  fake::now_ms = SME_STATE_SAVE_INTERVAL;
  s.maybeSave(e);
  fake::files[SME_STATE_FILE][10] ^= 0xFF;   // flip a byte in the first record

  SMESyncEngine back;
  back.begin();
  SMEStore s2;
  s2.begin();
  CHECK(!s2.load(back));
  CHECK(!back.hasDirty());
}

TEST("store: no saved file means nothing to load") {
  SMESyncEngine e;
  e.begin();
  SMEStore s;
  s.begin();
  CHECK(!s.load(e));
  CHECK(!e.hasDirty());
}

int main() { return sme_run_all("units"); }
