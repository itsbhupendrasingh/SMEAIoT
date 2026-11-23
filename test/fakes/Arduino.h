#pragma once
// Host-side stand-in for the Arduino core, just enough for the SME AIoT SDK to
// compile and run on a computer for the tests. Nothing here ships to a board.

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstdarg>
#include <cmath>
#include <string>
#include <time.h>

typedef uint8_t byte;

// ---- String -----------------------------------------------------------------
class String {
public:
  String() {}
  String(const char* s) { if (s) _s = s; }
  String(const std::string& s) : _s(s) {}
  String(char c) : _s(1, c) {}
  explicit String(int v) : _s(std::to_string(v)) {}
  explicit String(long v) : _s(std::to_string(v)) {}
  explicit String(unsigned long v) : _s(std::to_string(v)) {}

  String& operator=(const char* s) { _s = s ? s : ""; return *this; }

  const char* c_str() const { return _s.c_str(); }
  unsigned int length() const { return (unsigned int)_s.size(); }
  bool startsWith(const char* p) const { return p && _s.rfind(p, 0) == 0; }
  bool concat(const char* s) { if (s) _s += s; return true; }
  bool concat(const String& s) { _s += s._s; return true; }
  String& operator+=(const char* s) { concat(s); return *this; }
  String& operator+=(const String& s) { concat(s); return *this; }

  long toInt() const { return std::strtol(_s.c_str(), nullptr, 10); }
  float toFloat() const { return std::strtof(_s.c_str(), nullptr); }

  bool operator==(const char* o) const { return _s == (o ? o : ""); }
  bool operator==(const String& o) const { return _s == o._s; }
  bool operator!=(const char* o) const { return !(*this == o); }

  friend String operator+(const String& a, const char* b) { String r(a); r.concat(b); return r; }
  friend String operator+(const String& a, const String& b) { String r(a); r.concat(b); return r; }
  friend String operator+(const char* a, const String& b) { String r(a); r.concat(b); return r; }

  const std::string& str() const { return _s; }

private:
  std::string _s;
};

// Strings kept in flash on a board; here just text with the same type rules.
class __FlashStringHelper;
#define F(x) (reinterpret_cast<const __FlashStringHelper*>(x))

// ---- time -------------------------------------------------------------------
namespace fake {
extern unsigned long now_ms;     // what millis() returns
extern time_t        epoch;      // what time() returns
extern int           config_time_calls;
}
inline unsigned long millis() { return fake::now_ms; }
inline void delay(unsigned long) {}
inline void yield() {}

time_t sme_fake_time(time_t* t);
#define time(x) sme_fake_time(x)
void configTime(long gmtOffset, int daylight, const char* s1, const char* s2 = nullptr,
                const char* s3 = nullptr);

// Windows MinGW host stub so the test suite compiles here (test-only, not firmware).
#if defined(_WIN32)
  #include <sys/time.h>
  inline int settimeofday(const struct timeval* tv, const void*) {
    if (tv) fake::epoch = (time_t)tv->tv_sec;
    return 0;
  }
#endif

// ---- Print / Serial (output is collected so tests can check the log) -------------
class Print {
public:
  virtual ~Print() {}
  template <typename T> void print(const T& v) { add(v); }
  template <typename T> void println(const T& v) { add(v); out += "\n"; }
  void println() { out += "\n"; }
  void printf(const char* fmt, ...) {
    char b[512];
    va_list a; va_start(a, fmt); vsnprintf(b, sizeof(b), fmt, a); va_end(a);
    out += b;
  }
  std::string out;

private:
  void add(const char* s) { out += s ? s : ""; }
  void add(const __FlashStringHelper* s) { out += s ? reinterpret_cast<const char*>(s) : ""; }
  void add(char* s) { out += s ? s : ""; }
  void add(const String& s) { out += s.c_str(); }
  void add(int v) { out += std::to_string(v); }
  void add(long v) { out += std::to_string(v); }
  void add(unsigned v) { out += std::to_string(v); }
  void add(unsigned long v) { out += std::to_string(v); }
  void add(double v) { out += std::to_string(v); }
};

class FakeSerial : public Print {
public:
  void begin(unsigned long) {}
  // Typed in the Serial Monitor: tests put text in [in].
  int available() const { return (int)(in.size() - in_pos); }
  int read() { return in_pos < in.size() ? (unsigned char)in[in_pos++] : -1; }
  void type(const std::string& s) { in += s; }
  std::string in;
  size_t in_pos = 0;
};
extern FakeSerial Serial;

// ---- GPIO used by the examples ----------------------------------------------
#if defined(ESP8266)   // "ESP32 Dev Module" defines no LED_BUILTIN
#define LED_BUILTIN 2
#endif
#define OUTPUT 1
#define INPUT 0
#ifndef INPUT_PULLUP
#define INPUT_PULLUP 2
#endif
#define LOW 0
#define HIGH 1
#define A0 17
inline void pinMode(int, int) {}
namespace fake { extern int gpio[64]; extern int analog_value; }
inline void digitalWrite(int p, int v) { fake::gpio[p & 63] = v; }
inline int digitalRead(int p) { return fake::gpio[p & 63]; }
inline int analogRead(int) { return fake::analog_value; }
inline void delayMicroseconds(unsigned int us) { fake::now_ms += (us + 999) / 1000; }
inline long random(long lo, long hi) { return hi > lo ? lo + std::rand() % (hi - lo) : lo; }
inline void randomSeed(unsigned long s) { std::srand((unsigned)s); }

// ---- ESP ----------------------------------------------------------------------
namespace fake { extern int tls_open; extern uint32_t tls_cost; }
class FakeESP {
public:
  // Free heap, less what open secure connections use (when modelled).
  uint32_t getFreeHeap() const {
    uint32_t used = fake::tls_cost * (uint32_t)(fake::tls_open > 0 ? fake::tls_open : 0);
    return used >= free_heap ? 0 : free_heap - used;
  }
  uint32_t free_heap = 40000;
};
extern FakeESP ESP;
