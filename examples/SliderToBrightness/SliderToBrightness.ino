/*
 * SME AIoT - Slider To Brightness
 * ----------------------------------------------------------------------
 * BOARDS: NuttyFi 2.0 / NuttyFi32 / any ESP8266 board / ESP32 compatible board
 *         (PWM on ESP32 needs Arduino-ESP32 core 3.x)
 * ----------------------------------------------------------------------
 * Guide & more examples: https://www.nuttyengineer.com/docs/examples/sdk-examples/
 *
 * Move a Slider in the app to dim an LED (PWM).
 *
 *   App widget: Slider on TP3 (0 to 100)
 *   Wiring:     LED (+ ~220 ohm resistor) from SME_GPIO_FREE1 to GND.
 *               NuttyFi 2.0 = GPIO14 (D5),  NuttyFi32 = GPIO16.
 *
 * Board: Tools > Board >
 *   NuttyFi 2.0 : ESP8266 > "NodeMCU 1.0 (ESP-12E Module)"
 *   NuttyFi32   : esp32   > "ESP32 Dev Module"
 * Serial Monitor: 115200 baud.
 *
 * Fill in the five values below from your device in the SME AIoT app.
 */

#define SME_PRINT Serial          // SME AIoT logo + status in Serial Monitor

#define DASHBOARD_ID     "PROJ-XXXXXXXX"
#define DEVICE_TOKEN     "SME-XXXX-XXXX-XXXX"
#define FIRMWARE_VERSION "0.0.1"

#define WIFI_SSID        "Your_WiFi"
#define WIFI_PASSWORD    "Your_Password"

#include <SMEAIoT.h>

const uint8_t LED_PIN = SME_GPIO_FREE1;   // PWM-capable spare GPIO

SME_LISTEN(TP3)                      // the Slider on TP3 moved (0..100)
{
  int pct  = constrain(payload.toInt(), 0, 100);
  int duty = map(pct, 0, 100, 0, 255);
  analogWrite(LED_PIN, duty);

  Serial.print("Brightness: ");
  Serial.print(pct);
  Serial.println(" %");
}

void setup()
{
  Serial.begin(115200);
  pinMode(LED_PIN, OUTPUT);
#if defined(ESP8266)
  analogWriteRange(255);             // so 255 = full brightness, same as NuttyFi32
#endif
  analogWrite(LED_PIN, 0);           // start off
  SME.begin(DASHBOARD_ID, DEVICE_TOKEN, FIRMWARE_VERSION, WIFI_SSID, WIFI_PASSWORD);
}

void loop()
{
  SME.run();                         // keep it running, never use delay()
}
