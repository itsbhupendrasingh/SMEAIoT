// Without SME_PRINT the SDK prints nothing at all (no logo, no status), like
// Blynk without BLYNK_PRINT. The Messenger still shows chat, because showing
// chat in the Serial Monitor is what SME.messenger() is for.

#include "test_support.h"

TEST("no SME_PRINT: nothing is printed while starting, connecting or sending") {
  start();
  run_for(3000);
  SME.publish(TP1, 5);
  SME.sendMessage(TP15, "123");   // would warn with SME_PRINT
  run_for(1000);
  backend::register_code = 500;
  WiFi.connected = false;
  run_for(6000);
  CHECK_EQ(Serial.out, std::string(""));
}

TEST("no SME_PRINT: the Messenger still shows chat both ways") {
  start();
  SME.messenger(TP15);
  backend::command_batches.push_back("[{\"id\":\"c1\",\"command\":\"tp15\",\"value\":\"hi\"}]");
  run_for(1000);
  Serial.type("hello\n");
  run_for(1000);
  CHECK(Serial.out.find("[APP -> DEVICE] hi") != std::string::npos);
  CHECK(Serial.out.find("[DEVICE -> APP] hello") != std::string::npos);
  CHECK(Serial.out.find("[SME]") == std::string::npos);
}

int main() { return sme_run_all("quiet"); }
