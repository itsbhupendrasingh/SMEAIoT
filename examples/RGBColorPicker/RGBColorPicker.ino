/*
 * SME AIoT - RGB Color Picker
 * ----------------------------------------------------------------------
 * BOARDS: NuttyFi 2.0 / NuttyFi32 / any ESP8266 board / ESP32 compatible board
 *         (PWM on ESP32 needs Arduino-ESP32 core 3.x)
 * ----------------------------------------------------------------------
 * Guide & more examples: https://www.nuttyengineer.com/docs/examples/sdk-examples/
 *
 * A Color widget in the app sets the color of an RGB LED (3 x PWM).
 *
 *   App widget: Color (multicolor-led) on TP5
 *   Wiring (common-cathode RGB LED, each leg through ~220 ohm):
 *     Red   -> SME_GPIO_FREE1   Green -> SME_GPIO_FREE2   Blue -> SME_GPIO_FREE3
 *     common -> GND.  (For a common-anode LED, set COMMON_ANODE to 1 below.)
 *
 * NOTE ON FORMAT: this assumes the app's Color widget sends a hex string like
 * "#RRGGBB" or "RRGGBB". If your app sends a different format (separate r/g/b,
 * or a plain integer), adjust the parse in the handler.
 *
 * Board: NuttyFi 2.0 (ESP8266) or NuttyFi32 (ESP32). Serial Monitor: 115200 baud.
 * Fill in the five values below from your device in the SME AIoT app.
 */

#define SME_PRINT Serial

#define DASHBOARD_ID     "PROJ-XXXXXXXX"
#define DEVICE_TOKEN     "SME-XXXX-XXXX-XXXX"
#define FIRMWARE_VERSION "0.0.1"

#define WIFI_SSID        "Your_WiFi"
#define WIFI_PASSWORD    "Your_Password"

#include <SMEAIoT.h>

const uint8_t R_PIN = SME_GPIO_FREE1;
const uint8_t G_PIN = SME_GPIO_FREE2;
const uint8_t B_PIN = SME_GPIO_FREE3;
#define COMMON_ANODE 0               // set to 1 for a common-anode RGB LED

void writeColor(int r, int g, int b)
{
#if COMMON_ANODE
  r = 255 - r; g = 255 - g; b = 255 - b;
#endif
  analogWrite(R_PIN, r);
  analogWrite(G_PIN, g);
  analogWrite(B_PIN, b);
}

SME_LISTEN(TP5)                      // the Color widget on TP5 changed
{
  String hex = payload.toString();   // "#RRGGBB" or "RRGGBB"
  hex.trim();
  if (hex.startsWith("#")) hex = hex.substring(1);
  long rgb = strtol(hex.c_str(), nullptr, 16);

  int r = (rgb >> 16) & 0xFF;
  int g = (rgb >> 8)  & 0xFF;
  int b =  rgb        & 0xFF;
  writeColor(r, g, b);

  Serial.print("Color R="); Serial.print(r);
  Serial.print(" G=");      Serial.print(g);
  Serial.print(" B=");      Serial.println(b);
}

void setup()
{
  Serial.begin(115200);
  pinMode(R_PIN, OUTPUT); pinMode(G_PIN, OUTPUT); pinMode(B_PIN, OUTPUT);
#if defined(ESP8266)
  analogWriteRange(255);             // so 0..255 means the same on both boards
#endif
  writeColor(0, 0, 0);               // start off
  SME.begin(DASHBOARD_ID, DEVICE_TOKEN, FIRMWARE_VERSION, WIFI_SSID, WIFI_PASSWORD);
}

void loop()
{
  SME.run();
}
