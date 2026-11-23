#include "SMEBoard.h"
#include "SMEConfig.h"
#include "internal/SMELog.h"

#if SME_BOARD_NUTTYFI32
  #include <Wire.h>
#endif

// ---- status LED ---------------------------------------------------------------
static bool s_ledOn    = false;
static bool s_ledReady = false;

void smeLed(bool on) {
  if (!s_ledReady) { pinMode(SME_LED, OUTPUT); s_ledReady = true; }
  s_ledOn = on;
  digitalWrite(SME_LED, on ? SME_LED_ON : SME_LED_OFF);
}

bool smeLedIsOn() { return s_ledOn; }

// ---- analog: NuttyFi 2.0 (A0) -----------------------------------------------
#if SME_BOARD_NUTTYFI2

bool smeAnalogPresent(uint8_t channel) { return channel == 0; }

int smeAnalogRaw(uint8_t channel) {
  if (channel != 0) return -1;
  return analogRead(SME_ANALOG_PIN);
}

int smeAnalogMilliVolts(uint8_t channel) {
  int raw = smeAnalogRaw(channel);
  if (raw < 0) return -1;
  return (int)((long)raw * 3300L / 1023L);
}

#endif

// ---- analog: NuttyFi32 (2 x ADS1115 on I2C bus 1) ---------------------------
#if SME_BOARD_NUTTYFI32

static bool s_adsBegun = false;
static bool s_adsFound[2] = {false, false};
static const uint8_t s_adsAddr[2] = {SME_ADS1_ADDR, SME_ADS2_ADDR};

static bool adsWrite16(uint8_t addr, uint8_t reg, uint16_t v) {
  Wire1.beginTransmission(addr);
  Wire1.write(reg);
  Wire1.write((uint8_t)(v >> 8));
  Wire1.write((uint8_t)(v & 0xFF));
  return Wire1.endTransmission() == 0;
}

static bool adsRead16(uint8_t addr, uint8_t reg, uint16_t& v) {
  Wire1.beginTransmission(addr);
  Wire1.write(reg);
  if (Wire1.endTransmission() != 0) return false;
  if (Wire1.requestFrom((int)addr, 2) != 2) return false;
  uint16_t hi = (uint16_t)Wire1.read();
  uint16_t lo = (uint16_t)Wire1.read();
  v = (uint16_t)((hi << 8) | lo);
  return true;
}

// Starts I2C bus 1 and looks for both ADS1115s, once.
static void adsBegin() {
  if (s_adsBegun) return;
  Wire1.begin(SME_SDA1, SME_SCL1, 400000);
  s_adsBegun = true;
  for (uint8_t i = 0; i < 2; i++) {
    Wire1.beginTransmission(s_adsAddr[i]);
    s_adsFound[i] = (Wire1.endTransmission() == 0);
  }
  SME_LOGF("[SME] ADS1115 0x%02X %s, 0x%02X %s\n",
           SME_ADS1_ADDR, s_adsFound[0] ? "found" : "missing",
           SME_ADS2_ADDR, s_adsFound[1] ? "found" : "missing");
}

bool smeAnalogPresent(uint8_t channel) {
  if (channel >= SME_ANALOG_CHANNELS) return false;
  adsBegin();
  return s_adsFound[channel / 4];
}

// Single-shot read, about 1.2 ms at 860 samples/s.
int smeAnalogRaw(uint8_t channel) {
  if (!smeAnalogPresent(channel)) return -1;

  uint8_t addr = s_adsAddr[channel / 4];
  uint8_t mux  = (uint8_t)(0x04 | (channel % 4));   // AINx vs GND

  uint16_t cfg = (uint16_t)(0x8000                  // start a conversion
               | ((uint16_t)mux << 12)
               | (0x01 << 9)                        // PGA +/-4.096 V (0.125 mV / count)
               | (0x01 << 8)                        // single-shot
               | (0x07 << 5)                        // 860 SPS
               | 0x03);                             // comparator off

  if (!adsWrite16(addr, 0x01, cfg)) return -1;

  unsigned long t0 = millis();
  uint16_t status = 0;
  do {
    delayMicroseconds(300);
    if (!adsRead16(addr, 0x01, status)) return -1;
    if (millis() - t0 > 10) return -1;              // ADS1115 not answering
  } while ((status & 0x8000) == 0);

  uint16_t raw = 0;
  if (!adsRead16(addr, 0x00, raw)) return -1;

  int16_t counts = (int16_t)raw;
  return counts < 0 ? 0 : counts;                   // single-ended: clamp tiny negatives
}

int smeAnalogMilliVolts(uint8_t channel) {
  int raw = smeAnalogRaw(channel);
  if (raw < 0) return -1;
  return (int)((long)raw * 4096L / 32768L);         // 0.125 mV per count
}

#endif
