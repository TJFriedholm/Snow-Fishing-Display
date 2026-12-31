// Owns the drawing canvas and the e-paper panel.
#pragma once
#include <Adafruit_GFX.h>

namespace screen {

void begin();
Adafruit_GFX& canvas();

// Sends the canvas to the panel if it differs from what is already showing.
// quick = faster, no black/white flash, slight ghosting; for the settings page.
void show(bool quick = false);

}  // namespace screen
