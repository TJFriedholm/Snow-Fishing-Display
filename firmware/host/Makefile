# Builds the portable firmware code for a PC: `make test`, `make images`.
# Libraries are cloned into build/deps at the versions platformio.ini uses.
B := build
GFX := $(B)/deps/gfx
JSON := $(B)/deps/json
CORE := ../lib/core/src
SAMPLE ?= ../../samples/display.json
CXXFLAGS := -std=c++17 -O1 -g -Wall -Wextra -fsanitize=address,undefined -DARDUINO=10800 \
  -DARDUINOJSON_ENABLE_ARDUINO_STREAM=0 -DARDUINOJSON_ENABLE_ARDUINO_PRINT=0 \
  -DARDUINOJSON_ENABLE_ARDUINO_STRING=0 -DARDUINOJSON_ENABLE_PROGMEM=0 \
  -Ishim -I$(CORE) -isystem $(GFX)/src -isystem $(JSON)/src
SOURCES := $(wildcard $(CORE)/*.cpp)
HEADERS := $(wildcard $(CORE)/*.h shim/*.h)

.PHONY: test images clean
test: $(B)/test_core
	./$< $(SAMPLE)

images: $(B)/render
	./$< snow $(SAMPLE) $(B)/snow.pbm
	./$< fishing $(SAMPLE) $(B)/fishing.pbm
	./$< settings - $(B)/settings.pbm

$(B)/%: %.cpp $(SOURCES) $(HEADERS) | $(GFX) $(JSON)
	$(CXX) $(CXXFLAGS) -o $@ $< $(SOURCES) -x c++ -w $(GFX)/src/Adafruit_GFX.cpp

$(GFX):
	git clone -q -c advice.detachedHead=false --depth 1 -b 2.0.1 https://github.com/adafruit/Adafruit-GFX-Library $@
$(JSON):
	git clone -q -c advice.detachedHead=false --depth 1 -b v7.4.3 https://github.com/bblanchon/ArduinoJson $@

clean:
	rm -rf $(B)
