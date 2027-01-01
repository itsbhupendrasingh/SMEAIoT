/*
 * SME AIoT - Messenger        (NuttyFi 2.0, NuttyFi32, Pico W, Nano RP2040 Connect ...)
 * Guide & more examples: https://www.nuttyengineer.com/docs/examples/sdk-examples/
 *
 * Chat between the Serial Monitor and the Messenger widget in the app:
 *   - type a line in the Serial Monitor and press Enter: it appears in the app
 *     (shown here as [DEVICE -> APP])
 *   - send a message from the app: it is printed here as [APP -> DEVICE]
 * In the Serial Monitor choose "Newline" (or "Both NL & CR") as line ending.
 *
 * App widget: Messenger on TP15.
 *
 * Note: a message that is only a number ("42") is shown as a value, not chat.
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

void setup()
{
  Serial.begin(115200);
  SME.messenger(TP15);              // Serial Monitor <-> Messenger widget on TP15
  SME.begin(DASHBOARD_ID, DEVICE_TOKEN, FIRMWARE_VERSION, WIFI_SSID, WIFI_PASSWORD);
  SME.sendMessage(TP15, "Hello from the board");   // sent once it is online
}

void loop()
{
  SME.run();                        // also reads what you type
}
