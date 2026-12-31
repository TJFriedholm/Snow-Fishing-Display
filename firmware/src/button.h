// One debounced push button.
#pragma once
#include <Arduino.h>

class Button {
 public:
  explicit Button(int pin) : pin_(pin) {}
  void begin() { pinMode(pin_, INPUT_PULLUP); }

  // Call often. Returns true once per press, when the button goes down.
  bool pressed() {
    const bool down = digitalRead(pin_) == LOW;
    const unsigned long now = millis();
    if (down == down_ || now - changed_ < 30) return false;
    down_ = down;
    changed_ = now;
    return down;
  }

  bool down() const { return digitalRead(pin_) == LOW; }

 private:
  int pin_;
  bool down_ = false;
  unsigned long changed_ = 0;
};
