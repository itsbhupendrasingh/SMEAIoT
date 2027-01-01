/*
 * SME AIoT - DHT Temperature & Humidity
 * ----------------------------------------------------------------------
 * BOARDS: NuttyFi 2.0 / NuttyFi32 / any ESP8266 board / ESP32 compatible board
 * ----------------------------------------------------------------------
 * Guide & more examples: https://www.nuttyengineer.com/docs/examples/sdk-examples/
 *
 * Reads a DHT11 / DHT22 sensor and sends temperature and humidity to the app.
 *
 *   App widgets: Graph/Gauge on TP1 (temperature, C)
 *                Graph/Gauge on TP2 (humidity, %)
 *   Wiring:      DHT data pin -> SME_PORT_A1 (GPIO4 on both boards),
 *                VCC -> 3V3, GND -> GND. Add a 10k pull-up from data to 3V3.
 *
 * Needs the library: "DHT sensor library" by Adafruit (+ "Adafruit Unified Sensor").
 * Install both from Tools > Manage Libraries.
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
#include <DHT.h>

#define DHTPIN   SME_PORT_A1         // single-wire data pin (GPIO4 on both boards)
#define DHTTYPE  DHT11               // change to DHT22 if that is your sensor
DHT dht(DHTPIN, DHTTYPE);

void readDHT()
{
  float t = dht.readTemperature();   // Celsius
  float h = dht.readHumidity();

  if (isnan(t) || isnan(h)) {
    Serial.println("DHT read failed - check wiring / pull-up");
    return;
  }

  SME.publish(TP1, t);               // temperature graph
  SME.publish(TP2, h);               // humidity graph

  Serial.print("Temp = ");     Serial.print(t);
  Serial.print(" C   Humidity = "); Serial.print(h); Serial.println(" %");
}

void setup()
{
  Serial.begin(115200);
  dht.begin();
  SME.begin(DASHBOARD_ID, DEVICE_TOKEN, FIRMWARE_VERSION, WIFI_SSID, WIFI_PASSWORD);
  SME.clock.every(2000, readDHT);    // DHT needs >= 2 s between reads
}

void loop()
{
  SME.run();                         // also runs SME.clock
}
