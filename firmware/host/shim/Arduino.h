// Just enough of Arduino.h to compile Adafruit_GFX and lib/core on a PC.
#pragma once
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <algorithm>
#include <string>

typedef bool boolean;
#define radians(deg) ((deg) * M_PI / 180.0)
#define PROGMEM
#define F(text) reinterpret_cast<const __FlashStringHelper*>(text)
#define pgm_read_byte(p) (*(const uint8_t*)(p))
#define pgm_read_word(p) (*(const uint16_t*)(p))
#define pgm_read_dword(p) (*(const uint32_t*)(p))
class __FlashStringHelper;

class String : public std::string {
 public:
  using std::string::string;
};
