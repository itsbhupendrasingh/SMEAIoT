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

// ---- analog: NuttyFi32 / ESP32 (the chip's own ADC1 pins) -------------------
#if SME_BOARD_NUTTYFI32

static const uint8_t s_analogPins[] = {
  SME_ANALOG_PIN0, SME_ANALOG_PIN1, SME_ANALOG_PIN2, SME_ANALOG_PIN3
};
static bool s_adcReady = false;

static void adcReady() {
  if (s_adcReady) return;
  analogReadResolution(12);              // raw 0..4095
  s_adcReady = true;
}

bool smeAnalogPresent(uint8_t channel) { return channel < SME_ANALOG_CHANNELS; }

int smeAnalogRaw(uint8_t channel) {
  if (!smeAnalogPresent(channel)) return -1;
  adcReady();
  return analogRead(s_analogPins[channel]);
}

int smeAnalogMilliVolts(uint8_t channel) {
  if (!smeAnalogPresent(channel)) return -1;
  adcReady();
  return (int)analogReadMilliVolts(s_analogPins[channel]);   // calibrated mV (ESP32 core)
}

#endif

// ---- analog: Pico W family and Nano RP2040 Connect (the board's own ADC) -----
#if SME_BOARD_GENERIC

static const uint8_t s_analogPins[] = {
  SME_ANALOG_PIN0, SME_ANALOG_PIN1, SME_ANALOG_PIN2
#ifdef SME_ANALOG_PIN3
  , SME_ANALOG_PIN3
#endif
};
static bool s_adcReady = false;

bool smeAnalogPresent(uint8_t channel) { return channel < SME_ANALOG_CHANNELS; }

int smeAnalogRaw(uint8_t channel) {
  if (!smeAnalogPresent(channel)) return -1;
  if (!s_adcReady) { analogReadResolution(12); s_adcReady = true; }
  return analogRead(s_analogPins[channel]);
}

int smeAnalogMilliVolts(uint8_t channel) {
  int raw = smeAnalogRaw(channel);
  if (raw < 0) return -1;
  return (int)((long)raw * 3300L / 4095L);
}

#endif
