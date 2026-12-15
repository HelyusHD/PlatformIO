#pragma once
#include <FastLED.h>
#include <Logger.h>

struct __attribute__((packed)) Rgb_uint8 {
  uint8_t r;
  uint8_t g;
  uint8_t b;
};

template <int PIN, int NUM_LEDS> class LedController {
private:
  CRGB leds[NUM_LEDS];

public:
  LedController() { FastLED.addLeds<WS2815, PIN, RGB>(leds, NUM_LEDS); }
  ~LedController() {}

  void setCollor(Rgb_uint8 color) {
    Logger::verbose("setting color: " + String(color.r) + ", " + String(color.g) + ", " + String(color.b));
    uint8_t r = (uint16_t(color.r)) ;
    uint8_t g = (uint16_t(color.g)) ;
    uint8_t b = (uint16_t(color.b)) ;
    for (int i = 0; i < NUM_LEDS; i++) {
      leds[i] = CRGB(r, g, b);
    }
    FastLED.show();
  }
};
