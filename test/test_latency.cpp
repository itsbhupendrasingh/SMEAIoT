// No waiting inside the SDK: a value or a message goes out in the very next
// SME.run(). The only delays left are the sketch's own clock (when it
// publishes) and how it is sent (MQTT or HTTPS, and the rate limit that
// protects the server). Written before the change (SDK 0.0.1 held every send
// for up to 250 ms).

#include "test_support.h"

static PubSubClient& mqtt() { return SME._mqtt._mqtt; }

static size_t dataPosts() { return backend::requests("/devices/dev-123/data").size(); }

TEST("latency: a value goes out in the very next run(), over HTTPS") {
  start();
  run_for(2000);                          // registered, start-up done
  size_t before = dataPosts();
  SME.publish(TP1, 42);
  SME.run();                              // same millisecond
  CHECK_EQ(dataPosts(), before + 1);
  CHECK_EQ(backend::requests("/data").back().body, std::string("{\"tpPins\":{\"1\":42}}"));
}

TEST("latency: a value goes out in the very next run(), over MQTT") {
  start();
  backend::mqtt_host = "mqtt.example.test";
  run_for(3000);
  size_t before = mqtt().published.size();
  SME.publish(TP1, 7);
  SME.run();
  CHECK_EQ(mqtt().published.size(), before + 1);
  CHECK_EQ(mqtt().published.back().payload, std::string("{\"tpPins\":{\"1\":7}}"));
}

TEST("latency: two values right after each other: the second follows after the 200 ms window") {
  start();
  run_for(2000);
  size_t before = dataPosts();
  SME.publish(TP1, 1);
  SME.run();
  CHECK_EQ(dataPosts(), before + 1);      // the first goes out at once
  SME.publish(TP1, 2);
  SME.run();
  CHECK_EQ(dataPosts(), before + 1);      // the second waits for the window
  run_for(SME_FLUSH_INTERVAL + 20);
  CHECK_EQ(dataPosts(), before + 2);
  CHECK_EQ(backend::requests("/data").back().body, std::string("{\"tpPins\":{\"1\":2}}"));
}

TEST("latency: values published together still go out together, in one send") {
  start();
  run_for(2000);
  size_t before = dataPosts();
  SME.publish(TP0, 10);
  SME.publish(TP1, 11);
  SME.publish(TP2, 12);
  SME.run();
  CHECK_EQ(dataPosts(), before + 1);
  CHECK_EQ(backend::requests("/data").back().body, std::string("{\"tpPins\":{\"0\":10,\"1\":11,\"2\":12}}"));
}

static void pushNow() {
  SME.publish(TP3, 33);
  SME.publish(TP4, 44);
}

TEST("latency: values from an SME.clock timer go out in the same run()") {
  start();
  run_for(2000);
  SME.clock.every(1000, pushNow);
  run_for(999, 1);
  size_t before = dataPosts();
  SME.run();                              // the timer is due: it fires, and the values leave now
  fake::now_ms += 1;
  SME.run();
  CHECK(dataPosts() > before);
  CHECK(backend::requests("/data").back().body.find("\"3\":33") != std::string::npos);
}

TEST("latency: a message goes out in the very next run()") {
  start();
  run_for(2000);
  size_t before = dataPosts();
  SME.sendMessage(TP15, "now");
  SME.run();
  CHECK_EQ(dataPosts(), before + 1);
}

TEST("latency: a line typed in the Serial Monitor goes out in the next run()") {
  start();
  SME.messenger(TP15);
  run_for(2000);
  size_t before = dataPosts();
  Serial.type("typed\n");
  SME.run();
  CHECK_EQ(dataPosts(), before + 1);
}

TEST("latency: a fast loop sends at most once per 200 ms window (and within the rate limit)") {
  start();
  run_for(3000);                          // the burst has filled up again
  size_t before = dataPosts();
  for (int t = 0; t < 2000; t++) {
    SME.publish(TP2, t);
    SME.run();
    fake::now_ms += 1;
  }
  size_t sent = dataPosts() - before;
  size_t byWindow = 2000 / SME_FLUSH_INTERVAL;                       // 10
  size_t byRate   = SME_RATE_BURST + 2 * SME_RATE_PER_SEC;           // 18
  size_t expected = byWindow < byRate ? byWindow : byRate;
  CHECK(sent >= expected - 1);
  CHECK(sent <= expected + 1);
  // The last value is never lost: once the limit allows, it goes out.
  run_for(1000);
  CHECK_EQ(backend::requests("/data").back().body, std::string("{\"tpPins\":{\"2\":1999}}"));
}

TEST("latency: a failed message waits a little before it is tried again") {
  start();
  run_for(2000);
  int posts = 0;
  fake::http_answer = [&posts](const fake::HttpRequest& r) -> fake::HttpReply {
    if (backend::ends_with(r.url, "/data")) { posts++; return {500, "{}"}; }
    return {200, "{\"data\":[]}"};
  };
  SME.sendMessage(TP15, "x");
  for (int i = 0; i < 50; i++) { SME.run(); fake::now_ms += 1; }
  CHECK_EQ(posts, 1);                     // not hammered every millisecond
  run_for(2000);
  CHECK_EQ(posts, SME_MSG_TRIES);
}

int main() { return sme_run_all("latency"); }
