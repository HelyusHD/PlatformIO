#pragma once
#include <Arduino.h>

class RotaryEncoder {
private:
  uint8_t pinS1;
  uint8_t pinS2;
  uint8_t pinKey;

  int lastStateS1;
  int delta = 0;

  unsigned long lastButtonChange = 0;
  bool lastButtonRaw = HIGH;
  bool buttonState = HIGH;
  bool buttonPressedEvent = false;

  const unsigned long debounceMs = 20;

public:
  RotaryEncoder(uint8_t s1, uint8_t s2, uint8_t key)
      : pinS1(s1), pinS2(s2), pinKey(key) {}

  void begin() {
    pinMode(pinS1, INPUT_PULLUP);
    pinMode(pinS2, INPUT_PULLUP);
    pinMode(pinKey, INPUT_PULLUP);

    lastStateS1 = digitalRead(pinS1);
    lastButtonRaw = digitalRead(pinKey);
    buttonState = lastButtonRaw;
  }

  void update() {
    // Drehung erkennen
    int currentS1 = digitalRead(pinS1);

    if (currentS1 != lastStateS1 && currentS1 == LOW) {
      if (digitalRead(pinS2) != currentS1) {
        delta++;   // rechts
      } else {
        delta--;   // links
      }
    }

    lastStateS1 = currentS1;

    // Taster entprellen
    bool raw = digitalRead(pinKey);

    if (raw != lastButtonRaw) {
      lastButtonChange = millis();
      lastButtonRaw = raw;
    }

    if ((millis() - lastButtonChange) > debounceMs) {
      if (raw != buttonState) {
        buttonState = raw;
        if (buttonState == LOW) {
          buttonPressedEvent = true;
        }
      }
    }
  }

  // Gibt -1, 0 oder 1 zurück
  int getTurn() {
    if (delta > 0) {
      delta--;
      return 1;
    }
    if (delta < 0) {
      delta++;
      return -1;
    }
    return 0;
  }

  // true genau einmal pro Tastendruck
  bool wasPressed() {
    if (buttonPressedEvent) {
      buttonPressedEvent = false;
      return true;
    }
    return false;
  }

  // aktueller Tasterzustand
  bool isPressed() {
    return buttonState == LOW;
  }
};