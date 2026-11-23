#pragma once

#include <Arduino.h>
#include "../SMEConfig.h"

// Token bucket. The bucket holds up to `burst` tokens and refills `perSec`
// tokens every second. take() spends one when available. This bounds how often
// the device talks to the server no matter how fast the sketch calls publish().
class SMERateLimiter {
public:
  void begin(uint8_t burst = SME_RATE_BURST, uint8_t perSec = SME_RATE_PER_SEC) {
    _burst   = burst ? burst : 1;
    _perSec  = perSec ? perSec : 1;
    _tokens  = _burst;
    _last    = millis();
  }

  bool take() {
    refill();
    if (_tokens == 0) return false;
    _tokens--;
    return true;
  }

private:
  void refill() {
    unsigned long now = millis();
    unsigned long elapsed = now - _last;          // rollover safe (unsigned math)
    if (elapsed < 1000UL / _perSec) return;

    unsigned long gained = (elapsed * _perSec) / 1000UL;
    if (gained == 0) return;

    unsigned int t = _tokens + gained;
    _tokens = t > _burst ? _burst : (uint8_t)t;
    _last   = now;
  }

  uint8_t       _burst  = SME_RATE_BURST;
  uint8_t       _perSec = SME_RATE_PER_SEC;
  uint8_t       _tokens = SME_RATE_BURST;
  unsigned long _last   = 0;
};
