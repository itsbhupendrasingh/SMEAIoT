// Builds one example sketch (SKETCH) against the SDK and the stand-ins, then
// runs it: setup(), a few commands from the app, and 10 s of loop().
#define SME_PRINT Serial
#include "test_support.h"
#include "sme_example_extras.h"
#include SKETCH

TEST("example builds, connects and runs") {
  backend::install();
  fresh_sme();
  fake::now_ms = 100000;
  fake::epoch = 1800000000;
  setup();
  backend::command_batches.push_back(
    "[{\"id\":\"c1\",\"command\":\"tp0\",\"value\":\"1\"},"
    "{\"id\":\"c2\",\"command\":\"tp3\",\"value\":\"128\"},"
    "{\"id\":\"c3\",\"command\":\"tp15\",\"value\":\"status\"},"
    "{\"id\":\"c4\",\"command\":\"tp14\",\"value\":\"true\"},"
    "{\"id\":\"c5\",\"command\":\"tp13\",\"value\":\"hello\"},"
    "{\"id\":\"c6\",\"command\":\"tp20\",\"value\":\"200\"},"
    "{\"id\":\"c7\",\"command\":\"tp23\",\"value\":\"90\"}]");
  for (int i = 0; i < 1000; i++) { loop(); fake::now_ms += 10; }
  CHECK(SME.connected());
}

int main() { return sme_run_all(SKETCH); }
