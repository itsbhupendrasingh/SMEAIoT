// Payload types: what the platform sends to an SME_LISTEN handler can be read
// as any type, under three names (data, payload, param), and as JSON.
// Written before the code (SDK 0.0.1 has only toInt/toFloat/toBool/toString).

#include "test_support.h"
#include <cmath>

static SMEData P(const char* s) { return SMEData(String(s)); }

TEST("payload: the table of values (42, 23.75, hello, empty)") {
  // toInt / asInt / toLong
  CHECK_EQ(P("42").toInt(), 42);
  CHECK_EQ(P("23.75").toInt(), 23);
  CHECK_EQ(P("hello").toInt(), 0);
  CHECK_EQ(P("").toInt(), 0);
  CHECK_EQ(P("42").asInt(), 42);
  CHECK_EQ(P("42").toLong(), 42L);
  CHECK_EQ(P("-7").toLong(), -7L);
  CHECK_EQ(P("2000000000").toLong(), 2000000000L);

  // toUInt: a negative number gives 0
  CHECK_EQ(P("42").toUInt(), 42u);
  CHECK_EQ(P("-5").toUInt(), 0u);
  CHECK_EQ(P("").toUInt(), 0u);

  // toByte: kept to 0..255
  CHECK_EQ(P("42").toByte(), (byte)42);
  CHECK_EQ(P("300").toByte(), (byte)255);
  CHECK_EQ(P("-3").toByte(), (byte)0);

  // toFloat / toDouble
  CHECK(P("23.75").toFloat() == 23.75f);
  CHECK(P("42").toFloat() == 42.0f);
  CHECK(P("hello").toFloat() == 0.0f);
  CHECK(std::fabs(P("23.75").toDouble() - 23.75) < 1e-9);
  CHECK(std::fabs(P("3.14159265358979").toDouble() - 3.14159265358979) < 1e-12);
  CHECK(P("").toDouble() == 0.0);
  CHECK(P("23.75").asFloat() == 23.75f);
  CHECK(std::fabs(P("23.75").asDouble() - 23.75) < 1e-9);

  // toBool: as before (any non-zero number, or "true")
  CHECK(P("42").toBool());
  CHECK(P("23.75").toBool());
  CHECK(P("true").toBool());
  CHECK(!P("hello").toBool());
  CHECK(!P("").toBool());
  CHECK(!P("0").toBool());

  // toChar: the first character
  CHECK_EQ(P("42").toChar(), '4');
  CHECK_EQ(P("hello").toChar(), 'h');
  CHECK_EQ(P("").toChar(), '\0');

  // toString / asString
  CHECK(P("hello").toString() == "hello");
  CHECK(P("23.75").asString() == "23.75");
}

TEST("payload: isEmpty, isInt, isFloat, isBool") {
  CHECK(P("").isEmpty());
  CHECK(!P("0").isEmpty());

  CHECK(P("42").isInt());
  CHECK(P("-42").isInt());
  CHECK(P("+7").isInt());
  CHECK(!P("23.75").isInt());
  CHECK(!P("hello").isInt());
  CHECK(!P("").isInt());
  CHECK(!P("-").isInt());
  CHECK(!P("4 2").isInt());
  CHECK(!P("42abc").isInt());

  CHECK(P("42").isFloat());          // any number
  CHECK(P("23.75").isFloat());
  CHECK(P("-0.5").isFloat());
  CHECK(P(".5").isFloat());
  CHECK(P("1e3").isFloat());
  CHECK(!P("hello").isFloat());
  CHECK(!P("").isFloat());
  CHECK(!P(".").isFloat());
  CHECK(!P("1.2.3").isFloat());
  CHECK(!P("inf").isFloat());
  CHECK(!P("nan").isFloat());
  CHECK(!P("0x1A").isFloat());

  CHECK(P("0").isBool());
  CHECK(P("1").isBool());
  CHECK(P("true").isBool());
  CHECK(P("false").isBool());
  CHECK(P("TRUE").isBool());
  CHECK(!P("42").isBool());
  CHECK(!P("on").isBool());
  CHECK(!P("").isBool());
}

TEST("payload: toJSON reads JSON the app sends") {
  auto json = P("{\"temp\":27,\"hum\":60,\"name\":\"room\",\"on\":true}").toJSON();
  int temp = json["temp"];
  int hum = json["hum"];
  CHECK_EQ(temp, 27);
  CHECK_EQ(hum, 60);
  CHECK_EQ(std::string(json["name"] | ""), std::string("room"));
  CHECK(json["on"].as<bool>());
}

TEST("payload: toJSON with text that is not JSON is empty, never a crash") {
  auto bad = P("hello").toJSON();
  int temp = bad["temp"];
  CHECK_EQ(temp, 0);
  auto empty = P("").toJSON();
  int hum = empty["hum"];
  CHECK_EQ(hum, 0);
  auto broken = P("{\"temp\":").toJSON();
  int t2 = broken["temp"];
  CHECK_EQ(t2, 0);
}

// ---- the three names in a real handler -----------------------------------------

static long seenData = -1, seenPayload = -1, seenParam = -1;
static int jsonTemp = -1;

SME_LISTEN(TP12) {
  seenData = data.toInt();
  seenPayload = payload.toLong();
  seenParam = param.asInt();
}

SME_LISTEN(TP20) {
  auto json = payload.toJSON();
  jsonTemp = json["temp"];
}

TEST("payload: data, payload and param are the same value in SME_LISTEN") {
  start();
  run_for(100);
  backend::command_batches.push_back(
      "[{\"id\":\"c1\",\"command\":\"tp12\",\"value\":\"42\"},"
      "{\"id\":\"c2\",\"command\":\"tp20\",\"value\":\"{\\\"temp\\\":27,\\\"hum\\\":60}\"}]");
  run_for(1000);
  CHECK_EQ(seenData, 42L);
  CHECK_EQ(seenPayload, 42L);
  CHECK_EQ(seenParam, 42L);
  CHECK_EQ(jsonTemp, 27);
}

int main() { return sme_run_all("payload"); }
