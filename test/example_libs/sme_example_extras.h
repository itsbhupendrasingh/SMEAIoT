#pragma once
// Arduino functions the example sketches use that the core stand-in (fakes/Arduino.h) has not got.
#include <cmath>
#include "Arduino.h"
#ifndef INPUT_PULLUP
#define INPUT_PULLUP 2
#endif
inline void analogWrite(int p, int v) { fake::gpio[p & 63] = v; }
inline void analogWriteRange(int) {}
inline unsigned long pulseIn(int, int, unsigned long = 1000000UL) { return 580; }
template <class T, class L, class H> T constrain(T x, L lo, H hi) { return x < lo ? lo : (x > hi ? hi : x); }
inline long map(long x, long a, long b, long c, long d) { return (x - a) * (d - c) / (b - a) + c; }
using std::isnan;
inline unsigned long micros() { return fake::now_ms * 1000UL; }
inline void randomSeed(unsigned long s) { std::srand((unsigned)s); }
