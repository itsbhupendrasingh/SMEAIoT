/*
 * SME AIoT - Button To LED Widget        (NuttyFi 2.0, NuttyFi32, Pico W, Nano RP2040 Connect ...)
 * Guide & more examples: https://www.nuttyengineer.com/docs/examples/sdk-examples/
 *
 * Press the board's BOOT / FLASH button: the LED widget in the app turns
 * on, press again: off. The board's LED shows the same state.
 * No wiring needed on NuttyFi 2.0 and NuttyFi32: the button is on GPIO0.
 * Pico W: wire a push button from GP15 to GND. Nano RP2040 Connect: D2 to GND.
 *
 * App widget: LED on TP4 (0 = off, 1 = on).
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

bool ledState = false;
bool lastReading = HIGH;            // not pressed
unsigned long lastChange = 0;

void setup()
{
  Serial.begin(115200);
  pinMode(SME_BUTTON, INPUT_PULLUP);
  SME.led(false);
  SME.begin(DASHBOARD_ID, DEVICE_TOKEN, FIRMWARE_VERSION, WIFI_SSID, WIFI_PASSWORD);
  SME.publish(TP4, 0);              // the LED widget starts off
}

void loop()
{
  SME.run();

  // Read the button without delay(). The contacts bounce for a few ms when
  // pressed, so a change within 50 ms of the last one is ignored.
  bool reading = digitalRead(SME_BUTTON);
  if (reading != lastReading && millis() - lastChange > 50) {
    lastChange = millis();
    lastReading = reading;
    if (reading == SME_BUTTON_PRESSED) {
      ledState = !ledState;
      SME.publish(TP4, ledState ? 1 : 0);   // LED widget in the app
      SME.led(ledState);                    // and the board's LED

      Serial.print("Button: LED widget ");
      Serial.println(ledState ? "ON" : "OFF");
    }
  }
}
