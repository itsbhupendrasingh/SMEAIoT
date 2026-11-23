// Every example sends its firmware version: a FIRMWARE_VERSION define, passed
// to SME.begin() as the third value, the same way in every example.

#include "test_support.h"
#include <fstream>
#include <regex>
#include <sstream>

static const char* kExamples[] = {"InbuiltLED", "SendValues", "SliderToSerial", "ButtonToLEDWidget", "Messenger", "GraphSimulated", "GraphSyncTest"};

static std::string readFile(const std::string& p) {
  std::ifstream f(p);
  std::stringstream s;
  s << f.rdbuf();
  return s.str();
}

TEST("every example has FIRMWARE_VERSION (passed to SME.begin()) and SME_PRINT") {
  for (const char* e : kExamples) {
    std::string src = readFile(std::string("examples/") + e + "/" + e + ".ino");
    CHECK(!src.empty());
    bool define = std::regex_search(src, std::regex("#define FIRMWARE_VERSION +\"[0-9]+\\.[0-9]+\\.[0-9]+\""));
    bool begin = src.find("SME.begin(DASHBOARD_ID, DEVICE_TOKEN, FIRMWARE_VERSION, WIFI_SSID, WIFI_PASSWORD);") != std::string::npos;
    bool five = src.find("Fill in the five values") != std::string::npos;
    if (!define || !begin || !five) std::printf("    example %s: define=%d begin=%d five=%d\n", e, define, begin, five);
    CHECK(define);
    CHECK(begin);
    CHECK(five);
    size_t print = src.find("#define SME_PRINT Serial");
    size_t include = src.find("#include <SMEAIoT.h>");
    CHECK(print != std::string::npos);
    CHECK(print < include);   // must come before the SDK header
  }
}

int main() { return sme_run_all("examples firmware"); }
