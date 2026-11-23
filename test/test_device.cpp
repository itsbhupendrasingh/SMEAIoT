// Tests of the whole SDK as a sketch uses it: begin(), run(), publish() and
// SME_LISTEN, against a pretend backend. They describe what SDK 0.0.1 does
// today: the order it starts in, HTTPS and MQTT, commands, retries and limits.

#include "test_support.h"

static std::vector<std::string> got5, got7;

SME_LISTEN(TP5) { got5.push_back(data.toString().c_str()); }
SME_LISTEN(TP7) { got7.push_back(data.toString().c_str()); }

static void clear_handlers() { got5.clear(); got7.clear(); }

static PubSubClient& mqtt() { return SME._mqtt._mqtt; }

// ---- starting up ------------------------------------------------------------------

TEST("nothing happens before begin()") {
  backend::install();
  fresh_sme();
  run_for(10000);
  CHECK(fake::http_log.empty());
  CHECK_EQ(WiFi.begin_calls, 0);
}

TEST("begin() joins the WiFi given in the sketch") {
  start();
  CHECK_EQ(WiFi.begin_calls, 1);
  CHECK_EQ(WiFi.ssid, std::string("my-wifi"));
  CHECK_EQ(WiFi.pass, std::string("wifi-pass"));
}

TEST("while WiFi is down nothing is sent, and begin() is tried again every SME_WIFI_RETRY_INTERVAL") {
  start();
  WiFi.connected = false;
  run_for(SME_WIFI_RETRY_INTERVAL * 2 + 500);
  CHECK(fake::http_log.empty());
  CHECK_EQ(WiFi.begin_calls, 3);   // 1 at begin, then one per interval
}

TEST("no HTTPS until the clock is real; NTP is asked again every 3 s") {
  start(false);   // no clock yet
  run_for(1000);
  CHECK_EQ(fake::config_time_calls, 1);
  run_for(2100);
  CHECK_EQ(fake::config_time_calls, 2);
  CHECK(fake::http_log.empty());

  fake::epoch = 1800000000;   // NTP landed
  run_for(100);
  CHECK_EQ(backend::requests("/devices/register").size(), (size_t)1);
}

TEST("registration sends the dashboard id, token, board, firmware, MAC and IP") {
  start();
  run_for(100);
  auto r = backend::requests("/devices/register");
  CHECK_EQ(r.size(), (size_t)1);
  CHECK_EQ(r[0].method, std::string("POST"));
  CHECK_EQ(r[0].url, std::string(backend::kBase) + "/devices/register");
  JsonDocument b;
  CHECK(!deserializeJson(b, r[0].body));
  CHECK_EQ(std::string(b["dashboard_id"] | ""), std::string(backend::kDash));
  CHECK_EQ(std::string(b["token"] | ""), std::string(backend::kToken));
  CHECK_EQ(std::string(b["firmware_version"] | ""), std::string("0.0.1"));
  CHECK_EQ(std::string(b["mac_address"] | ""), std::string("AA:BB:CC:DD:EE:FF"));
  CHECK_EQ(std::string(b["ip_address"] | ""), std::string("192.168.1.50"));
#if defined(ESP32)
  CHECK_EQ(std::string(b["device_type"] | ""), std::string("NuttyFi32 (ESP32)"));
#else
  CHECK_EQ(std::string(b["device_type"] | ""), std::string("NuttyFi2.0 (ESP8266)"));
#endif
  CHECK(SME.connected());
}

TEST("a failed registration is tried again every 5 s; nothing else is sent") {
  start();
  backend::register_code = 500;
  run_for(11000);
  CHECK_EQ(backend::requests("/devices/register").size(), (size_t)3);   // 0 s, 5 s, 10 s
  CHECK_EQ(fake::http_log.size(), (size_t)3);
  CHECK(!SME.connected());
}

TEST("the server certificate is checked (not insecure)") {
  start();
  CHECK(!SME._http._client.insecure);
  CHECK(SME._http._client.ca != nullptr);
}

#if defined(ESP8266)
TEST("ESP8266: too little free memory puts the HTTPS call off until later") {
  start();
  ESP.free_heap = 10000;
  run_for(6000);
  CHECK(backend::requests("/devices/register").empty());
  ESP.free_heap = 40000;
  run_for(6000);
  CHECK_EQ(backend::requests("/devices/register").size(), (size_t)1);
}
#endif

// ---- HTTPS only (no MQTT offered) ---------------------------------------------------

TEST("HTTPS: values go to /devices/<id>/data with the device token") {
  start();
  SME.publish(TP2, 512);
  SME.publish(TP3, 23.5f);
  SME.publish(TP4, "on");
  run_for(1000);
  auto d = backend::requests("/devices/dev-123/data");
  CHECK(!d.empty());
  CHECK_EQ(d[0].url, std::string(backend::kBase) + "/devices/dev-123/data");
  CHECK_EQ(d[0].headers["Authorization"], std::string("Device ") + backend::kToken);
  CHECK_EQ(d[0].body, std::string("{\"tpPins\":{\"2\":512,\"3\":23.5,\"4\":\"on\"}}"));
}

TEST("HTTPS: a value set many times between sends goes out once, as the latest") {
  start();
  run_for(1000);                     // registered, first resync done
  size_t before = backend::requests("/data").size();
  for (int i = 0; i < 50; i++) SME.publish(TP2, i);
  run_for(300);
  auto d = backend::requests("/data");
  CHECK_EQ(d.size(), before + 1);
  CHECK_EQ(d.back().body, std::string("{\"tpPins\":{\"2\":49}}"));
}

TEST("HTTPS: nothing is sent while no value changes") {
  start();
  SME.publish(TP2, 1);
  run_for(2000);
  size_t before = backend::requests("/data").size();
  run_for(20000);
  CHECK_EQ(backend::requests("/data").size(), before);
}

TEST("HTTPS: commands are fetched every 400 ms, handled and marked done") {
  start();
  clear_handlers();
  backend::command_batches.push_back(
      "[{\"id\":\"c1\",\"command\":\"tp5\",\"value\":\"1\"},"
      "{\"id\":\"c2\",\"command\":\"v7\",\"value\":42},"
      "{\"id\":\"c3\",\"command\":\"config_refresh\",\"value\":\"\"}]");
  run_for(1000);
  CHECK_EQ(got5.size(), (size_t)1);
  CHECK_EQ(got5[0], std::string("1"));
  CHECK_EQ(got7.size(), (size_t)1);
  CHECK_EQ(got7[0], std::string("42"));
  auto acks = backend::requests("/executed");
  CHECK_EQ(acks.size(), (size_t)3);
  CHECK_EQ(acks[0].url, std::string(backend::kBase) + "/devices/dev-123/commands/c1/executed");

  size_t polls = backend::requests("/devices/dev-123/commands").size();
  run_for(4000);
  size_t more = backend::requests("/devices/dev-123/commands").size() - polls;
  CHECK(more >= 9);
  CHECK(more <= 11);
}

TEST("HTTPS: a command for a pin with no handler is still marked done") {
  start();
  backend::command_batches.push_back("[{\"id\":\"c9\",\"command\":\"tp9\",\"value\":\"1\"}]");
  run_for(1000);
  CHECK_EQ(backend::requests("/commands/c9/executed").size(), (size_t)1);
}

TEST("HTTPS: a heartbeat every 30 s") {
  start();
  run_for(100);
  size_t first = backend::requests("/heartbeat").size();
  CHECK_EQ(first, (size_t)1);
  run_for(61000);
  CHECK_EQ(backend::requests("/heartbeat").size(), (size_t)3);
  auto hb = backend::requests("/heartbeat").back();
  CHECK(hb.body.find("\"status\":\"online\"") != std::string::npos);
}

// (How fast a busy loop may send is in test_latency.cpp: the rate limit only.)

// ---- MQTT ------------------------------------------------------------------------------

TEST("MQTT: connects with a last will, says online, listens for commands at QoS 1") {
  start();
  backend::mqtt_host = "mqtt.example.test";
  run_for(3000);
  PubSubClient& m = mqtt();
  CHECK(m.connected());
  CHECK_EQ(m.host, std::string("mqtt.example.test"));
  CHECK_EQ(m.port, (uint16_t)8883);
  CHECK_EQ(m.client_id, std::string("sme-dev-123"));
  CHECK_EQ(m.user, std::string("mq-user"));
  CHECK_EQ(m.pass, std::string("mq-pass"));
  CHECK_EQ(m.will_topic, std::string("smeiot/devices/dev-123/status"));
  CHECK_EQ(m.will_msg, std::string("{\"status\":\"offline\"}"));
  CHECK(m.will_retain);
  CHECK(!m.clean);   // the broker keeps commands sent while offline
  CHECK_EQ(m.subscribed, std::string("smeiot/devices/dev-123/commands"));
  CHECK_EQ(m.sub_qos, (uint8_t)1);
  CHECK(!m.published.empty());
  CHECK_EQ(m.published[0].topic, std::string("smeiot/devices/dev-123/status"));
  CHECK_EQ(m.published[0].payload, std::string("{\"status\":\"online\"}"));
  CHECK(m.published[0].retained);
}

TEST("MQTT: subscribes to commands BEFORE saying online (no stored value is lost)") {
  start();
  backend::mqtt_host = "mqtt.example.test";
  run_for(3000);
  PubSubClient& m = mqtt();
  CHECK(m.connected());
  CHECK(m.calls.size() >= 2);
  CHECK_EQ(m.calls[0], std::string("SUB smeiot/devices/dev-123/commands"));
  CHECK_EQ(m.calls[1], std::string("PUB smeiot/devices/dev-123/status"));

  // On every reconnect too.
  m.is_connected = false;
  m.calls.clear();
  run_for(5000);
  CHECK(m.connected());
  CHECK(m.calls.size() >= 2);
  CHECK_EQ(m.calls[0], std::string("SUB smeiot/devices/dev-123/commands"));
  CHECK_EQ(m.calls[1], std::string("PUB smeiot/devices/dev-123/status"));
}

TEST("MQTT: values go over MQTT, and HTTPS stays quiet") {
  start();
  backend::mqtt_host = "mqtt.example.test";
  run_for(3000);
  size_t http_before = fake::http_log.size();
  SME.publish(TP2, 77);
  run_for(20000);
  bool seen = false;
  for (const auto& p : mqtt().published)
    if (p.topic == "smeiot/devices/dev-123/data" && p.payload == "{\"tpPins\":{\"2\":77}}") seen = true;
  CHECK(seen);
  CHECK_EQ(fake::http_log.size(), http_before);   // no data, polls or heartbeats over HTTPS
}

TEST("MQTT: a command runs its handler, with no HTTPS call") {
  start();
  clear_handlers();
  backend::mqtt_host = "mqtt.example.test";
  run_for(3000);
  size_t http_before = fake::http_log.size();
  mqtt().deliver("smeiot/devices/dev-123/commands", "{\"id\":\"m1\",\"command\":\"tp5\",\"value\":\"0\"}");
  mqtt().deliver("smeiot/devices/dev-123/commands", "{\"id\":\"m2\",\"command\":\"tp7\",\"value\":12.5}");
  mqtt().deliver("smeiot/devices/dev-123/commands", "{\"id\":\"m3\",\"command\":\"config_refresh\"}");
  mqtt().deliver("smeiot/devices/dev-123/commands", "not json");
  run_for(1000);
  CHECK_EQ(got5.size(), (size_t)1);
  CHECK_EQ(got5[0], std::string("0"));
  CHECK_EQ(got7.size(), (size_t)1);
  CHECK_EQ(got7[0], std::string("12.5"));
  CHECK_EQ(fake::http_log.size(), http_before);
}

TEST("MQTT: when the broker is down it waits 2, 4, 8 ... up to 30 s between tries") {
  start();
  backend::mqtt_host = "mqtt.example.test";
  mqtt().accept_connect = false;
  run_for(120000, 50);
  // Tries at about 0, 2, 6, 14, 30, 60, 90, 120 s.
  CHECK(mqtt().connect_calls >= 6);
  CHECK(mqtt().connect_calls <= 9);
}

TEST("MQTT: while the broker is down, HTTPS carries values and commands") {
  start();
  clear_handlers();
  backend::mqtt_host = "mqtt.example.test";
  mqtt().accept_connect = false;
  SME.publish(TP2, 5);
  backend::command_batches.push_back("[{\"id\":\"c1\",\"command\":\"tp5\",\"value\":\"1\"}]");
  run_for(3000);
  CHECK(!backend::requests("/devices/dev-123/data").empty());
  CHECK_EQ(got5.size(), (size_t)1);
}

TEST("MQTT: the link drops, HTTPS takes over and the full state is sent again") {
  start();
  backend::mqtt_host = "mqtt.example.test";
  SME.publish(TP2, 5);
  SME.publish(TP3, 6);
  run_for(3000);
  size_t before = backend::requests("/data").size();
  mqtt().is_connected = false;
  mqtt().accept_connect = false;
  run_for(1000);
  auto d = backend::requests("/data");
  CHECK(d.size() > before);
  CHECK_EQ(d[before].body, std::string("{\"tpPins\":{\"2\":5,\"3\":6}}"));
}

// ---- flash ------------------------------------------------------------------------------

#if SME_STATE_PERSIST
TEST("values saved before a reboot are sent again after it") {
  start();
  SME.publish(TP2, 321);
  fake::now_ms += SME_STATE_SAVE_INTERVAL;
  run_for(1000);
  CHECK(fake::files.count(SME_STATE_FILE) == 1);

  // Reboot: the flash stays, everything else starts fresh.
  auto saved = fake::files;
  fake::http_log.clear();
  start();
  fake::files = saved;
  fresh_sme();
  SME.begin(backend::kDash, backend::kToken, "0.0.1", "my-wifi", "wifi-pass");
  run_for(1000);
  auto d = backend::requests("/data");
  CHECK(!d.empty());
  CHECK(d[0].body.find("\"2\":321") != std::string::npos);
}
#endif

#if !SME_STATE_PERSIST
TEST("cloud wins: after a reboot no old value is pushed up and nothing is written to flash") {
  start();
  SME.publish(TP2, 321);
  fake::now_ms += SME_STATE_SAVE_INTERVAL;
  run_for(1000);
  CHECK(fake::files.count(SME_STATE_FILE) == 0);   // no flash writes at all

  // Reboot: the board comes back with no memory of TP2 = 321.
  fake::http_log.clear();
  start();
  run_for(3000);
  for (const auto& r : backend::requests("/data"))
    CHECK(r.body.find("321") == std::string::npos);
}
#endif

#if !SME_STATE_PERSIST   // with persistence on, the old value IS pushed (the v0.0.6 behaviour)
// The night-time bulb: ON before a power cut, switched OFF in the app while the
// board had no power. When it comes back the backend sends the stored values on
// "online", and the board must end up OFF and report OFF, never ON.
static int bulb = -1;
SME_LISTEN(TP9) { bulb = data.toInt(); SME.publish(TP10, bulb); }

TEST("cloud wins: a bulb switched off in the app while the board was off stays off") {
  // Before the power cut: bulb on, status reported.
  start();
  backend::mqtt_host = "mqtt.example.test";
  run_for(3000);
  mqtt().deliver("smeiot/devices/dev-123/commands", "{\"id\":\"a\",\"command\":\"tp9\",\"value\":\"1\"}");
  run_for(1000);
  CHECK_EQ(bulb, 1);

  // Power cut + reboot. setup() would start the bulb OFF.
  bulb = 0;
  start();
  backend::mqtt_host = "mqtt.example.test";
  run_for(3000);
  CHECK(mqtt().connected());

  // Nothing old pushed up on reconnect: no TP10 = 1 from before the cut.
  for (const auto& p : mqtt().published)
    CHECK(p.payload.find("\"10\":1") == std::string::npos);

  // Backend sees "online" and sends the stored value: OFF.
  mqtt().deliver("smeiot/devices/dev-123/commands", "{\"id\":\"b\",\"command\":\"tp9\",\"value\":\"0\"}");
  run_for(1000);
  CHECK_EQ(bulb, 0);
  bool reportedOff = false;
  for (const auto& p : mqtt().published)
    if (p.topic == "smeiot/devices/dev-123/data" && p.payload.find("\"10\":0") != std::string::npos) reportedOff = true;
  CHECK(reportedOff);
}
#endif

// ---- the final connection flow --------------------------------------------------
// power on -> WiFi -> time -> handshake (HTTPS) -> MQTT (subscribe, "online")
// -> the backend's stored values are applied -> the device's own data.

static int flowLed = -1;
SME_LISTEN(TP11) { flowLed = data.toInt(); SME.publish(TP10, flowLed); }

TEST("flow: with MQTT offered, no data goes over HTTPS between the handshake and MQTT") {
  start();
  backend::mqtt_host = "mqtt.example.test";
  SME.publish(TP0, 123);                       // a value is waiting before we connect
  run_for(3000);
  CHECK(mqtt().connected());
  CHECK(backend::requests("/data").empty());   // nothing over HTTPS
  CHECK_EQ(mqtt().connect_calls, 1);           // MQTT started at once, first try
}

TEST("flow: the stored values are applied BEFORE the device sends its own data") {
  start();
  backend::mqtt_host = "mqtt.example.test";
  flowLed = -1;
  SME.publish(TP10, 0);                        // sketch starts with the LED off
  SME.publish(TP0, 500);
  // Run until MQTT is up, then stop: the backend has just seen "online".
  for (int i = 0; i < 300 && !mqtt().connected(); i++) { SME.run(); fake::now_ms += 10; }
  CHECK(mqtt().connected());
  size_t afterOnline = mqtt().published.size();          // subscribe + "online" so far
  run_for(SME_ONLINE_HOLD / 2);
  CHECK_EQ(mqtt().published.size(), afterOnline);        // holding: no device data yet
  // The backend answers "online" with the stored value: LED ON.
  mqtt().deliver("smeiot/devices/dev-123/commands", "{\"command\":\"tp11\",\"value\":\"1\"}");
  run_for(SME_ONLINE_HOLD);
  CHECK_EQ(flowLed, 1);
  // The first data message carries the REAL state (TP10 = 1), never the start-up 0.
  bool firstSeen = false;
  for (size_t i = afterOnline; i < mqtt().published.size(); i++) {
    const auto& p = mqtt().published[i];
    if (p.topic != "smeiot/devices/dev-123/data") continue;
    if (!firstSeen) {
      firstSeen = true;
      CHECK(p.payload.find("\"10\":1") != std::string::npos);
      CHECK(p.payload.find("\"0\":500") != std::string::npos);
    }
    CHECK(p.payload.find("\"10\":0") == std::string::npos);
  }
  CHECK(firstSeen);
}

TEST("flow: with no stored values the first data still goes out right after the short hold") {
  start();
  backend::mqtt_host = "mqtt.example.test";
  SME.publish(TP0, 7);
  unsigned long online = 0;
  for (int i = 0; i < 300 && !online; i++) {
    SME.run();
    if (mqtt().connected()) online = fake::now_ms;   // the tick MQTT came up
    fake::now_ms += 10;
  }
  unsigned long firstData = 0;
  for (int i = 0; i < 300 && !firstData; i++) {
    SME.run();
    for (const auto& p : mqtt().published)
      if (p.topic == "smeiot/devices/dev-123/data") firstData = fake::now_ms;
    fake::now_ms += 10;
  }
  CHECK(firstData > 0);
  CHECK(firstData - online >= SME_ONLINE_HOLD);
  CHECK(firstData - online <= SME_ONLINE_HOLD + 50);
}

TEST("flow: a changed pin sends only that pin; setDeadband and setMinInterval work") {
  start();
  backend::mqtt_host = "mqtt.example.test";
  SME.publish(TP1, 10);
  SME.publish(TP2, 20);
  SME.publish(TP3, 30);
  run_for(3000);                                // connected, snapshot sent
  size_t before = mqtt().published.size();
  SME.publish(TP2, 21);
  run_for(500);
  CHECK_EQ(mqtt().published.size(), before + 1);
  CHECK_EQ(mqtt().published.back().payload, std::string("{\"tpPins\":{\"2\":21}}"));

  SME.setDeadband(TP1, 5);
  SME.publish(TP1, 12);                         // moved 2 < 5: not sent
  run_for(500);
  CHECK_EQ(mqtt().published.size(), before + 1);

  SME.setMinInterval(TP3, 5000);
  SME.publish(TP3, 31);
  run_for(300);
  size_t n = mqtt().published.size();
  SME.publish(TP3, 32);                         // too soon: waits
  run_for(1000);
  CHECK_EQ(mqtt().published.size(), n);
  run_for(5000);
  CHECK_EQ(mqtt().published.back().payload, std::string("{\"tpPins\":{\"3\":32}}"));
}

int main() { return sme_run_all("device"); }
