#pragma once

#include <Arduino.h>
#include <ArduinoJson.h>
#include <stdlib.h>

// Value handed to an SME_LISTEN handler when the dashboard writes a pin. The
// wire carries text, so the handler decides how to read it. In a handler it is
// called data, payload or param (all the same value):
//
//   payload.toInt()  toLong()  toUInt()  toByte()  toChar()
//   payload.toFloat()  toDouble()  toBool()  toString()
//   param.asInt()  asLong()  asFloat()  asDouble()  asString()
//   payload.isEmpty()  isInt()  isFloat()  isBool()
//   auto json = payload.toJSON();  int temp = json["temp"];
class SMEData {
public:
  SMEData() {}
  explicit SMEData(const String& v) : _v(v) {}

  int     toInt()    const { return _v.toInt(); }
  float   toFloat()  const { return _v.toFloat(); }
  bool    toBool()   const { return _v == "1" || _v == "true" || _v.toFloat() != 0.0f; }
  String  toString() const { return _v; }
  const char* c_str() const { return _v.c_str(); }
  bool    isEmpty()  const { return _v.length() == 0; }

  long          toLong()   const { return _v.toInt(); }
  unsigned int  toUInt()   const { long n = _v.toInt(); return n < 0 ? 0u : (unsigned int)n; }
  byte          toByte()   const { long n = _v.toInt(); return (byte)(n < 0 ? 0 : (n > 255 ? 255 : n)); }
  char          toChar()   const { return _v.length() > 0 ? _v.c_str()[0] : '\0'; }
  double        toDouble() const { return strtod(_v.c_str(), nullptr); }

  // Blynk-style names, the same as the to...() ones.
  int     asInt()    const { return toInt(); }
  long    asLong()   const { return toLong(); }
  float   asFloat()  const { return toFloat(); }
  double  asDouble() const { return toDouble(); }
  String  asString() const { return toString(); }

  // A whole number: "42", "-7", "+3".
  bool isInt() const {
    const char* s = _v.c_str();
    if (*s == '+' || *s == '-') s++;
    if (!*s) return false;
    for (; *s; s++) if (*s < '0' || *s > '9') return false;
    return true;
  }

  // Any number: "42", "23.75", "-0.5", ".5", "1e3" (not "inf", "nan" or hex).
  bool isFloat() const {
    const char* s = _v.c_str();
    if (*s == '+' || *s == '-') s++;
    int digits = 0;
    while (*s >= '0' && *s <= '9') { s++; digits++; }
    if (*s == '.') { s++; while (*s >= '0' && *s <= '9') { s++; digits++; } }
    if (digits == 0) return false;
    if (*s == 'e' || *s == 'E') {
      s++;
      if (*s == '+' || *s == '-') s++;
      if (*s < '0' || *s > '9') return false;
      while (*s >= '0' && *s <= '9') s++;
    }
    return *s == '\0';
  }

  // A switch value: "0", "1", "true" or "false" (any case).
  bool isBool() const {
    if (_v == "0" || _v == "1") return true;
    return eqNoCase("true") || eqNoCase("false");
  }

  // The value read as JSON, e.g. {"temp":27,"hum":60}. Not JSON: empty, so
  // json["temp"] gives 0.
  JsonDocument toJSON() const {
    JsonDocument doc;
    if (deserializeJson(doc, _v.c_str())) doc.clear();
    return doc;
  }

private:
  bool eqNoCase(const char* w) const {
    const char* s = _v.c_str();
    for (; *s && *w; s++, w++) {
      char c = *s;
      if (c >= 'A' && c <= 'Z') c = (char)(c - 'A' + 'a');
      if (c != *w) return false;
    }
    return *s == '\0' && *w == '\0';
  }

  String _v;
};

typedef void (*SMECallback)(const SMEData& data);

// How a tracked pin value is held until the next flush.
enum SMEValueType : uint8_t {
  SME_VAL_NONE = 0,
  SME_VAL_INT,
  SME_VAL_FLOAT,
  SME_VAL_STRING
};
