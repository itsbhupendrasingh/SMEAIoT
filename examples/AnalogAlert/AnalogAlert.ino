/*
 * SME AIoT - Analog Sensor + Alert
 * ----------------------------------------------------------------------
 * BOARDS: NuttyFi 2.0 / NuttyFi32 / any ESP8266 or ESP32 board with an analog input
 *         reads channel 0 - NuttyFi 2.0 / ESP8266: A0 (0-3.3 V); NuttyFi32 / ESP32: GPIO34 (native ADC1)
 * ----------------------------------------------------------------------
 * Guide & more examples: https://www.nuttyengineer.com/docs/examples/sdk-examples/
 *
 * Analog channel 0: NuttyFi 2.0 / ESP8266 reads A0; NuttyFi32 / ESP32 reads GPIO34 (its native ADC1).
 * The mV range differs per board, so calibrate the thresholds below.
 *
 * Reads an analog sensor on channel 0, shows it on a graph, and
 * sends an alert to the app when the reading goes above a limit.
 *
 *   App widgets: Graph on TP1 (millivolts)
 *                Messenger on TP15 (alerts)
 *   Wiring:      sensor out -> GPIO34 on NuttyFi32/ESP32, or A0 on NuttyFi 2.0; VCC -> 3V3, GND -> GND.
 *
 * Board: NuttyFi 2.0 (ESP8266) or NuttyFi32 (ESP32). Serial Monitor: 115200 baud.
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

const int ALERT_MV = 2000;           // alert when the reading rises above 2000 mV
bool overLimit = false;              // so the alert is sent once per crossing, not every read

void readSensor()
{
  if (!SME.analogAvailable(0)) {     // channel 0 not present
    Serial.println("Analog channel 0 not available (NuttyFi32 only)");
    return;
  }

  int mv = SME.analogReadMilliVolts(0);
  SME.publish(TP1, mv);              // millivolts on the graph

  if (mv > ALERT_MV && !overLimit) {
    overLimit = true;
    SME.sendMessage(TP15, "Alert: analog reading went above the limit");
    Serial.println("ALERT sent");
  } else if (mv <= ALERT_MV && overLimit) {
    overLimit = false;               // reset once it drops back below the limit
  }

  Serial.print("Analog = "); Serial.print(mv); Serial.println(" mV");
}

void setup()
{
  Serial.begin(115200);
  SME.begin(DASHBOARD_ID, DEVICE_TOKEN, FIRMWARE_VERSION, WIFI_SSID, WIFI_PASSWORD);
  SME.clock.every(1000, readSensor);
}

void loop()
{
  SME.run();                         // also runs SME.clock
}
