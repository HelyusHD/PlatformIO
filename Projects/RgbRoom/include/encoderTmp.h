#include <Button.h>
#include <EC11.hpp>

static int value = 0;
const int encoderPinA = 18;
const int encoderPinB = 19;
const int buttonPin = 5;

EC11 encoder;
Button button1(buttonPin);

void pinDidChange() { encoder.checkPins(digitalRead(encoderPinA), digitalRead(encoderPinB)); }

void prepare() {
  attachInterrupt(encoderPinA, pinDidChange, CHANGE);
  attachInterrupt(encoderPinB, pinDidChange, CHANGE);
}

void enoderSetup() {
  pinMode(encoderPinA, INPUT_PULLUP);
  pinMode(encoderPinB, INPUT_PULLUP);
  button1.begin();

  prepare();
}

void encoderLoop() {

  EC11Event e;
  if (encoder.read(&e)) {

    // OK, got an event waiting to be handled.

    if (e.type == EC11Event::StepCW) {
      value += e.count;
    } else {
      value -= e.count;
    }

    Serial.println(value);
  }
}

void buttonLoop() {
  if (button1.toggled()) {
    if (button1.read() == Button::PRESSED)
      Serial.println("Button 1 has been pressed");
    else
      Serial.println("Button 1 has been released");
  }
}