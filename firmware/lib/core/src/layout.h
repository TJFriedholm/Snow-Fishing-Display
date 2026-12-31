// Draws whole screens. Works on any Adafruit_GFX target: the ESP32 draws into
// a 1-bit canvas and sends it to the panel, and host/render.cpp draws into the
// same canvas on a PC and saves a picture.
#pragma once
#include <Adafruit_GFX.h>

#include "model.h"
#include "season.h"

namespace core {

constexpr int kWidth = 800;
constexpr int kHeight = 480;
constexpr uint16_t kBlack = 0;
constexpr uint16_t kWhite = 1;

void drawReport(Adafruit_GFX& g, const Report& r, Mode mode, time_t now);
void drawSettings(Adafruit_GFX& g, const SeasonEditor& editor);
void drawMessage(Adafruit_GFX& g, const char* title, const char* detail);

}  // namespace core
