#pragma once

// =====================================================
// SME BOARD PIN MAP — same names on NuttyFi 2.0 and NuttyFi32
// =====================================================
// Use these names in sketches; the SDK picks the right GPIO for the
// board selected in Tools > Board:
//   NuttyFi 2.0 -> ESP8266 > "NodeMCU 1.0 (ESP-12E Module)"
//   NuttyFi32   -> esp32   > "ESP32 Dev Module"
//
//   Name              NuttyFi 2.0            NuttyFi32
//   ----------------  ---------------------  -----------------------------
//   SME_LED           GPIO2 (D4), on = LOW   GPIO13, on = HIGH
//   SME_BUTTON        GPIO0 (FLASH button)   GPIO0 (BOOT button), pressed = LOW
//   SME_ONEWIRE       GPIO4 (D2)             GPIO4  (PORT-A1)
//   SME_PORT_A1..A5   A1 = GPIO4 only        GPIO4, 5, 25, 18, 14
//   SME_SDA / SME_SCL GPIO4 / GPIO5 (D2/D1)  GPIO21 / GPIO22 (PORT-D1..D6)
//   SME_SDA1 / SCL1   —                      GPIO26 / GPIO27 (2 x ADS1115,
//                                            onboard only: keep free)
//   SME_GPIO_FREE1..4 GPIO14/12/13/15        GPIO16 / 17 / 19 / 23
//                     (D5/D6/D7/D8)          (general purpose, not on a port)
//   analog ch 0       A0 (0-3.3 V)           PORT-B1 (ADS1115 #1 A0)
//   analog ch 1..7    —                      PORT-B2..B8
//
// In sketches use SME.led(on) and SME.analogReadMilliVolts(ch).
// SME_BOARD_NAME ("NuttyFi2.0" / "NuttyFi32") comes from SMEConfig.h.
//
// If a board revision is wired differently, change the numbers HERE.
// (A #define in the sketch does not reach SME.led() / SME.analogRead...():
//  the library .cpp files are compiled separately.)
// =====================================================

#include <Arduino.h>

#if defined(ESP32)
// ---------------- NuttyFi32 ----------------
  #define SME_BOARD_NUTTYFI32   1
  #define SME_BOARD_NUTTYFI2    0

  #define SME_LED          13      // NuttyFi32 GPIO13, 1k series
  #define SME_LED_ON       HIGH

  #define SME_PORT_A1        4       // NuttyFi32 GPIO4   single-wire, 4.7k pull-up
  #define SME_PORT_A2        5       // NuttyFi32 GPIO5
  #define SME_PORT_A3        25      // NuttyFi32 GPIO25
  #define SME_PORT_A4        18      // NuttyFi32 GPIO18
  #define SME_PORT_A5        14      // NuttyFi32 GPIO14
  #define SME_ONEWIRE_PORTS  5

  #define SME_SDA          21      // NuttyFi32 GPIO21  I2C bus 0 (PORT-D)
  #define SME_SCL          22      // NuttyFi32 GPIO22

  #define SME_HAS_I2C1       1
  #define SME_SDA1           26      // NuttyFi32 GPIO26  I2C bus 1 (ADS1115 only)
  #define SME_SCL1           27      // NuttyFi32 GPIO27
  #define SME_ADS1_ADDR    0x48    // ADS1115 #1: PORT-B1..B4
  #define SME_ADS2_ADDR    0x49    // ADS1115 #2: PORT-B5..B8

  // Spare GPIOs for relays, buttons, PWM (not used by any port)
  #define SME_GPIO_FREE1     16      // NuttyFi32 GPIO16
  #define SME_GPIO_FREE2     17      // NuttyFi32 GPIO17
  #define SME_GPIO_FREE3     19      // NuttyFi32 GPIO19
  #define SME_GPIO_FREE4     23      // NuttyFi32 GPIO23

  #define SME_ANALOG_CHANNELS 8      // PORT-B1..B8
  #define SME_ADC_MAX        32767   // ADS1115 counts at +/-4.096 V range

#elif defined(ESP8266)
// ---------------- NuttyFi 2.0 ----------------
  #define SME_BOARD_NUTTYFI32   0
  #define SME_BOARD_NUTTYFI2    1

  #define SME_LED          2       // NuttyFi 2.0 GPIO2 (D4)
  #define SME_LED_ON       LOW

  #define SME_PORT_A1        4       // NuttyFi 2.0 GPIO4 (D2)
  #define SME_ONEWIRE_PORTS  1

  // NodeMCU default I2C. SDA shares GPIO4 with SME_ONEWIRE: use one or the other.
  #define SME_SDA          4       // NuttyFi 2.0 GPIO4 (D2)
  #define SME_SCL          5       // NuttyFi 2.0 GPIO5 (D1)

  #define SME_HAS_I2C1       0

  // Spare GPIOs for relays, buttons, PWM
  #define SME_GPIO_FREE1     14      // NuttyFi 2.0 GPIO14 (D5)
  #define SME_GPIO_FREE2     12      // NuttyFi 2.0 GPIO12 (D6)
  #define SME_GPIO_FREE3     13      // NuttyFi 2.0 GPIO13 (D7)
  #define SME_GPIO_FREE4     15      // NuttyFi 2.0 GPIO15 (D8, must be LOW at boot)

  #define SME_ANALOG_PIN     A0
  #define SME_ANALOG_CHANNELS 1
  #define SME_ADC_MAX        1023    // 10-bit

#else
  #error "SME AIoT: select NuttyFi 2.0 (ESP8266 > NodeMCU 1.0) or NuttyFi32 (esp32 > ESP32 Dev Module) in Tools > Board."
#endif

#define SME_LED_OFF   ((SME_LED_ON) == HIGH ? LOW : HIGH)

// The on-board BOOT / FLASH button, on both boards: GPIO0, pressed = LOW.
// Safe to read after start-up (it only matters while the board is powering on).
#define SME_BUTTON          0
#define SME_BUTTON_PRESSED  LOW
#define SME_ONEWIRE   SME_PORT_A1     // first single-wire port, both boards

// ---- internal helpers (sketches: SME.led(), SME.analogRead...()) ----------
void smeLed(bool on);                           // sets the pin up on first use
bool smeLedIsOn();

// channel 0    : NuttyFi 2.0 A0  |  NuttyFi32 PORT-B1
// channel 1..7 : NuttyFi32 PORT-B2..B8 only
// -1 if the channel does not exist or the ADS1115 does not answer.
int  smeAnalogRaw(uint8_t channel);             // 0..SME_ADC_MAX
int  smeAnalogMilliVolts(uint8_t channel);      // 0..~3300 mV
bool smeAnalogPresent(uint8_t channel);
