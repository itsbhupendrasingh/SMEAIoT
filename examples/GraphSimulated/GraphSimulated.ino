/*
 * SME AIoT - Graph Simulated        (NuttyFi 2.0 and NuttyFi32)
 *
 * Live graphs without any sensor: the board makes four moving values (a smooth
 * wave plus a little noise) and sends them once a second. The connection is
 * real (WiFi, handshake, MQTT); only the values are made up.
 *
 * App widgets: Graph (or Gauge) on
 *   TP0 : temperature-like, about 24..32
 *   TP1 : humidity-like, about 50..70
 *   TP2 : slow sine, 0..100
 *   TP3 : random walk, 0..100
 *
 * Board: Tools > Board >
 *   NuttyFi 2.0 : ESP8266 > "NodeMCU 1.0 (ESP-12E Module)"
 *   NuttyFi32   : esp32   > "ESP32 Dev Module"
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

float walk = 50.0;                  // TP3 state, drifts slowly

void sendSimulated()
{
  // Real-device behaviour: produce data ONLY when the cloud link is actually up.
  // Until the device connects there is NO data on Serial or the graph (no fake values
  // while offline). When it connects, data flows immediately — over MQTT if that is the
  // live transport, otherwise over HTTPS. The SDK picks the transport automatically.
  if (!SME.connected()) {
    static bool waitingSaid = false;
    if (!waitingSaid) { Serial.println("[sim] not connected yet - no data until online"); waitingSaid = true; }
    return;
  }

  float t = millis() / 1000.0;      // seconds since start

  float temperature = 28.0 + 4.0 * sin(t / 30.0) + random(-30, 30) / 100.0;
  float humidity    = 60.0 - 10.0 * sin(t / 30.0) + random(-50, 50) / 100.0;
  float sine        = 50.0 + 50.0 * sin(t / 10.0);
  walk += random(-200, 200) / 100.0;
  walk = constrain(walk, 0.0, 100.0);

  SME.publish(TP0, temperature);    // the four go together (one message, one graph timestamp);
  SME.publish(TP1, humidity);       // routed over MQTT if live, else HTTPS — the real flow.
  SME.publish(TP2, sine);
  SME.publish(TP3, walk);

  Serial.printf("TP0=%.2f  TP1=%.2f  TP2=%.2f  TP3=%.2f\n", temperature, humidity, sine, walk);
}

void setup()
{
  Serial.begin(115200);
  randomSeed(micros());
  SME.begin(DASHBOARD_ID, DEVICE_TOKEN, FIRMWARE_VERSION, WIFI_SSID, WIFI_PASSWORD);
  SME.clock.every(1000, sendSimulated);   // every second, no delay() needed
}

void loop()
{
  SME.run();                        // also runs SME.clock
}
