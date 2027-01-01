/*
 * SME AIoT - Inbuilt LED        (NuttyFi 2.0, NuttyFi32, Pico W, Nano RP2040 Connect ...)
 * Guide & more examples: https://www.nuttyengineer.com/docs/examples/sdk-examples/
 *
 * Switch the board's LED on and off from the app
 * (NuttyFi 2.0: D4, NuttyFi32: GPIO13, Pico W: the on-board LED,
 * Nano RP2040 Connect: D13; SME.led() picks the right one).
 *
 * App widget: Switch on TP0 (OFF = 0, ON = 1).
 *
 * After a power cut the LED follows the app: when the board comes online the
 * cloud sends the Switch's last value.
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

SME_LISTEN(TP0)                     // the Switch on TP0 changed
{
  bool on = payload.toBool();       // "1" = ON, "0" = OFF
  SME.led(on);                      // the board's own LED (SME.led() knows which pin)

  Serial.print("LED: ");
  Serial.println(on ? "ON" : "OFF");
}

void setup()
{
  Serial.begin(115200);
  SME.led(false);                   // start OFF until the app says otherwise
  SME.begin(DASHBOARD_ID, DEVICE_TOKEN, FIRMWARE_VERSION, WIFI_SSID, WIFI_PASSWORD);
}

void loop()
{
  SME.run();                        // keep it running, never use delay()
}
