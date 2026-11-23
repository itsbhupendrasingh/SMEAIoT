// SMEClock: run your own functions on a timer, so loop() needs no millis()
// code. clock.every(1000, sendData) runs sendData every second; clock.run()
// in loop() does the work. Written before SMEClock itself (step 1 of the
// SME clock work); SDK 0.0.1 does not have it.

#include "test_support.h"

static int a = 0, b = 0, c = 0;
static void countA() { a++; }
static void countB() { b++; }
static void countC() { c++; }
static void reset_counts() { a = b = c = 0; }

// Calls timer.run() every [step] ms for [ms] ms.
static void tick(SMEClock& timer, unsigned long ms, unsigned long step = 1) {
  for (unsigned long t = 0; t < ms; t += step) {
    fake::now_ms += step;
    timer.run();
  }
}

TEST("clock: every(1000, f) runs f once a second, not at the start") {
  reset_counts();
  fake::now_ms = 5000;
  SMEClock timer;
  timer.every(1000, countA);
  timer.run();
  CHECK_EQ(a, 0);
  tick(timer, 999);
  CHECK_EQ(a, 0);
  tick(timer, 1);
  CHECK_EQ(a, 1);
  tick(timer, 9000);
  CHECK_EQ(a, 10);
}

TEST("clock: several timers, each at its own pace") {
  reset_counts();
  SMEClock timer;
  timer.every(100, countA);
  timer.every(250, countB);
  timer.every(1000, countC);
  tick(timer, 1000);
  CHECK_EQ(a, 10);
  CHECK_EQ(b, 4);
  CHECK_EQ(c, 1);
}

TEST("clock: keeps its pace when run() is called late (no drift)") {
  reset_counts();
  SMEClock timer;
  timer.every(1000, countA);
  tick(timer, 10000, 7);   // run() only every 7 ms
  CHECK(a >= 9);
  CHECK(a <= 10);
}

TEST("clock: after a long block it runs once, not a burst to catch up") {
  reset_counts();
  SMEClock timer;
  timer.every(1000, countA);
  fake::now_ms += 10500;   // loop() was stuck for 10.5 s
  timer.run();
  CHECK_EQ(a, 1);
  timer.run();
  CHECK_EQ(a, 1);
  tick(timer, 1000);
  CHECK_EQ(a, 2);
}

TEST("clock: once(ms, f) runs f a single time") {
  reset_counts();
  SMEClock timer;
  timer.once(500, countA);
  tick(timer, 499);
  CHECK_EQ(a, 0);
  tick(timer, 1);
  CHECK_EQ(a, 1);
  tick(timer, 5000);
  CHECK_EQ(a, 1);
}

TEST("clock: stop(id) stops a timer; the others go on") {
  reset_counts();
  SMEClock timer;
  int ida = timer.every(100, countA);
  timer.every(100, countB);
  CHECK(ida >= 0);
  tick(timer, 300);
  CHECK_EQ(a, 3);
  timer.stop(ida);
  tick(timer, 300);
  CHECK_EQ(a, 3);
  CHECK_EQ(b, 6);
  timer.stop(ida);    // stopping twice is fine
  timer.stop(-1);     // so is a bad id
  timer.stop(999);
}

TEST("clock: a stopped slot is used again") {
  reset_counts();
  SMEClock timer;
  int ids[SME_CLOCK_MAX];
  for (int i = 0; i < SME_CLOCK_MAX; i++) ids[i] = timer.every(100, countA);
  CHECK_EQ(timer.every(100, countB), -1);   // full
  timer.stop(ids[3]);
  CHECK(timer.every(100, countB) >= 0);
  tick(timer, 100);
  CHECK_EQ(b, 1);
}

TEST("clock: bad input is refused") {
  SMEClock timer;
  CHECK_EQ(timer.every(1000, nullptr), -1);
  CHECK_EQ(timer.once(1000, nullptr), -1);
  CHECK_EQ(timer.every(0, countA), -1);     // every 0 ms would block loop()
}

TEST("clock: works across the millis() rollover (after 49.7 days)") {
  reset_counts();
  fake::now_ms = 0xFFFFFFFFUL - 1500;
  SMEClock timer;
  timer.every(1000, countA);
  tick(timer, 5000);
  CHECK_EQ(a, 5);
}

TEST("clock: a timer may stop itself or start another from inside") {
  reset_counts();
  static SMEClock* t = nullptr;
  static int self = -1;
  SMEClock timer;
  t = &timer;
  self = timer.every(100, [] {
    a++;
    if (a == 2) {
      t->stop(self);
      t->every(100, countB);
    }
  });
  tick(timer, 1000);
  CHECK_EQ(a, 2);
  CHECK(b >= 7);
}

TEST("clock: with SME, values go out on the timer and loop() is just run()") {
  start();
  SMEClock timer;
  static int sent = 0;
  sent = 0;
  timer.every(1000, [] {
    SME.publish(TP1, 21.5f + sent);
    sent++;
  });
  for (int i = 0; i < 5500; i++) {   // 5.5 s: five timer runs, then a send
    SME.run();
    timer.run();
    fake::now_ms += 1;
  }
  CHECK_EQ(sent, 5);
  bool seen = false;
  for (const auto& r : backend::requests("/data"))
    if (r.body.find("\"1\":25.5") != std::string::npos) seen = true;
  CHECK(seen);   // the 5th value reached the backend
}

TEST("begin() without a firmware version (four values) works and sends 0.0.1") {
  backend::install();
  fresh_sme();
  fake::now_ms = 100000;
  fake::epoch = 1800000000;
  SME.begin(backend::kDash, backend::kToken, "my-wifi", "wifi-pass");
  run_for(100);
  CHECK_EQ(WiFi.ssid, std::string("my-wifi"));
  CHECK_EQ(WiFi.pass, std::string("wifi-pass"));
  auto r = backend::requests("/devices/register");
  CHECK_EQ(r.size(), (size_t)1);
  JsonDocument body;
  CHECK(!deserializeJson(body, r[0].body));
  CHECK_EQ(std::string(body["firmware_version"] | ""), std::string("0.0.1"));
  CHECK_EQ(std::string(body["dashboard_id"] | ""), std::string(backend::kDash));
}

// ---- after, pause, resume, and SME.clock (step 2 of the SME clock work) -------------

TEST("clock: after(ms, f) runs f once, like once()") {
  reset_counts();
  SMEClock timer;
  timer.after(500, countA);
  tick(timer, 499);
  CHECK_EQ(a, 0);
  tick(timer, 1);
  CHECK_EQ(a, 1);
  tick(timer, 3000);
  CHECK_EQ(a, 1);
}

TEST("clock: pause holds an every() timer; resume goes on from where it was") {
  reset_counts();
  SMEClock timer;
  int id = timer.every(1000, countA);
  tick(timer, 1300);          // fired at 1000; 300 ms into the next second
  CHECK_EQ(a, 1);
  timer.pause(id);
  tick(timer, 10000);         // paused: nothing
  CHECK_EQ(a, 1);
  timer.resume(id);
  tick(timer, 699);
  CHECK_EQ(a, 1);
  tick(timer, 1);             // the 700 ms that were left
  CHECK_EQ(a, 2);
  tick(timer, 1000);
  CHECK_EQ(a, 3);             // and every second again
}

TEST("clock: an after() paused at 3 s of 5 fires 2 s after resume") {
  reset_counts();
  SMEClock timer;
  int id = timer.after(5000, countA);
  tick(timer, 3000);
  timer.pause(id);
  tick(timer, 60000);
  CHECK_EQ(a, 0);
  timer.resume(id);
  tick(timer, 1999);
  CHECK_EQ(a, 0);
  tick(timer, 1);
  CHECK_EQ(a, 1);
  tick(timer, 10000);
  CHECK_EQ(a, 1);
}

TEST("clock: pause and resume twice, on a stopped timer or a bad id, are fine") {
  reset_counts();
  SMEClock timer;
  int id = timer.every(100, countA);
  timer.pause(id);
  timer.pause(id);
  timer.resume(id);
  timer.resume(id);
  tick(timer, 100);
  CHECK_EQ(a, 1);
  timer.stop(id);
  timer.pause(id);
  timer.resume(id);           // a stopped timer stays stopped
  tick(timer, 500);
  CHECK_EQ(a, 1);
  timer.pause(-1);
  timer.resume(999);
}

TEST("clock: a paused timer keeps its slot; stop frees it") {
  SMEClock timer;
  int ids[SME_CLOCK_MAX];
  for (int i = 0; i < SME_CLOCK_MAX; i++) ids[i] = timer.every(100, countA);
  timer.pause(ids[0]);
  CHECK_EQ(timer.every(100, countB), -1);
  timer.stop(ids[0]);
  CHECK(timer.every(100, countB) >= 0);
}

TEST("SME.clock: built in; SME.run() runs it, no timer.run() needed") {
  reset_counts();
  start();
  SME.clock.every(1000, countA);
  SME.clock.after(2500, countB);
  run_for(5001, 1);   // run() at 0 .. 5000 ms
  CHECK_EQ(a, 5);
  CHECK_EQ(b, 1);
}

TEST("SME.clock: runs before WiFi connects and while it is down") {
  reset_counts();
  start(false);
  WiFi.connected = false;
  SME.clock.every(500, countA);
  run_for(3001, 1);
  CHECK_EQ(a, 6);
}

TEST("SME.clock: runs even before SME.begin()") {
  reset_counts();
  backend::install();
  fresh_sme();
  SME.clock.every(100, countA);
  run_for(1001, 1);
  CHECK_EQ(a, 10);
}

TEST("SME.clock and a separate SMEClock work side by side") {
  reset_counts();
  start();
  SMEClock timer;
  SME.clock.every(100, countA);
  timer.every(200, countB);
  for (int i = 0; i < 1000; i++) {
    fake::now_ms += 1;
    SME.run();
    timer.run();
  }
  CHECK_EQ(a, 10);
  CHECK_EQ(b, 5);
}

int main() { return sme_run_all("clock"); }
