#pragma once
// Host-side PubSubClient for the tests: records connect / publish / subscribe
// and lets a test deliver a message as if it came from the broker.

#include "fake_net.h"

class PubSubClient {
public:
  typedef void (*Callback)(char*, uint8_t*, unsigned int);

  struct Publish { std::string topic, payload; bool retained; };

  void setClient(WiFiClient& c) { client = &c; }
  void setServer(const char* h, uint16_t p) { host = h; port = p; }
  void setCallback(Callback cb) { callback = cb; }
  void setBufferSize(uint16_t n) { buffer = n; }
  void setKeepAlive(uint16_t s) { keepalive = s; }
  void setSocketTimeout(uint16_t s) { socket_timeout = s; }

  bool connect(const char* id, const char* user, const char* pass, const char* willTopic,
               uint8_t willQos, bool willRetain, const char* willMsg, bool cleanSession) {
    connect_calls++;
    client_id = id; this->user = user ? user : ""; this->pass = pass ? pass : "";
    will_topic = willTopic; will_qos = willQos; will_retain = willRetain;
    will_msg = willMsg; clean = cleanSession;
    is_connected = accept_connect;
    if (is_connected && client) client->openNow();
    return is_connected;
  }
  bool connected() { return is_connected; }
  int state() { return is_connected ? 0 : -2; }
  bool publish(const char* t, const char* p) { return publish(t, p, false); }
  bool publish(const char* t, const char* p, bool r) {
    if (!is_connected) return false;
    published.push_back({t, p, r});
    calls.push_back(std::string("PUB ") + t);
    return publish_ok;
  }
  bool subscribe(const char* t, uint8_t q) {
    subscribed = t; sub_qos = q;
    calls.push_back(std::string("SUB ") + t);
    return true;
  }
  bool loop() { loops++; return is_connected; }

  // Test helper: the broker sends [payload] on [topic].
  void deliver(const std::string& topic, const std::string& payload) {
    std::vector<uint8_t> b(payload.begin(), payload.end());
    std::vector<char> t(topic.begin(), topic.end()); t.push_back('\0');
    callback(t.data(), b.data(), (unsigned int)b.size());
  }

  WiFiClient* client = nullptr;
  Callback callback = nullptr;
  std::string host, client_id, user, pass, will_topic, will_msg, subscribed;
  uint16_t port = 0, buffer = 0, keepalive = 0, socket_timeout = 0;
  uint8_t will_qos = 0, sub_qos = 0;
  bool will_retain = false, clean = true;
  bool accept_connect = true, is_connected = false, publish_ok = true;
  int connect_calls = 0, loops = 0;
  std::vector<Publish> published;
  std::vector<std::string> calls;   // "SUB <topic>" / "PUB <topic>", in order
};
