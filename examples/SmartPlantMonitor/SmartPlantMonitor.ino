/*
 * SME AIoT - Smart Plant Monitor
 * ----------------------------------------------------------------------
 * BOARDS: NuttyFi 2.0 / NuttyFi32 / any ESP8266 or ESP32 board with an analog input
 *         reads channel 0 - NuttyFi 2.0 / ESP8266: A0 (0-3.3 V); NuttyFi32 / ESP32: GPIO34 (native ADC1)
 * ----------------------------------------------------------------------
 * Guide & more examples: https://www.nuttyengineer.com/docs/examples/sdk-examples/
 *
 * Analog channel 0: NuttyFi 2.0 / ESP8266 reads A0; NuttyFi32 / ESP32 reads GPIO34 (its native ADC1).
 * The mV range differs per board, so calibrate DRY_MV / WET_MV for your board.
 *
 * Reads a soil-moisture sensor, shows moisture % on a graph, and sends a
 * "water me" alert when the soil gets too dry.
 *
 *   App widgets: Graph/Gauge on TP1 (moisture %)
 *                Messenger on TP15 (alerts)
 *   Wiring:      sensor analog out -> GPIO34 on NuttyFi32/ESP32, or A0 on NuttyFi 2.0; VCC -> 3V3, GND -> GND.
 *
 * CALIBRATE: dip the probe in air (dry) and in water (wet), read the mV in the
 * Serial Monitor, and set DRY_MV / WET_MV below to what you see.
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

// ---- calibrate these to your sensor (millivolts) ----
const int DRY_MV = 2600;             // reading in dry air   -> 0 %
const int WET_MV = 1200;             // reading in water     -> 100 %
const int DRY_ALERT_PCT = 25;        // alert when moisture drops below this %
// -----------------------------------------------------

bool tooDry = false;                 // so the alert is sent once per crossing

void readSoil()
{
  if (!SME.analogAvailable(0)) {
    Serial.println("Analog channel 0 not available (NuttyFi32 only)");
    return;
  }

  int mv = SME.analogReadMilliVolts(0);
  int pct = map(mv, DRY_MV, WET_MV, 0, 100);   // drier = higher mV = lower %
  pct = constrain(pct, 0, 100);

  SME.publish(TP1, pct);             // moisture % on the graph

  if (pct < DRY_ALERT_PCT && !tooDry) {
    tooDry = true;
    SME.sendMessage(TP15, "Your plant is thirsty - time to water it!");
    Serial.println("ALERT: soil is dry");
  } else if (pct >= DRY_ALERT_PCT && tooDry) {
    tooDry = false;                  // reset once watered
  }

  Serial.print("Soil = "); Serial.print(pct);
  Serial.print(" %  ("); Serial.print(mv); Serial.println(" mV)");
}

void setup()
{
  Serial.begin(115200);
  SME.begin(DASHBOARD_ID, DEVICE_TOKEN, FIRMWARE_VERSION, WIFI_SSID, WIFI_PASSWORD);
  SME.clock.every(5000, readSoil);   // check every 5 seconds
}

void loop()
{
  SME.run();
}
