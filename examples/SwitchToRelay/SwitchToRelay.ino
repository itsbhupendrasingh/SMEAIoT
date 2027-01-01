/*
 * SME AIoT - Switch To Relay
 * ----------------------------------------------------------------------
 * BOARDS: NuttyFi 2.0 / NuttyFi32 / any ESP8266 board / ESP32 compatible board
 * ----------------------------------------------------------------------
 * Guide & more examples: https://www.nuttyengineer.com/docs/examples/sdk-examples/
 *
 * A Switch in the app turns a relay (light, fan, pump ...) on and off.
 * An LED widget shows the relay's current state back in the app.
 *
 *   App Switch on TP0  (OFF = 0, ON = 1)   <- you control this
 *   App LED    on TP1  (0 = off, 1 = on)   -> shows the state
 *   Wiring:    relay module IN pin -> SME_GPIO_FREE1
 *              NuttyFi 2.0 = GPIO14 (D5),  NuttyFi32 = GPIO16.
 *
 * NOTE: many blue relay boards are ACTIVE-LOW (LOW = on). If your relay
 * clicks the wrong way, change RELAY_ON below from HIGH to LOW.
 *
 * Board: Tools > Board >
 *   NuttyFi 2.0 : ESP8266 > "NodeMCU 1.0 (ESP-12E Module)"
 *   NuttyFi32   : esp32   > "ESP32 Dev Module"
 * Serial Monitor: 115200 baud.
 *
 * Fill in the five values below from your device in the SME AIoT app.
 */

#define SME_PRINT Serial

#define DASHBOARD_ID     "PROJ-XXXXXXXX"
#define DEVICE_TOKEN     "SME-XXXX-XXXX-XXXX"
#define FIRMWARE_VERSION "0.0.1"

#define WIFI_SSID        "Your_WiFi"
#define WIFI_PASSWORD    "Your_Password"

#include <SMEAIoT.h>

const uint8_t RELAY_PIN = SME_GPIO_FREE1;
#define RELAY_ON  HIGH               // set to LOW for an active-LOW relay board

SME_LISTEN(TP0)                      // the Switch on TP0 changed
{
  bool on = payload.toBool();        // "1" = ON, "0" = OFF
  digitalWrite(RELAY_PIN, on ? RELAY_ON : !RELAY_ON);
  SME.publish(TP1, on ? 1 : 0);      // the LED widget follows the relay

  Serial.print("Relay: ");
  Serial.println(on ? "ON" : "OFF");
}

void setup()
{
  Serial.begin(115200);
  pinMode(RELAY_PIN, OUTPUT);
  digitalWrite(RELAY_PIN, !RELAY_ON);   // start OFF
  SME.begin(DASHBOARD_ID, DEVICE_TOKEN, FIRMWARE_VERSION, WIFI_SSID, WIFI_PASSWORD);
}

void loop()
{
  SME.run();
}
