// Definitions for the host-side fakes, and a reset between tests.
#include "Arduino.h"
#include "fake_net.h"
#include "LittleFS.h"
#include "PubSubClient.h"

namespace fake {
unsigned long now_ms = 0;
time_t epoch = 0;
int config_time_calls = 0;
int gpio[64] = {0};
int analog_value = 0;
std::vector<HttpRequest> http_log;
std::function<HttpReply(const HttpRequest&)> http_answer;
std::map<std::string, std::vector<uint8_t>> files;
bool mount_ok = true;
bool format_ok = true;
int format_calls = 0;
int write_opens = 0;
int tls_open = 0;
uint32_t tls_cost = 0;

void reset() {
  now_ms = 0;
  epoch = 0;
  config_time_calls = 0;
  for (int& g : gpio) g = 0;
  analog_value = 0;
  http_log.clear();
  http_answer = nullptr;
  files.clear();
  mount_ok = true;
  format_ok = true;
  format_calls = 0;
  write_opens = 0;
  tls_open = 0;
  tls_cost = 0;
}
}

time_t sme_fake_time(time_t* t) {
  if (t) *t = fake::epoch;
  return fake::epoch;
}
void configTime(long, int, const char*, const char*, const char*) { fake::config_time_calls++; }

FakeSerial Serial;
FakeESP ESP;
FakeWiFi WiFi;
FakeLittleFS LittleFS;
