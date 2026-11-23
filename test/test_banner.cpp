// The start-up banner: like Blynk, SME.begin() prints the SME AIoT logo with
// the SDK version, the board and the firmware version in the Serial Monitor.
// Written before the banner.

#define SME_PRINT Serial   // the logo is part of the SME_PRINT output
#include "test_support.h"
#include <fstream>
#include <sstream>

static std::string libraryVersion() {
  std::ifstream f("library.properties");
  std::string line;
  while (std::getline(f, line))
    if (line.rfind("version=", 0) == 0) return line.substr(8);
  return "";
}

TEST("banner: SME.begin() prints the logo, SDK version, board and firmware") {
  backend::install();
  fresh_sme();
  SME.begin(backend::kDash, backend::kToken, "1.0.3", "my-wifi", "wifi-pass");
  const std::string& out = Serial.out;
  CHECK(out.find("|_____/|_|  |_|______| /_/    \\_\\_____\\___/|_|") != std::string::npos);   // the logo
  CHECK(out.find(std::string("v") + SME_SDK_VERSION) != std::string::npos);
  CHECK(out.find(std::string("v") + SME_SDK_VERSION + " on " + SME_BOARD_NAME + "\n") != std::string::npos);
  CHECK(out.find("Firmware: 1.0.3") != std::string::npos);
}

TEST("banner: shows only the board name, NuttyFi2.0 or NuttyFi32") {
  backend::install();
  fresh_sme();
  SME.begin(backend::kDash, backend::kToken, "1.0.3", "my-wifi", "wifi-pass");
  const std::string& out = Serial.out;
#if defined(ESP32)
  CHECK(out.find(" on NuttyFi32\n") != std::string::npos);
#else
  CHECK(out.find(" on NuttyFi2.0\n") != std::string::npos);
#endif
  CHECK(out.find("ESP8266") == std::string::npos);
  CHECK(out.find("ESP32") == std::string::npos);
}

TEST("banner: comes first, before anything else the SDK prints") {
  backend::install();
  fresh_sme();
  SME.begin(backend::kDash, backend::kToken, "1.0.3", "my-wifi", "wifi-pass");
  const std::string& out = Serial.out;
  size_t logo = out.find("_____ __  __ ______");
  size_t sme = out.find("[SME]");
  CHECK(logo != std::string::npos);
  CHECK(sme == std::string::npos || logo < sme);
}

TEST("banner: with four values (no firmware version) it shows SME_FIRMWARE_VERSION") {
  backend::install();
  fresh_sme();
  SME.begin(backend::kDash, backend::kToken, "my-wifi", "wifi-pass");
  CHECK(Serial.out.find(std::string("Firmware: ") + SME_FIRMWARE_VERSION) != std::string::npos);
}

TEST("banner: never shows the token or the WiFi password") {
  backend::install();
  fresh_sme();
  SME.begin(backend::kDash, backend::kToken, "1.0.3", "my-wifi", "wifi-pass");
  run_for(2000);
  CHECK(Serial.out.find(backend::kToken) == std::string::npos);
  CHECK(Serial.out.find("wifi-pass") == std::string::npos);
}

TEST("the firmware version given to begin() is what the backend gets") {
  backend::install();
  fresh_sme();
  fake::now_ms = 100000;
  fake::epoch = 1800000000;
  SME.begin(backend::kDash, backend::kToken, "1.0.3", "my-wifi", "wifi-pass");
  run_for(100);
  auto r = backend::requests("/devices/register");
  CHECK_EQ(r.size(), (size_t)1);
  JsonDocument b;
  CHECK(!deserializeJson(b, r[0].body));
  CHECK_EQ(std::string(b["firmware_version"] | ""), std::string("1.0.3"));
}

TEST("banner: SME.banner(false) before begin() turns it off") {
  backend::install();
  fresh_sme();
  SME.banner(false);
  SME.begin(backend::kDash, backend::kToken, "1.0.3", "my-wifi", "wifi-pass");
  CHECK(Serial.out.find("_____ __  __") == std::string::npos);
  CHECK(Serial.out.find("Firmware:") == std::string::npos);
}

TEST("SME_SDK_VERSION matches library.properties") {
  CHECK_EQ(std::string(SME_SDK_VERSION), libraryVersion());
}

int main() { return sme_run_all("banner"); }
