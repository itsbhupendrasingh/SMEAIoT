/*
 * SME AIoT - Scheduled Relay (time of day)
 * ----------------------------------------------------------------------
 * BOARDS: NuttyFi 2.0 / NuttyFi32 / any ESP8266 board / ESP32 compatible board
 * ----------------------------------------------------------------------
 * Guide & more examples: https://www.nuttyengineer.com/docs/examples/sdk-examples/
 *
 * Turns a relay ON and OFF at set times of day. The SDK syncs the board's
 * clock to real time (UTC) from the backend on begin(); this sketch adds your
 * timezone offset and checks the time once a minute.
 *
 *   App widget: LED on TP1 (1 = relay on, 0 = off)
 *   Wiring:     relay IN -> SME_GPIO_FREE1  (NuttyFi 2.0 = GPIO14/D5, NuttyFi32 = GPIO16)
 *
 * SET THREE THINGS BELOW: your UTC offset, the ON time and the OFF time.
 * The relay state is re-applied every minute, so it is correct again after a
 * reboot. A window like ON 22:00 / OFF 06:00 that crosses midnight works too.
 *
 * NOTE: many blue relay boards are ACTIVE-LOW; set RELAY_ON to LOW if yours clicks the wrong way.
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
#include <time.h>

// ---- your settings ----
const long UTC_OFFSET = 19800;       // seconds from UTC (India +5:30 = 19800; adjust for your zone)
const int  ON_HOUR = 18, ON_MIN = 0; // turn ON  at 18:00 local
const int  OFF_HOUR = 22, OFF_MIN = 0;// turn OFF at 22:00 local
// -----------------------

const uint8_t RELAY_PIN = SME_GPIO_FREE1;
#define RELAY_ON  HIGH               // set to LOW for an active-LOW relay board

int minOfDay(int h, int m) { return h * 60 + m; }

void checkSchedule()
{
  time_t now = time(nullptr);
  if (now < 1700000000) {            // clock not synced from the network yet
    Serial.println("waiting for time sync...");
    return;
  }

  time_t local = now + UTC_OFFSET;
  struct tm* t = gmtime(&local);     // gmtime on offset time = local wall clock
  int cur = minOfDay(t->tm_hour, t->tm_min);
  int on  = minOfDay(ON_HOUR, ON_MIN);
  int off = minOfDay(OFF_HOUR, OFF_MIN);

  bool want = (on <= off) ? (cur >= on && cur < off)      // same-day window
                          : (cur >= on || cur < off);     // window crosses midnight

  digitalWrite(RELAY_PIN, want ? RELAY_ON : !RELAY_ON);
  SME.publish(TP1, want ? 1 : 0);    // LED widget shows the relay state

  Serial.print("Time ");
  if (t->tm_hour < 10) Serial.print('0');
  Serial.print(t->tm_hour); Serial.print(':');
  if (t->tm_min < 10) Serial.print('0');
  Serial.print(t->tm_min);
  Serial.print(" local -> relay ");
  Serial.println(want ? "ON" : "OFF");
}

void setup()
{
  Serial.begin(115200);
  pinMode(RELAY_PIN, OUTPUT);
  digitalWrite(RELAY_PIN, !RELAY_ON);          // start OFF until the first check
  SME.begin(DASHBOARD_ID, DEVICE_TOKEN, FIRMWARE_VERSION, WIFI_SSID, WIFI_PASSWORD);
  SME.clock.every(60000, checkSchedule);       // check every minute
}

void loop()
{
  SME.run();
}
