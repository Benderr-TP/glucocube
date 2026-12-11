// User settings, kept in a LittleFS file in flash.
#pragma once

#include <Arduino.h>

#include "Glucose.h"
#include "Hotspot.h"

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
    String siteHost;   // "example.com" or "example.com:8443"; always HTTPS
    String siteToken;  // read-only API token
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
    // Password for the settings and update pages once the device is on your WiFi. Without one the
    // clock stays in setup mode.
    String adminPassword;
    // WiFi password of the setup hotspot. The shared default is replaced when the hotspot first opens.
    String hotspotPassword = DEFAULT_HOTSPOT_PASSWORD;
    PanelConfig panel;        // filled from Board.h in load() unless saved

    bool hasWifi() const { return wifiSsid.length() > 0; }
    bool hasSource() const { return siteHost.length() > 0 && siteToken.length() > 0; }

    void load();
    void save() const;
    void clear();
    // Erases the whole settings area of the flash, so a deleted file cannot be read back from the
    // chip. Takes a few seconds; the file system is made afresh on the next start.
    static void wipeStorage();
};

extern Settings settings;

// True when every pin is one the board can safely drive for the panel (never flash, UART or the
// backlight pin) and no pin is used twice. A wrong but valid choice only leaves the screen dark.
bool panelConfigValid(const PanelConfig& c);
