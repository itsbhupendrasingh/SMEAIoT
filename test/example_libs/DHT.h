#pragma once
#define DHT11 11
struct DHT { DHT(int, int) {} void begin() {} float readHumidity() { return 55.0f; } float readTemperature() { return 24.5f; } };
