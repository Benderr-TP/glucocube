// Draws every screen. It only talks to Adafruit_GFX, so the same code renders on the device and in the
// host preview. The screen is drawn in horizontal bands: each call draws the part of the screen that
// falls inside a band canvas whose top edge is at `bandTop`.
#pragma once

#include <Adafruit_GFX.h>
#include <U8g2_for_Adafruit_GFX.h>

#include "Basal.h"
#include "Glucose.h"
#include "Treatments.h"

enum class ScreenMode : uint8_t {
    Setup,       // no WiFi configured: show how to reach the setup page
    Connecting,  // joining WiFi
    Waiting,     // online, no reading yet
    Glucose,     // normal display
    Error,       // a problem the user has to fix (wrong password, ...)
};

enum class View : uint8_t { ValueAndGraph, LargeValue };

struct ScreenState {
    ScreenMode mode = ScreenMode::Connecting;
    View view = View::ValueAndGraph;
    const ReadingBuffer* readings = nullptr;
    const TreatmentBuffer* treatments = nullptr;  // set when boluses, carbs and IOB are shown
    int iobMinutes = 300;
    const BasalBuffer* basals = nullptr;          // delivered basal rates (for the insulin curve)
    bool haveDeviceIob = false;                   // deviceIobCenti came from Gluroo
    int deviceIobCenti = 0;
    bool iobStale = false;                        // Gluroo's IOB could not be refreshed for a while
    // Carbs, insulin and the forecast (see Forecast.h).
    int carbMinutes = 300;
    int carbPeakMin = 60;
    int insulinDiaMin = 240;
    int insulinPeakMin = 75;
    int isf = 0;                                  // mg/dL per unit; 0 = no estimate or forecast
    int carbRatio = 0;                            // grams per unit
    const uint16_t* schedCenti = nullptr;         // scheduled basal, 48 half-hour slots (local), u/hr x 100
    int32_t utcOffset = 0;                        // local time = UTC + this (seconds)
    bool forecast = true;                         // dotted forecast line in the future strip
    int futureMinutes = 60;                       // with treatments, the graph runs this far past now
    Limits limits;
    Units units = Units::MgDl;
    int64_t now = 0;        // UTC seconds; 0 when the clock is not set yet
    bool clockValid = false;
    int hour = 0;           // local time
    int minute = 0;
    bool use24h = true;
    int warnMinutes = 10;   // after this the age turns orange
    int staleMinutes = 15;  // after this: struck through, no arrow, "NO NEW BG", carbs and insulin gray
    int hideMinutes = 60;   // after this the old value is not shown at all ("---")
    const char* title = "";     // Setup / Error / Waiting headline
    const char* line1 = "";
    const char* line2 = "";
    const char* line3 = "";
};

void renderBand(Adafruit_GFX& gfx, U8G2_FOR_ADAFRUIT_GFX& u8, int16_t bandTop, const ScreenState& s);
// Frees the memory the last frame's curves and forecast used (it is taken again on the next draw).
void renderReleaseCache();
