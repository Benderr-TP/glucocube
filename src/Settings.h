// User settings, kept in a LittleFS file in flash.
#pragma once

#include <Arduino.h>

#include "Glucose.h"

enum class DexcomRegion : uint8_t { US, OutsideUS };

// Where glucose comes from. Nightscout also covers Gluroo Global Connect and brings boluses and carbs.
enum class DataSource : uint8_t { Dexcom, Nightscout };

// How the panel is wired. Defaults come from Board.h; the display test API can change them at run
// time (and save them) for clones that are wired differently. -1 = not connected.
struct PanelConfig {
    int8_t sclk = -1, mosi = -1, cs = -1, dc = -1, rst = -1;
    uint8_t mode = 3;         // SPI mode 0 or 3
    uint32_t hz = 40000000;   // SPI clock (hardware SPI only)
    bool invert = true;       // IPS panels need colour inversion on
    uint8_t rotation = 0;     // 0-3
};

struct Settings {
    String wifiSsid;
    String wifiPassword;
    String dexcomUsername;
    String dexcomPassword;
    DexcomRegion region = DexcomRegion::US;
    DataSource source = DataSource::Dexcom;
    String nsUrl;            // for example https://abc123.ns.gluroo.com
    String nsToken;          // access token / API secret (optional for open sites)
    bool showTreatments = true;  // boluses, carbs and IOB from Nightscout
    uint16_t iobMinutes = 300;   // insulin duration for IOB
    // For the active carbs, the carb and insulin curves on the graph, and the BG forecast. The defaults are
    // the pump profile GlucoCube was built with; change them to your own.
    uint16_t isf = 35;           // correction factor, mg/dL per unit (0 = no estimate or forecast)
    uint16_t carbRatio = 5;      // grams per unit
    uint16_t carbMinutes = 300;  // carbs are absorbed over this
    uint16_t carbPeakMin = 60;   // fastest absorption this long after eating
    uint16_t insulinDiaMin = 240;  // insulin activity curve
    uint16_t insulinPeakMin = 75;
    String basalSchedule = "0:00=2.2,6:30=1.8,12:00=2.2,17:00=2.2,22:00=2.1";  // local time, u/hr
    bool forecast = true;        // forecast BG line for the next hour, and the estimate
    uint8_t staleMinutes = 15;   // BG older than this is shown as stale ("NO NEW BG")
    Units units = Units::MgDl;
    Limits limits;
    bool use24h = false;
    // POSIX TZ string; the settings page offers a list. Default: US Central.
    String timezone = "CST6CDT,M3.2.0,M11.1.0";
    uint8_t brightness = 80;  // percent, daytime (or all day when night dimming is off)
    // Night dimming: between nightStart and nightEnd (minutes after local midnight) the screen uses
    // nightBrightness instead. 0 turns the backlight off.
    bool nightDim = false;
    uint16_t nightStart = 22 * 60;
    uint16_t nightEnd = 6 * 60;
    uint8_t nightBrightness = 10;
    // Optional password for the settings and update pages once the device is on your WiFi.
    String adminPassword;
    PanelConfig panel;        // filled from Board.h in load() unless saved

    bool hasWifi() const { return wifiSsid.length() > 0; }
    bool hasDexcom() const { return dexcomUsername.length() > 0 && dexcomPassword.length() > 0; }
    bool hasNightscout() const { return nsUrl.length() > 0; }
    bool hasSource() const { return source == DataSource::Nightscout ? hasNightscout() : hasDexcom(); }

    void load();
    void save() const;
    void clear();
};

extern Settings settings;

// True when every pin is one the board can safely drive for the panel (never flash, UART or the
// backlight pin) and no pin is used twice. A wrong but valid choice only leaves the screen dark.
bool panelConfigValid(const PanelConfig& c);
