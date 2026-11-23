#pragma once
// Host-side WiFi, TLS socket, HTTP client and MQTT client for the tests. They
// record what the SDK asks for and answer from a script the test sets up.

#include "Arduino.h"
#include <functional>
#include <map>
#include <vector>

// ---- WiFi ---------------------------------------------------------------------
#define WL_CONNECTED 3
#define WL_DISCONNECTED 6
#define WIFI_STA 1

class IPAddress {
public:
  String toString() const { return String("192.168.1.50"); }
};

class FakeWiFi {
public:
  // Two modes. Simple (join_ms == 0): status follows [connected]. Realistic
  // (join_ms > 0): like an ESP8266, joining takes join_ms after begin(); a new
  // begin() while joining or joined starts over; after a drop the board rejoins
  // by itself (auto reconnect); out of range it never joins.
  int status() const {
    if (join_ms == 0) return connected ? WL_CONNECTED : WL_DISCONNECTED;
    if (!in_range) { up = false; return WL_DISCONNECTED; }
    if (joining && fake::now_ms - join_start >= join_ms) { joining = false; up = true; }
    return up ? WL_CONNECTED : WL_DISCONNECTED;
  }
  void begin(const char* s, const char* p) {
    begin_calls++; ssid = s ? s : ""; pass = p ? p : "";
    up = false; joining = true; join_start = fake::now_ms;
  }
  void drop() { up = false; joining = auto_reconnect; join_start = fake::now_ms; }
  void mode(int) {}
  void persistent(bool) {}
  void setAutoReconnect(bool on) { auto_reconnect = on; }
  String macAddress() const { return String("AA:BB:CC:DD:EE:FF"); }
  IPAddress localIP() const { return IPAddress(); }

  bool connected = true;
  int begin_calls = 0;
  std::string ssid, pass;

  unsigned long join_ms = 0;
  bool in_range = true;
  bool auto_reconnect = false;
  mutable bool up = false;
  mutable bool joining = false;
  unsigned long join_start = 0;
};
extern FakeWiFi WiFi;

// ---- sockets --------------------------------------------------------------------
namespace fake {
extern int tls_open;            // secure connections open right now
extern uint32_t tls_cost;       // heap one open secure connection uses (0: not modelled)
}

class WiFiClient {
public:
  virtual ~WiFiClient() {}
  void stop() {
    stops++;
    if (open && secure) fake::tls_open--;
    open = false;
  }
  void setTimeout(unsigned long ms) { timeout = ms; }
  bool connected() { return open; }
  // Plain-HTTP time bootstrap (SMETimeHttp). Not exercised by tests (the fake clock
  // is pre-set), but must compile: stub out as "no server reachable".
  bool connect(const char* /*host*/, uint16_t /*port*/) { return false; }
  int  available() { return 0; }
  size_t print(const char*) { return 0; }
  size_t print(const __FlashStringHelper*) { return 0; }
  String readStringUntil(char) { return String(); }
  // A request or an MQTT connect opens the connection (and, if secure, takes heap).
  void openNow() {
    if (!open && secure) fake::tls_open++;
    open = true;
  }
  int stops = 0;
  unsigned long timeout = 0;
  bool open = false;
  bool secure = false;
};

#if defined(ESP8266)
namespace BearSSL {
class X509List { public: explicit X509List(const char*) {} };
class Session {};
}
#endif

class WiFiClientSecure : public WiFiClient {
public:
  WiFiClientSecure() { secure = true; }
  void setInsecure() { insecure = true; }
  void setCACert(const char* pem) { ca = pem; }
#if defined(ESP8266)
  void setTrustAnchors(BearSSL::X509List*) { ca = "anchors"; }
  void setBufferSizes(int, int) {}
  void setSession(BearSSL::Session*) {}
#endif
  bool insecure = false;
  const char* ca = nullptr;
};

// ---- HTTP -----------------------------------------------------------------------
namespace fake {
struct HttpRequest {
  std::string method, url, body;
  std::map<std::string, std::string> headers;
};
struct HttpReply { int code; std::string body; };

extern std::vector<HttpRequest> http_log;
// The reply for a request: by default 200 "{}". Tests set this to answer per URL.
extern std::function<HttpReply(const HttpRequest&)> http_answer;
}

// What getStream() hands to ArduinoJson (a custom reader).
class FakeStream {
public:
  void set(const std::string& s) { _s = s; _i = 0; }
  int read() { return _i < _s.size() ? (unsigned char)_s[_i++] : -1; }
  size_t readBytes(char* b, size_t n) {
    size_t k = 0;
    while (k < n && _i < _s.size()) b[k++] = _s[_i++];
    return k;
  }
private:
  std::string _s;
  size_t _i = 0;
};

class HTTPClient {
public:
  bool begin(WiFiClient& c, const char* url) { _client = &c; _req = fake::HttpRequest(); _req.url = url; return true; }
  void setReuse(bool) {}
  void setTimeout(unsigned long) {}
  void addHeader(const char* k, const String& v) { _req.headers[k] = v.c_str(); }
  int POST(const uint8_t* p, size_t n) { _req.method = "POST"; _req.body.assign((const char*)p, n); return send(); }
  int GET() { _req.method = "GET"; return send(); }
  FakeStream& getStream() { return _stream; }
  void end() {}

private:
  int send() {
    if (_client) _client->openNow();
    fake::http_log.push_back(_req);
    fake::HttpReply r = fake::http_answer ? fake::http_answer(_req) : fake::HttpReply{200, "{}"};
    _stream.set(r.body);
    return r.code;
  }
  fake::HttpRequest _req;
  FakeStream _stream;
  WiFiClient* _client = nullptr;
};
