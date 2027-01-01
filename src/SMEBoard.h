#pragma once

// =====================================================
// SME BOARD PIN MAP — same names on NuttyFi 2.0, NuttyFi32, the Pico W family
// and the Arduino Nano RP2040 Connect (their pins: see each section below)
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
//   analog ch 0       A0 (0-3.3 V)           GPIO34 (ADC1, 0-3.3 V)
//   analog ch 1..3    —                      GPIO35, GPIO32, GPIO33 (ADC1)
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

  // Analog: the ESP32's own ADC1 pins (Wi-Fi safe). Wire a sensor to one of these.
  #define SME_ANALOG_PIN0    34      // ADC1_CH6  -> channel 0 (default)
  #define SME_ANALOG_PIN1    35      // ADC1_CH7  -> channel 1
  #define SME_ANALOG_PIN2    32      // ADC1_CH4  -> channel 2
  #define SME_ANALOG_PIN3    33      // ADC1_CH5  -> channel 3
  #define SME_ANALOG_CHANNELS 4
  #define SME_ADC_MAX        4095    // 12-bit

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

#elif defined(ARDUINO_ARCH_RP2040) && !defined(ARDUINO_ARCH_MBED)
// ---------------- Raspberry Pi Pico W / Pico 2 W family ----------------
// Pico W, Pico 2 W, Pimoroni Pico Plus 2W, Galactic / Stellar Unicorn, Badger 2350.
// Pins are the Pico header GPs (GP0..GP28).
  #define SME_BOARD_NUTTYFI32   0
  #define SME_BOARD_NUTTYFI2    0
  #define SME_BOARD_GENERIC     1

  #define SME_LED          LED_BUILTIN   // the on-board LED (on the Wi-Fi chip of the Pico W)
  #define SME_LED_ON       HIGH

  #define SME_PORT_A1        2       // GP2: a single-wire sensor (DS18B20 needs a 4.7k pull-up)
  #define SME_ONEWIRE_PORTS  1

  #define SME_SDA          4       // GP4  I2C0 (Wire)
  #define SME_SCL          5       // GP5

  #define SME_HAS_I2C1       0

  #define SME_GPIO_FREE1     6       // GP6
  #define SME_GPIO_FREE2     7       // GP7
  #define SME_GPIO_FREE3     8       // GP8
  #define SME_GPIO_FREE4     9       // GP9

  #define SME_ANALOG_PIN0    A0      // GP26
  #define SME_ANALOG_PIN1    A1      // GP27
  #define SME_ANALOG_PIN2    A2      // GP28
  #define SME_ANALOG_CHANNELS 3
  #define SME_ADC_MAX        4095    // 12-bit, 0-3.3 V

  // The Pico W has no user button (BOOTSEL is for flashing): wire one from GP15 to GND.
  #ifndef SME_BUTTON
    #define SME_BUTTON       15
  #endif

#elif defined(ARDUINO_ARCH_MBED) && (defined(ARDUINO_NANO_RP2040_CONNECT) || defined(ARDUINO_ARCH_RP2040))
// ---------------- Arduino Nano RP2040 Connect ----------------
// Pins are the Arduino names printed on the board (D2..D13, A0..A7).
  #define SME_BOARD_NUTTYFI32   0
  #define SME_BOARD_NUTTYFI2    0
  #define SME_BOARD_GENERIC     1

  #define SME_LED          LED_BUILTIN   // D13
  #define SME_LED_ON       HIGH

  #define SME_PORT_A1        4       // D4: a single-wire sensor
  #define SME_ONEWIRE_PORTS  1

  #define SME_SDA          PIN_WIRE_SDA   // A4
  #define SME_SCL          PIN_WIRE_SCL   // A5

  #define SME_HAS_I2C1       0

  #define SME_GPIO_FREE1     3       // D3
  #define SME_GPIO_FREE2     5       // D5
  #define SME_GPIO_FREE3     6       // D6
  #define SME_GPIO_FREE4     7       // D7

  #define SME_ANALOG_PIN0    A0      // A0..A3 are on the RP2040 (A4..A7 sit on the NINA chip)
  #define SME_ANALOG_PIN1    A1
  #define SME_ANALOG_PIN2    A2
  #define SME_ANALOG_PIN3    A3
  #define SME_ANALOG_CHANNELS 4
  #define SME_ADC_MAX        4095    // 12-bit, 0-3.3 V

  // No user button on the board: wire one from D2 to GND.
  #ifndef SME_BUTTON
    #define SME_BUTTON       2
  #endif

#else
  #error "SME AIoT: pick a Wi-Fi board in Tools > Board: NuttyFi 2.0 (ESP8266 > NodeMCU 1.0), NuttyFi32 (esp32 > ESP32 Dev Module), another ESP32 / ESP8266, Raspberry Pi Pico W / Pico 2W, or Arduino Nano RP2040 Connect."
#endif

#ifndef SME_BOARD_GENERIC
  #define SME_BOARD_GENERIC 0
#endif

#define SME_LED_OFF   ((SME_LED_ON) == HIGH ? LOW : HIGH)

// The on-board BOOT / FLASH button on NuttyFi 2.0 and NuttyFi32: GPIO0, pressed = LOW.
// Safe to read after start-up (it only matters while the board is powering on).
// Boards without a user button (Pico W, Nano RP2040 Connect) set their own above.
#ifndef SME_BUTTON
  #define SME_BUTTON        0
#endif
#define SME_BUTTON_PRESSED  LOW
#define SME_ONEWIRE   SME_PORT_A1     // first single-wire port, both boards

// ---- internal helpers (sketches: SME.led(), SME.analogRead...()) ----------
void smeLed(bool on);                           // sets the pin up on first use
bool smeLedIsOn();

// channel 0    : NuttyFi 2.0 A0  |  NuttyFi32 / ESP32 GPIO34  |  Pico W GP26  |  Nano RP2040 A0
// channel 1..3 : NuttyFi32 / ESP32 GPIO35/32/33  |  Pico W GP27, GP28  |  Nano RP2040 A1..A3
// -1 if the channel does not exist.
int  smeAnalogRaw(uint8_t channel);             // 0..SME_ADC_MAX
int  smeAnalogMilliVolts(uint8_t channel);      // 0..~3300 mV
bool smeAnalogPresent(uint8_t channel);
