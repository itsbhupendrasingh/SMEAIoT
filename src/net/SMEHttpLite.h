#pragma once

// A small HTTP/1.1 client with the part of the ESP HTTPClient API the SDK uses
// (begin, setReuse, setTimeout, addHeader, POST, GET, getStream, end). It is the
// HTTPClient on boards whose core has none (Arduino Nano RP2040 Connect: the NINA
// chip does TLS, this speaks HTTP over that socket).
//
// - Keeps the connection open between requests when setReuse(true) and the
//   server agrees, so polling does not redo the TLS handshake.
// - Reads bodies sent with Content-Length, chunked, or up to the server closing.
// - Never waits longer than setTimeout() for the server.
//
// TClient: any socket with connect(host, port), connected(), write(buf, n),
// available(), read() and stop().

#include <Arduino.h>
#include <string.h>
#include <stdlib.h>

#ifndef SME_HTTPLITE_HEADERS
  #define SME_HTTPLITE_HEADERS 384      // room for the request headers the SDK adds
#endif

// Same numbers as the ESP HTTPClient, so logs read the same on every board.
#define SME_HTTPC_ERROR_CONNECTION_REFUSED  (-1)
#define SME_HTTPC_ERROR_SEND_HEADER_FAILED  (-2)
#define SME_HTTPC_ERROR_SEND_PAYLOAD_FAILED (-3)
#define SME_HTTPC_ERROR_NOT_CONNECTED       (-4)
#define SME_HTTPC_ERROR_CONNECTION_LOST     (-5)
#define SME_HTTPC_ERROR_READ_TIMEOUT        (-11)

template <typename TClient>
class SMEHttpLiteT {
public:
  // The response body, read straight from the socket. ArduinoJson reads it
  // through read() / readBytes() like any stream.
  class Body {
  public:
    int read() {
      if (!_owner) return -1;
      return _owner->bodyByte();
    }
    size_t readBytes(char* buf, size_t n) {
      size_t k = 0;
      while (k < n) {
        int c = read();
        if (c < 0) break;
        buf[k++] = (char)c;
      }
      return k;
    }
  private:
    friend class SMEHttpLiteT;
    SMEHttpLiteT* _owner = nullptr;
  };

  bool begin(TClient& client, const char* url) {
    _client = &client;
    _hdrLen = 0;
    _hdr[0] = '\0';
    _body._owner = this;
    _bodyMode = BODY_NONE;
    return parseUrl(url);
  }

  void setReuse(bool reuse) { _reuse = reuse; }
  void setTimeout(unsigned long ms) { _timeout = ms; }

  void addHeader(const char* name, const String& value) { addHeader(name, value.c_str()); }
  void addHeader(const char* name, const char* value) {
    int n = snprintf(_hdr + _hdrLen, sizeof(_hdr) - _hdrLen, "%s: %s\r\n", name, value ? value : "");
    if (n > 0 && _hdrLen + (size_t)n < sizeof(_hdr)) _hdrLen += (size_t)n;
    else _hdr[_hdrLen] = '\0';             // did not fit: dropped, request still goes
  }

  int POST(const uint8_t* payload, size_t len) { return request("POST", payload, len); }
  int POST(const char* payload)                { return request("POST", (const uint8_t*)payload, strlen(payload)); }
  int GET()                                    { return request("GET", nullptr, 0); }

  Body& getStream() { return _body; }

  // Done with this request. With reuse, the rest of the body is read off first
  // so the next request starts on a clean connection; otherwise the socket closes.
  void end() {
    if (!_client) return;
    if (_reuse && _keepOpen && _bodyMode != BODY_NONE) {
      unsigned long t0 = millis();
      while (_bodyMode != BODY_DONE && millis() - t0 < _timeout) {
        if (bodyByte() < 0 && _bodyMode != BODY_DONE) break;
      }
    }
    if (!_reuse || !_keepOpen || _bodyMode == BODY_CLOSE || _bodyMode == BODY_BROKEN) _client->stop();
    _bodyMode = BODY_NONE;
  }

  // For tests and logs.
  const char* host() const { return _host; }
  uint16_t    port() const { return _port; }
  const char* path() const { return _path; }

private:
  enum BodyMode { BODY_NONE, BODY_LENGTH, BODY_CHUNKED, BODY_CLOSE, BODY_DONE, BODY_BROKEN };

  bool parseUrl(const char* url) {
    if (!url) return false;
    const char* p = url;
    _port = 80;
    if (strncmp(p, "https://", 8) == 0) { p += 8; _port = 443; }
    else if (strncmp(p, "http://", 7) == 0) { p += 7; }
    size_t i = 0;
    while (*p && *p != '/' && *p != ':' && i < sizeof(_host) - 1) _host[i++] = *p++;
    _host[i] = '\0';
    if (*p == ':') { p++; _port = (uint16_t)atoi(p); while (*p && *p != '/') p++; }
    strncpy(_path, *p ? p : "/", sizeof(_path) - 1);
    _path[sizeof(_path) - 1] = '\0';
    return i > 0 && _port > 0;
  }

  int request(const char* method, const uint8_t* payload, size_t len) {
    if (!_client || !_host[0]) return SME_HTTPC_ERROR_NOT_CONNECTED;
    _bodyMode = BODY_NONE;

    if (!_client->connected()) {
      _client->stop();
      if (!_client->connect(_host, _port)) return SME_HTTPC_ERROR_CONNECTION_REFUSED;
    }

    char head[SME_HTTPLITE_HEADERS + 256];
    int n = snprintf(head, sizeof(head),
                     "%s %s HTTP/1.1\r\nHost: %s\r\nUser-Agent: SMEIoT\r\nConnection: %s\r\n%sContent-Length: %u\r\n\r\n",
                     method, _path, _host, _reuse ? "keep-alive" : "close", _hdr, (unsigned)len);
    if (n <= 0 || (size_t)n >= sizeof(head)) return SME_HTTPC_ERROR_SEND_HEADER_FAILED;
    if (_client->write((const uint8_t*)head, (size_t)n) != (size_t)n) {
      _client->stop();
      return SME_HTTPC_ERROR_SEND_HEADER_FAILED;
    }
    if (len && _client->write(payload, len) != len) {
      _client->stop();
      return SME_HTTPC_ERROR_SEND_PAYLOAD_FAILED;
    }
    return readHead();
  }

  // Status line + headers. Returns the status code, or an error below 0.
  int readHead() {
    char line[160];
    int got = readLine(line, sizeof(line));
    if (got < 0) { _client->stop(); return got; }
    // "HTTP/1.1 200 OK"
    const char* sp = strchr(line, ' ');
    if (strncmp(line, "HTTP/", 5) != 0 || !sp) { _client->stop(); return SME_HTTPC_ERROR_CONNECTION_LOST; }
    int code = atoi(sp + 1);

    long length = -1;
    bool chunked = false;
    _keepOpen = _reuse;
    for (;;) {
      got = readLine(line, sizeof(line));
      if (got < 0) { _client->stop(); return got; }
      if (got == 0) break;                          // blank line: end of headers
      if (startsWithNoCase(line, "content-length:")) length = atol(skipSpace(line + 15));
      else if (startsWithNoCase(line, "transfer-encoding:") && containsNoCase(line + 18, "chunked")) chunked = true;
      else if (startsWithNoCase(line, "connection:") && containsNoCase(line + 11, "close")) _keepOpen = false;
    }

    _left = 0;
    if (chunked)            { _bodyMode = BODY_CHUNKED; _left = 0; }
    else if (length >= 0)   { _bodyMode = length > 0 ? BODY_LENGTH : BODY_DONE; _left = length; }
    else if (code == 204 || code == 304) _bodyMode = BODY_DONE;
    else                    { _bodyMode = BODY_CLOSE; _keepOpen = false; }
    return code;
  }

  // Next body byte, -1 at the end (or on a timeout: then the connection is dropped).
  int bodyByte() {
    switch (_bodyMode) {
      case BODY_LENGTH: {
        if (_left <= 0) { _bodyMode = BODY_DONE; return -1; }
        int c = readByte();
        if (c < 0) { _bodyMode = BODY_BROKEN; return -1; }
        if (--_left == 0) _bodyMode = BODY_DONE;
        return c;
      }
      case BODY_CHUNKED: {
        if (_left == 0) {
          char line[24];
          if (readLine(line, sizeof(line)) < 0) { _bodyMode = BODY_BROKEN; return -1; }
          if (line[0] == '\0' && readLine(line, sizeof(line)) < 0) { _bodyMode = BODY_BROKEN; return -1; }  // CRLF after a chunk
          _left = strtol(line, nullptr, 16);
          if (_left <= 0) {                          // last chunk: skip any trailers
            char t[80];
            int r;
            while ((r = readLine(t, sizeof(t))) > 0) {}
            _bodyMode = r < 0 ? BODY_BROKEN : BODY_DONE;
            return -1;
          }
        }
        int c = readByte();
        if (c < 0) { _bodyMode = BODY_BROKEN; return -1; }
        _left--;
        return c;
      }
      case BODY_CLOSE: {
        int c = readByte();
        if (c < 0) _bodyMode = BODY_DONE;
        return c;
      }
      default:
        return -1;
    }
  }

  // One byte, waiting up to the timeout. -1 when the server closed or went quiet.
  int readByte() {
    unsigned long t0 = millis();
    for (;;) {
      if (_client->available() > 0) return _client->read();
      if (!_client->connected()) return -1;
      if (millis() - t0 >= _timeout) return -1;
      delay(1);
    }
  }

  // One line without the CRLF. Returns its length, or SME_HTTPC_ERROR_READ_TIMEOUT.
  int readLine(char* out, size_t cap) {
    size_t n = 0;
    for (;;) {
      int c = readByte();
      if (c < 0) { out[n] = '\0'; return SME_HTTPC_ERROR_READ_TIMEOUT; }
      if (c == '\n') break;
      if (c == '\r') continue;
      if (n < cap - 1) out[n++] = (char)c;           // over-long line: the rest is dropped
    }
    out[n] = '\0';
    return (int)n;
  }

  static const char* skipSpace(const char* s) { while (*s == ' ' || *s == '\t') s++; return s; }
  static char lower(char c) { return (c >= 'A' && c <= 'Z') ? (char)(c + 32) : c; }
  static bool startsWithNoCase(const char* s, const char* pre) {
    while (*pre) { if (lower(*s++) != *pre++) return false; }
    return true;
  }
  static bool containsNoCase(const char* s, const char* word) {
    size_t w = strlen(word);
    for (; *s; s++) {
      size_t i = 0;
      while (i < w && s[i] && lower(s[i]) == word[i]) i++;
      if (i == w) return true;
    }
    return false;
  }

  TClient*      _client = nullptr;
  char          _host[80] = {0};
  char          _path[160] = {0};
  uint16_t      _port = 443;
  char          _hdr[SME_HTTPLITE_HEADERS] = {0};
  size_t        _hdrLen = 0;
  bool          _reuse = false;
  bool          _keepOpen = false;
  unsigned long _timeout = 5000;
  BodyMode      _bodyMode = BODY_NONE;
  long          _left = 0;
  Body          _body;
};
