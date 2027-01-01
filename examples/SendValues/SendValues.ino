/*
 * SME AIoT - Send Values        (NuttyFi 2.0, NuttyFi32, Pico W, Nano RP2040 Connect ...)
 * Guide & more examples: https://www.nuttyengineer.com/docs/examples/sdk-examples/
 *
 * Send values from the board to the app every second.
 *
 * App widgets:
 *   TP1 : Value Display or Graph (seconds since start)
 *   TP2 : Gauge or Graph (0 to 100, a smooth wave so the graph moves)
 *
 * Board: Tools > Board >
 *   NuttyFi 2.0 : ESP8266 > "NodeMCU 1.0 (ESP-12E Module)"
 *   NuttyFi32   : esp32   > "ESP32 Dev Module"
 *   Pico W / Pico 2 W : Raspberry Pi Pico/RP2040/RP2350 > "Raspberry Pi Pico W" / "Raspberry Pi Pico 2W"
 *   Nano RP2040 Connect: Arduino Mbed OS Nano Boards > "Arduino Nano RP2040 Connect"
 *                        (also install the WiFiNINA library)
 * Serial Monitor: 115200 baud.
 *
 * Fill in the five values below from your device in the SME AIoT app.
 */

// Shows the SME AIoT logo and status lines in the Serial Monitor.
#define SME_PRINT Serial

#define DASHBOARD_ID     "PROJ-XXXXXXXX"
#define DEVICE_TOKEN     "SME-XXXX-XXXX-XXXX"
#define FIRMWARE_VERSION "0.0.1"          // your sketch's version, sent to the app

#define WIFI_SSID        "Your_WiFi"
#define WIFI_PASSWORD    "Your_Password"

#include <SMEAIoT.h>

void sendValues()
{
  long seconds = millis() / 1000;
  float wave = 50.0 + 50.0 * sin(seconds / 10.0);   // 0..100, one cycle a minute

  SME.publish(TP1, seconds);        // values published together
  SME.publish(TP2, wave);           // leave together in one send

  Serial.print("TP1 = ");
  Serial.print(seconds);
  Serial.print("   TP2 = ");
  Serial.println(wave);
}

void setup()
{
  Serial.begin(115200);
  SME.begin(DASHBOARD_ID, DEVICE_TOKEN, FIRMWARE_VERSION, WIFI_SSID, WIFI_PASSWORD);
  SME.clock.every(1000, sendValues);   // every second, no delay() needed
}

void loop()
{
  SME.run();                        // also runs SME.clock
}
