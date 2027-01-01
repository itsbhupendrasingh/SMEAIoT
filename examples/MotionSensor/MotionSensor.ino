/*
 * SME AIoT - Motion Sensor (PIR)
 * ----------------------------------------------------------------------
 * BOARDS: NuttyFi 2.0 / NuttyFi32 / any ESP8266 board / ESP32 compatible board
 * ----------------------------------------------------------------------
 * Guide & more examples: https://www.nuttyengineer.com/docs/examples/sdk-examples/
 *
 * A PIR sensor reports motion to the app and sends a notification when motion
 * starts.
 *
 *   App widgets: LED/Value on TP1 (1 = motion, 0 = clear)
 *                Messenger on TP15 (notifications)
 *   Wiring:      PIR OUT -> SME_GPIO_FREE1  (NuttyFi 2.0 = GPIO14/D5, NuttyFi32 = GPIO16)
 *                PIR VCC -> 5V (or 3V3 per your module), GND -> GND.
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

const uint8_t PIR_PIN = SME_GPIO_FREE1;
bool lastMotion = false;

void checkMotion()
{
  bool motion = (digitalRead(PIR_PIN) == HIGH);
  if (motion == lastMotion) return;          // only act on a change
  lastMotion = motion;

  SME.publish(TP1, motion ? 1 : 0);          // LED/value widget
  if (motion) {
    SME.sendMessage(TP15, "Motion detected!");
    Serial.println("Motion: DETECTED");
  } else {
    Serial.println("Motion: cleared");
  }
}

void setup()
{
  Serial.begin(115200);
  pinMode(PIR_PIN, INPUT);
  SME.begin(DASHBOARD_ID, DEVICE_TOKEN, FIRMWARE_VERSION, WIFI_SSID, WIFI_PASSWORD);
  SME.clock.every(200, checkMotion);         // poll 5 times a second
}

void loop()
{
  SME.run();                                 // also runs SME.clock
}
