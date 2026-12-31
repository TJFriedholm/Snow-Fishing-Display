#include "screen.h"

#include <GxEPD2_EPD.h>
#include <SPI.h>
#include <gdey/GxEPD2_750_GDEY075T7.h>

#include "layout.h"
#include "pins.h"

namespace screen {
namespace {

// Objects at file scope live for the whole program, so nothing here is ever
// freed. The canvas takes 800 * 480 / 8 = 48 KB from the heap, once.
GxEPD2_750_GDEY075T7 panel(kEpdCs, kEpdDc, kEpdReset, kEpdBusy);
SPIClass spi(HSPI);
GFXcanvas1 drawing(core::kWidth, core::kHeight);
constexpr size_t kBytes = core::kWidth / 8 * core::kHeight;
uint8_t shown[kBytes];  // what the panel is displaying now
bool anything_shown = false;

}  // namespace

void begin() {
  spi.begin(kEpdSck, /*miso=*/-1, kEpdMosi, /*ss=*/-1);
  panel.selectSPI(spi, SPISettings(4000000, MSBFIRST, SPI_MODE0));
  panel.init(0);
}

Adafruit_GFX& canvas() { return drawing; }

void show(bool quick) {
  const uint8_t* pixels = drawing.getBuffer();
  if (anything_shown && memcmp(pixels, shown, kBytes) == 0) return;
  panel.writeImage(pixels, 0, 0, core::kWidth, core::kHeight);
  panel.refresh(quick);
  if (!quick) panel.powerOff();  // do not leave the drive voltage on for an hour
  memcpy(shown, pixels, kBytes);
  anything_shown = true;
}

}  // namespace screen
