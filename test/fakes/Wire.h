#pragma once
// Host-side TwoWire for the tests, with up to two pretend ADS1115s.
// A test sets which addresses answer and the voltage on each input.

#include "Arduino.h"
#include <map>
#include <vector>

namespace fake {
struct Ads {
  uint16_t config = 0;
  int16_t  counts[4] = {0, 0, 0, 0};   // conversion result per AINx
  uint8_t  reg = 0;
};
inline std::map<uint8_t, Ads> ads;      // address -> chip (absent = no ACK)
inline int wire1_begins = 0;
inline int ads_freeze = 0;               // 1 = conversion never finishes
}

class TwoWire {
public:
  bool begin() { return true; }
  bool begin(int, int) { return true; }
  bool begin(int, int, uint32_t) { fake::wire1_begins++; return true; }
  void beginTransmission(uint8_t a) { _addr = a; _tx.clear(); }
  size_t write(uint8_t b) { _tx.push_back(b); return 1; }
  uint8_t endTransmission() {
    auto it = fake::ads.find(_addr);
    if (it == fake::ads.end()) return 2;            // NACK
    fake::Ads& c = it->second;
    if (!_tx.empty()) c.reg = _tx[0];
    if (_tx.size() == 3 && c.reg == 0x01) c.config = (uint16_t)((_tx[1] << 8) | _tx[2]);
    return 0;
  }
  int requestFrom(int a, int n) {
    _rx.clear();
    auto it = fake::ads.find((uint8_t)a);
    if (it == fake::ads.end()) return 0;
    fake::Ads& c = it->second;
    uint16_t v;
    if (c.reg == 0x01) v = fake::ads_freeze ? (uint16_t)(c.config & 0x7FFF) : (uint16_t)(c.config | 0x8000);
    else v = (uint16_t)c.counts[((c.config >> 12) & 0x07) - 4];
    _rx.push_back((uint8_t)(v >> 8)); _rx.push_back((uint8_t)(v & 0xFF));
    _rx_pos = 0;
    return n;
  }
  int read() { return _rx_pos < _rx.size() ? _rx[_rx_pos++] : -1; }
private:
  uint8_t _addr = 0;
  std::vector<uint8_t> _tx, _rx;
  size_t _rx_pos = 0;
};

inline TwoWire Wire;
inline TwoWire Wire1;
