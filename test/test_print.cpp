// SME_PRINT, like Blynk's BLYNK_PRINT: #define SME_PRINT Serial before
// #include <SMEAIoT.h> shows the SME AIoT logo and short, plain status lines
// (WiFi, time, cloud handshake, MQTT link, messenger warnings). Never the
// token, passwords, MQTT login, dashboard id, server addresses, ports or memory.
// The device id is shown (it is not a secret).

#define SME_PRINT Serial
#include "test_support.h"

static PubSubClient& mqtt() { return SME._mqtt._mqtt; }

static bool has(const std::string& s) { return Serial.out.find(s) != std::string::npos; }

static int count(const std::string& s) {
  int n = 0;
  for (size_t p = Serial.out.find(s); p != std::string::npos; p = Serial.out.find(s, p + 1)) n++;
  return n;
}

// No secrets and no server internals in the log.
static void nothingInternal() {
  CHECK(!has(backend::kToken));
  CHECK(!has("wifi-pass"));
  CHECK(!has("mq-user"));
  CHECK(!has("mq-pass"));
  CHECK(!has("https://"));
  CHECK(!has("nuttyengineer"));
  CHECK(!has("/api"));
  CHECK(!has(backend::kDash));
  CHECK(!has("mqtt.example.test"));
  CHECK(!has("heap"));
  CHECK(!has("8883"));
}

TEST("SME_PRINT: a readable SME AIoT logo, with SDK version, board and firmware") {
  backend::install();
  fresh_sme();
  SME.begin(backend::kDash, backend::kToken, "1.0.3", "my-wifi", "wifi-pass");
  CHECK(has("  _____ __  __ ______            _____   _______"));
  CHECK(has("|_____/|_|  |_|______| /_/    \\_\\_____\\___/|_|"));
  CHECK(has(std::string("v") + SME_SDK_VERSION + " on " + SME_BOARD_NAME));
  CHECK(has("Firmware: 1.0.3"));
}

TEST("SME_PRINT: plain steps while starting: WiFi, then the cloud") {
  start();
  run_for(2000);
  CHECK(has("[SME] Connecting to WiFi \"my-wifi\"..."));
  CHECK(has("[SME] WiFi connected, IP 192.168.1.50"));
  CHECK(has("[SME] Connecting to SME AIoT cloud..."));
  CHECK(has("[SME] Verifying device with the cloud..."));
  CHECK(has("[SME] Device verified & registered with the cloud"));
  CHECK(has(std::string("[SME] Device ID: ") + backend::kDeviceId));
  size_t wifi = Serial.out.find("WiFi connected");
  size_t cloud = Serial.out.find("Device verified & registered");
  CHECK(wifi < cloud);
  CHECK_EQ(count("Device verified & registered"), 1);
  nothingInternal();
}

TEST("SME_PRINT: WiFi lost and back, each said once") {
  start();
  run_for(2000);
  WiFi.connected = false;
  run_for(12000);
  CHECK_EQ(count("[SME] WiFi lost, reconnecting..."), 1);
  WiFi.connected = true;
  run_for(1000);
  CHECK_EQ(count("[SME] WiFi connected"), 2);
  nothingInternal();
}

TEST("SME_PRINT: cloud not reachable: said once, not on every retry") {
  start();
  backend::register_code = 500;
  run_for(21000);
  CHECK_EQ(count("[SME] Could not connect to SME AIoT cloud, retrying..."), 1);
  CHECK(!has("Device verified & registered"));
  backend::register_code = 200;
  run_for(6000);
  CHECK_EQ(count("[SME] Device verified & registered with the cloud"), 1);
  nothingInternal();
}

TEST("SME_PRINT: no NTP time yet: says it is waiting, hints once if it drags on") {
  start(false);                      // clock not set: NTP has not answered
  run_for(2000);
  CHECK_EQ(count("[SME] Waiting for time..."), 1);
  CHECK(!has("Device verified & registered"));
  run_for(SME_TIME_SLOW_WARN);
  CHECK_EQ(count("[SME] Still no time. Is NTP (UDP 123) blocked? Falling back to server time over HTTP."), 1);
  run_for(SME_TIME_SLOW_WARN);
  CHECK_EQ(count("Still no time."), 1);   // only once
  fake::epoch = 1800000000;          // NTP answers
  run_for(6000);
  CHECK_EQ(count("[SME] Time synced"), 1);
  CHECK_EQ(count("[SME] Device verified & registered with the cloud"), 1);
  nothingInternal();
}

TEST("SME_PRINT: time already valid: no NTP lines at all") {
  start();
  run_for(3000);
  CHECK(!has("NTP"));
  CHECK(!has("Time synced"));
}

TEST("SME_PRINT: the MQTT link is reported in plain words, each change once, no secrets") {
  start();
  backend::mqtt_host = "mqtt.example.test";
  run_for(3000);
  CHECK_EQ(count("[SME] MQTT connected"), 1);
  CHECK_EQ(count("[SME] Getting the latest values from the cloud..."), 1);
  mqtt().is_connected = false;
  mqtt().accept_connect = false;
  run_for(5000);
  CHECK_EQ(count("[SME] MQTT link lost - reconnecting..."), 1);
  CHECK_EQ(count("[SME] MQTT connect FAILED"), 1);   // once per failure streak
  nothingInternal();
}

TEST("SME_PRINT: messenger warnings are shown") {
  start();
  run_for(500);
  SME.sendMessage(TP15, "123");
  CHECK(has("[SME] Message \"123\" is a plain number: the app shows it as a value, not chat"));
  WiFi.connected = false;
  for (int i = 0; i < SME_MSG_QUEUE + 1; i++) SME.sendMessage(TP15, "q");
  CHECK(has("[SME] Message queue full, message dropped"));
}

TEST("SME_PRINT: a message that cannot be sent is reported, without its details") {
  start();
  run_for(500);
  fake::http_answer = [](const fake::HttpRequest& r) -> fake::HttpReply {
    if (backend::ends_with(r.url, "/data")) return {500, "{}"};
    return {200, "{\"data\":[]}"};
  };
  SME.sendMessage(TP15, "hello");
  run_for(3000);
  CHECK(has("[SME] Message not sent: hello"));
  nothingInternal();
}

TEST("SME_PRINT with SME.banner(false): status lines, no logo") {
  backend::install();
  fresh_sme();
  SME.banner(false);
  SME.begin(backend::kDash, backend::kToken, "1.0.3", "my-wifi", "wifi-pass");
  CHECK(!has("_____"));
  CHECK(has("[SME] Connecting to WiFi"));
}

int main() { return sme_run_all("SME_PRINT"); }
