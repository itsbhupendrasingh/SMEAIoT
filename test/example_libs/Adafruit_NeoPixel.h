#pragma once
#include <cstdint>
#define NEO_GRB 0x52
#define NEO_KHZ800 0x0000
struct Adafruit_NeoPixel { Adafruit_NeoPixel(int, int, int) {} void begin() {} void show() {} void setBrightness(int) {} void setPixelColor(int, uint32_t) {}
  static uint32_t Color(int r, int g, int b) { return ((uint32_t)r << 16) | ((uint32_t)g << 8) | (uint32_t)b; } };
