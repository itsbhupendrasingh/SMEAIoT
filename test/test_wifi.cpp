// WiFi joining like a real ESP8266: joining a router takes a few seconds, and
// calling WiFi.begin() again while it joins starts it over. Field report
// (0.0.4): a router that needed about 7 s to join, and a drop right after
// joining, left the board stuck at "WiFi lost, reconnecting..." because the
// SDK called WiFi.begin() every 5 s, interrupting every attempt. Written
// before the fix.

#define SME_PRINT Serial
#include "test_support.h"

static void realisticWiFi(unsigned long joinMs) {
  WiFi.join_ms = joinMs;
}

static int count(const std::string& s) {
  int n = 0;
  for (size_t p = Serial.out.find(s); p != std::string::npos; p = Serial.out.find(s, p + 1)) n++;
  return n;
}

// start() for a realistic WiFi: begin() runs after the fake is set up.
static void startSlow(unsigned long joinMs) {
  backend::install();
  fresh_sme();
  realisticWiFi(joinMs);
  fake::now_ms = 100000;
  fake::epoch = 1800000000;
  SME.begin(backend::kDash, backend::kToken, "0.0.1", "my-wifi", "wifi-pass");
}

TEST("wifi: a router that needs 7 s to join is joined, not interrupted") {
  startSlow(7000);
  run_for(30000);
  CHECK_EQ(WiFi.begin_calls, 1);            // one begin, left to finish
  CHECK(SME.connected());
  CHECK_EQ(count("[SME] Device verified & registered with the cloud"), 1);
}

TEST("wifi: a router that needs 12 s to join is joined too") {
  startSlow(12000);
  run_for(40000);
  CHECK(SME.connected());
}

TEST("wifi: a drop right after joining: the board rejoins by itself, the SDK waits") {
  startSlow(3000);
  run_for(3500);                            // joined
  WiFi.drop();                              // like the field report
  run_for(15000);
  CHECK_EQ(WiFi.begin_calls, 1);            // no begin() on top of the auto reconnect
  CHECK_EQ(count("[SME] WiFi lost, reconnecting..."), 1);
  CHECK_EQ(count("[SME] WiFi connected"), 2);
  CHECK(SME.connected());
}

TEST("wifi: auto reconnect is switched on") {
  startSlow(3000);
  CHECK(WiFi.auto_reconnect);
}

TEST("wifi: a router out of range: begin() again only every SME_WIFI_RETRY_INTERVAL") {
  startSlow(3000);
  WiFi.in_range = false;
  run_for(SME_WIFI_RETRY_INTERVAL * 3 + 500);
  CHECK_EQ(WiFi.begin_calls, 4);            // the first, then one per interval
  WiFi.in_range = true;
  run_for(SME_WIFI_RETRY_INTERVAL + 5000);
  CHECK(SME.connected());
}

TEST("wifi: SME.clock and the Messenger keep running while WiFi joins") {
  startSlow(7000);
  static int ticks = 0;
  ticks = 0;
  SME.clock.every(1000, [] { ticks++; });
  run_for(5001, 1);
  CHECK_EQ(ticks, 5);
}

int main() { return sme_run_all("wifi"); }
