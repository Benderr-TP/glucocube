# Host-side tests and screen previews. Run `pio pkg install` once first so the libraries are in .pio/libdeps.
ROOT := ../..
LIBS := $(ROOT)/.pio/libdeps/weather_clock
GFX := $(LIBS)/Adafruit GFX Library
U8 := $(LIBS)/U8g2_for_Adafruit_GFX/src
JSON := $(LIBS)/ArduinoJson/src
CXX ?= c++
CXXFLAGS := -DARDUINO=100 -DARDUINOJSON_ENABLE_PROGMEM=0 -DARDUINOJSON_ENABLE_ARDUINO_STRING=0 -DARDUINOJSON_ENABLE_ARDUINO_STREAM=0 -DARDUINOJSON_ENABLE_ARDUINO_PRINT=0 -std=c++17 -O1 -Wall -Wno-unused-function -Istubs -I"$(GFX)" -I"$(U8)" -I"$(JSON)" -I$(ROOT)/src -I$(ROOT)/include

.PHONY: test preview
test: build/test_glucose
	./build/test_glucose

preview: build/preview
	./build/preview
	cd build && for f in *.ppm; do sips -s format png "$$f" --out "$${f%.ppm}.png" >/dev/null; done

build/test_glucose: test_glucose.cpp $(ROOT)/src/Glucose.h $(ROOT)/src/DexcomParse.h $(ROOT)/src/Schedule.h $(ROOT)/src/Treatments.h $(ROOT)/src/NightscoutParse.h $(ROOT)/src/Basal.h $(ROOT)/src/Forecast.h | build
	$(CXX) $(CXXFLAGS) test_glucose.cpp -o $@

build/preview: preview.cpp $(ROOT)/src/Render.cpp $(ROOT)/src/Render.h $(ROOT)/src/Glucose.h $(ROOT)/src/Treatments.h $(ROOT)/src/Basal.h $(ROOT)/src/Forecast.h | build
	cc -O1 -I"$(U8)" -c "$(U8)/u8g2_fonts.c" -o build/u8g2_fonts.o
	$(CXX) $(CXXFLAGS) preview.cpp $(ROOT)/src/Render.cpp "$(GFX)/Adafruit_GFX.cpp" "$(U8)/U8g2_for_Adafruit_GFX.cpp" build/u8g2_fonts.o -o $@

build:
	mkdir -p build
