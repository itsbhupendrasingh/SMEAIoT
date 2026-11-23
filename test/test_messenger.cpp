// Messenger: chat with the app's Messenger widget. SME.messenger(TP15) joins
// the Serial Monitor and the widget; SME.sendMessage(TP15, "text") sends from
// code. A message goes out once: never resent after a reconnect or a reboot,
// never saved to flash, up to 256 characters. Written before the code.

#define SME_PRINT Serial   // the plain-number warning is an SME_PRINT line
#include "test_support.h"

static PubSubClient& mqtt() { return SME._mqtt._mqtt; }

// The chat messages on TP15 that reached the backend over HTTPS.
static std::vector<std::string> httpChat() {
  std::vector<std::string> out;
  for (const auto& r : backend::requests("/devices/dev-123/data")) {
    JsonDocument d;
    if (deserializeJson(d, r.body)) continue;
    if (d["tpPins"]["15"].is<const char*>()) out.push_back(d["tpPins"]["15"].as<const char*>());
  }
  return out;
}

static std::vector<std::string> mqttChat() {
  std::vector<std::string> out;
  for (const auto& p : mqtt().published) {
    if (p.topic != "smeiot/devices/dev-123/data") continue;
    JsonDocument d;
    if (deserializeJson(d, p.payload)) continue;
    if (d["tpPins"]["15"].is<const char*>()) out.push_back(d["tpPins"]["15"].as<const char*>());
  }
  return out;
}

static std::vector<std::string> gotChat;
SME_LISTEN(TP15) { gotChat.push_back(payload.toString().c_str()); }

// ---- sending from code --------------------------------------------------------------

TEST("sendMessage: one message goes out once, as text on its pin") {
  start();
  run_for(500);
  CHECK(SME.sendMessage(TP15, "Door opened"));
  run_for(1000);
  auto c = httpChat();
  CHECK_EQ(c.size(), (size_t)1);
  CHECK_EQ(c[0], std::string("Door opened"));
  run_for(20000);
  CHECK_EQ(httpChat().size(), (size_t)1);   // never again
}

TEST("sendMessage: several messages all arrive, in order") {
  start();
  run_for(500);
  SME.sendMessage(TP15, "one");
  SME.sendMessage(TP15, String("two"));
  SME.sendMessage(TP15, "three");
  run_for(3000);
  auto c = httpChat();
  CHECK_EQ(c.size(), (size_t)3);
  if (c.size() == 3) {
    CHECK_EQ(c[0], std::string("one"));
    CHECK_EQ(c[1], std::string("two"));
    CHECK_EQ(c[2], std::string("three"));
  }
}

TEST("sendMessage: up to 256 characters, longer is cut at 256") {
  start();
  run_for(500);
  std::string m256(256, 'm');
  std::string m300(300, 'n');
  SME.sendMessage(TP15, m256.c_str());
  SME.sendMessage(TP15, m300.c_str());
  run_for(2000);
  auto c = httpChat();
  CHECK_EQ(c.size(), (size_t)2);
  if (c.size() == 2) {
    CHECK_EQ(c[0], m256);
    CHECK_EQ(c[1], std::string(256, 'n'));
  }
}

TEST("sendMessage: text with quotes, new lines and emoji arrives as typed") {
  start();
  run_for(500);
  const char* t = "He said \"hi\"\nline 2 \xF0\x9F\x99\x82";
  SME.sendMessage(TP15, t);
  run_for(1000);
  auto c = httpChat();
  CHECK_EQ(c.size(), (size_t)1);
  if (!c.empty()) CHECK_EQ(c[0], std::string(t));
}

TEST("sendMessage: empty text, a bad pin or a full queue is refused") {
  start();
  CHECK(!SME.sendMessage(TP15, ""));
  CHECK(!SME.sendMessage(TP15, (const char*)nullptr));
  CHECK(!SME.sendMessage(200, "x"));
  WiFi.connected = false;   // nothing can leave, so the queue fills
  int ok = 0;
  for (int i = 0; i < SME_MSG_QUEUE + 3; i++) ok += SME.sendMessage(TP15, "q") ? 1 : 0;
  CHECK_EQ(ok, SME_MSG_QUEUE);
}

TEST("sendMessage: written while offline, sent once the board is online") {
  start(false);             // no clock yet: nothing can be sent
  WiFi.connected = false;
  SME.sendMessage(TP15, "queued");
  run_for(3000);
  CHECK(httpChat().empty());
  WiFi.connected = true;
  fake::epoch = 1800000000;
  run_for(2000);
  auto c = httpChat();
  CHECK_EQ(c.size(), (size_t)1);
  if (!c.empty()) CHECK_EQ(c[0], std::string("queued"));
}

TEST("sendMessage: a pure number is still sent, with a warning in the Serial Monitor") {
  start();
  run_for(500);
  SME.sendMessage(TP15, "123");
  run_for(1000);
  CHECK_EQ(httpChat().size(), (size_t)1);
  CHECK(Serial.out.find("plain number") != std::string::npos);
}

TEST("sendMessage: a failed send is tried again, then given up after 3 tries") {
  start();
  run_for(500);
  int dataPosts = 0;
  fake::http_answer = [&dataPosts](const fake::HttpRequest& r) -> fake::HttpReply {
    if (backend::ends_with(r.url, "/data")) { dataPosts++; return {500, "{}"}; }
    return {200, "{\"data\":[]}"};
  };
  SME.sendMessage(TP15, "retry me");
  run_for(5000);
  CHECK_EQ(dataPosts, 3);
}

TEST("messages are never resent after a reconnect, and never saved to flash") {
  start();
  backend::mqtt_host = "mqtt.example.test";
  run_for(3000);                             // on MQTT
  SME.publish(TP2, 5);                       // a normal value, for contrast
  SME.sendMessage(TP15, "only once");
  run_for(1000);
  CHECK_EQ(mqttChat().size(), (size_t)1);

  mqtt().is_connected = false;               // link drops: HTTPS takes over, resync
  mqtt().accept_connect = false;
  run_for(3000);
  CHECK(httpChat().empty());                 // the message was not sent again
  bool valueResent = false;
  for (const auto& r : backend::requests("/data"))
    if (r.body.find("\"2\":5") != std::string::npos) valueResent = true;
  CHECK(valueResent);                        // values are, as before

  fake::now_ms += SME_STATE_SAVE_INTERVAL;
  run_for(1000);
  if (fake::files.count(SME_STATE_FILE)) {
    const auto& f = fake::files[SME_STATE_FILE];
    std::string raw(f.begin(), f.end());
    CHECK(raw.find("only once") == std::string::npos);
  }
}

TEST("sendMessage: over MQTT when MQTT is connected") {
  start();
  backend::mqtt_host = "mqtt.example.test";
  run_for(3000);
  size_t http_before = fake::http_log.size();
  SME.sendMessage(TP15, "via mqtt");
  run_for(1000);
  auto c = mqttChat();
  CHECK_EQ(c.size(), (size_t)1);
  CHECK_EQ(fake::http_log.size(), http_before);
}

// ---- SME.messenger(TP15): the Serial Monitor and the widget ---------------------------------

TEST("messenger: a line typed in the Serial Monitor goes to the app") {
  start();
  SME.messenger(TP15);
  run_for(500);
  Serial.type("Hello from the board\n");
  run_for(1000);
  auto c = httpChat();
  CHECK_EQ(c.size(), (size_t)1);
  if (!c.empty()) CHECK_EQ(c[0], std::string("Hello from the board"));
  CHECK(Serial.out.find("[DEVICE -> APP] Hello from the board") != std::string::npos);
}

TEST("messenger: Windows line ends, blank lines and spaces around are handled") {
  start();
  SME.messenger(TP15);
  run_for(500);
  Serial.type("  first  \r\n\r\n\nsecond\r\n");
  run_for(2000);
  auto c = httpChat();
  CHECK_EQ(c.size(), (size_t)2);
  if (c.size() == 2) {
    CHECK_EQ(c[0], std::string("first"));
    CHECK_EQ(c[1], std::string("second"));
  }
}

TEST("messenger: text typed in pieces is sent once Enter comes") {
  start();
  SME.messenger(TP15);
  run_for(500);
  Serial.type("par");
  run_for(500);
  CHECK(httpChat().empty());
  Serial.type("tial\n");
  run_for(1000);
  auto c = httpChat();
  CHECK_EQ(c.size(), (size_t)1);
  if (!c.empty()) CHECK_EQ(c[0], std::string("partial"));
}

TEST("messenger: a message from the app is printed, and SME_LISTEN still gets it") {
  start();
  gotChat.clear();
  SME.messenger(TP15);
  backend::command_batches.push_back("[{\"id\":\"c1\",\"command\":\"tp15\",\"value\":\"Hi device\"}]");
  run_for(1000);
  CHECK(Serial.out.find("[APP -> DEVICE] Hi device") != std::string::npos);
  CHECK_EQ(gotChat.size(), (size_t)1);
  if (!gotChat.empty()) CHECK_EQ(gotChat[0], std::string("Hi device"));
}

TEST("messenger: typing works before WiFi; it is sent once online") {
  start(false);
  WiFi.connected = false;
  SME.messenger(TP15);
  run_for(200);
  Serial.type("early\n");
  run_for(500);
  CHECK(httpChat().empty());
  WiFi.connected = true;
  fake::epoch = 1800000000;
  run_for(2000);
  auto c = httpChat();
  CHECK_EQ(c.size(), (size_t)1);
}

TEST("without SME.messenger() the Serial Monitor is left alone") {
  start();
  run_for(500);
  Serial.type("not for the app\n");
  run_for(1000);
  CHECK(httpChat().empty());
  CHECK_EQ(Serial.in_pos, (size_t)0);   // nothing was read
}

int main() { return sme_run_all("messenger"); }
