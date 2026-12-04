#include "Settings.h"

#include "Board.h"

Settings settings;

namespace {

PanelConfig boardPanel();

// Limits must stay ordered, or the colors and the graph band make no sense.
void sanitize(Settings& s) {
    Limits& l = s.limits;
    if (!(l.urgentLow >= 40 && l.urgentLow < l.low && l.low < l.high && l.high < l.urgentHigh && l.urgentHigh <= 400)) {
        l = Limits();
    }
    if (s.brightness < 5) s.brightness = 5;
    if (s.brightness > 100) s.brightness = 100;
    if (s.timezone.length() == 0) s.timezone = "UTC0";
    if (s.nightStart >= 24 * 60) s.nightStart = 22 * 60;
    if (s.nightEnd >= 24 * 60) s.nightEnd = 6 * 60;
    if (s.nightBrightness > 100) s.nightBrightness = 100;
    if (!panelConfigValid(s.panel)) s.panel = boardPanel();
    if (s.iobMinutes < 120 || s.iobMinutes > 480) s.iobMinutes = 300;
    if (s.isf > 400) s.isf = 35;
    if (s.carbRatio > 100) s.carbRatio = 5;
    if (s.carbMinutes < 60 || s.carbMinutes > 480) s.carbMinutes = 300;
    if (s.carbPeakMin < 15 || s.carbPeakMin >= s.carbMinutes) s.carbPeakMin = s.carbMinutes / 5;
    if (s.insulinDiaMin < 120 || s.insulinDiaMin > 360) s.insulinDiaMin = 240;
    if (s.insulinPeakMin < 30 || s.insulinPeakMin > s.insulinDiaMin / 2) s.insulinPeakMin = 75;
    if (s.staleMinutes < 6 || s.staleMinutes > 60) s.staleMinutes = 15;
}

PanelConfig boardPanel() {
    PanelConfig c;
    c.sclk = GTV_TFT_SCLK;
    c.mosi = GTV_TFT_MOSI;
    c.cs = GTV_TFT_CS;
    c.dc = GTV_TFT_DC;
    c.rst = GTV_TFT_RST;
    c.mode = GTV_SPI_MODE;
    c.hz = GTV_SPI_HZ;
    c.invert = GTV_TFT_INVERT;
    c.rotation = GTV_TFT_ROTATION;
    return c;
}

}  // namespace

bool panelConfigValid(const PanelConfig& c) {
    static const int8_t ok[] = {0, 2, 4, 12, 13, 14, 15, 16};
    auto allowed = [](int8_t pin, bool optional) {
        if (pin < 0) return optional;
        if (pin == GTV_BACKLIGHT) return false;
        for (int8_t o : ok)
            if (o == pin) return true;
        return false;
    };
    if (!allowed(c.sclk, false) || !allowed(c.mosi, false) || !allowed(c.dc, false) || !allowed(c.cs, true) ||
        !allowed(c.rst, true))
        return false;
    const int8_t pins[] = {c.sclk, c.mosi, c.cs, c.dc, c.rst};
    for (int i = 0; i < 5; i++)
        for (int j = i + 1; j < 5; j++)
            if (pins[i] >= 0 && pins[i] == pins[j]) return false;
    return (c.mode == 0 || c.mode == 3) && c.hz >= 1000000 && c.hz <= 80000000 && c.rotation < 4;
}

#include <ArduinoJson.h>
#include <LittleFS.h>

static const char* SETTINGS_FILE = "/settings.json";

void Settings::load() {
    panel = boardPanel();
    if (!LittleFS.begin()) return;
    File f = LittleFS.open(SETTINGS_FILE, "r");
    if (!f) return;
    JsonDocument doc;
    if (deserializeJson(doc, f) == DeserializationError::Ok) {
        wifiSsid = doc["ssid"] | "";
        wifiPassword = doc["wifipw"] | "";
        dexcomUsername = doc["dexuser"] | "";
        dexcomPassword = doc["dexpw"] | "";
        region = static_cast<DexcomRegion>(doc["region"] | 0);
        source = static_cast<DataSource>(doc["src"] | 0);
        nsUrl = doc["nsurl"] | "";
        nsToken = doc["nstoken"] | "";
        showTreatments = doc["treat"] | true;
        iobMinutes = doc["iobmin"] | 300;
        isf = doc["isf"] | isf;
        carbRatio = doc["cr"] | carbRatio;
        carbMinutes = doc["carbmin"] | carbMinutes;
        carbPeakMin = doc["cpeak"] | carbPeakMin;
        insulinDiaMin = doc["idia"] | insulinDiaMin;
        insulinPeakMin = doc["ipeak"] | insulinPeakMin;
        basalSchedule = doc["sched"] | basalSchedule.c_str();
        forecast = doc["forecast"] | forecast;
        staleMinutes = doc["stale"] | staleMinutes;
        units = static_cast<Units>(doc["units"] | 0);
        limits.urgentLow = doc["ulow"] | 55;
        limits.low = doc["low"] | 70;
        limits.high = doc["high"] | 180;
        limits.urgentHigh = doc["uhigh"] | 250;
        use24h = doc["h24"] | false;
        timezone = doc["tz"] | timezone.c_str();
        brightness = doc["bright"] | 80;
        adminPassword = doc["adminpw"] | "";
        nightDim = doc["ndim"] | false;
        nightStart = doc["nstart"] | 22 * 60;
        nightEnd = doc["nend"] | 6 * 60;
        nightBrightness = doc["nbright"] | 10;
        JsonObject pc = doc["panel"];
        if (!pc.isNull()) {
            panel.sclk = pc["sclk"] | panel.sclk;
            panel.mosi = pc["mosi"] | panel.mosi;
            panel.cs = pc["cs"] | panel.cs;
            panel.dc = pc["dc"] | panel.dc;
            panel.rst = pc["rst"] | panel.rst;
            panel.mode = pc["mode"] | panel.mode;
            panel.hz = pc["hz"] | panel.hz;
            panel.invert = pc["inv"] | panel.invert;
            panel.rotation = pc["rot"] | panel.rotation;
        }
    }
    f.close();
    sanitize(*this);
}

void Settings::save() const {
    JsonDocument doc;
    doc["ssid"] = wifiSsid;
    doc["wifipw"] = wifiPassword;
    doc["dexuser"] = dexcomUsername;
    doc["dexpw"] = dexcomPassword;
    doc["region"] = static_cast<uint8_t>(region);
    doc["src"] = static_cast<uint8_t>(source);
    doc["nsurl"] = nsUrl;
    doc["nstoken"] = nsToken;
    doc["treat"] = showTreatments;
    doc["iobmin"] = iobMinutes;
    doc["isf"] = isf;
    doc["cr"] = carbRatio;
    doc["carbmin"] = carbMinutes;
    doc["cpeak"] = carbPeakMin;
    doc["idia"] = insulinDiaMin;
    doc["ipeak"] = insulinPeakMin;
    doc["sched"] = basalSchedule;
    doc["forecast"] = forecast;
    doc["stale"] = staleMinutes;
    doc["units"] = static_cast<uint8_t>(units);
    doc["ulow"] = limits.urgentLow;
    doc["low"] = limits.low;
    doc["high"] = limits.high;
    doc["uhigh"] = limits.urgentHigh;
    doc["h24"] = use24h;
    doc["tz"] = timezone;
    doc["bright"] = brightness;
    doc["adminpw"] = adminPassword;
    doc["ndim"] = nightDim;
    doc["nstart"] = nightStart;
    doc["nend"] = nightEnd;
    doc["nbright"] = nightBrightness;
    JsonObject pc = doc["panel"].to<JsonObject>();
    pc["sclk"] = panel.sclk;
    pc["mosi"] = panel.mosi;
    pc["cs"] = panel.cs;
    pc["dc"] = panel.dc;
    pc["rst"] = panel.rst;
    pc["mode"] = panel.mode;
    pc["hz"] = panel.hz;
    pc["inv"] = panel.invert;
    pc["rot"] = panel.rotation;
    File f = LittleFS.open(SETTINGS_FILE, "w");
    if (!f) return;
    serializeJson(doc, f);
    f.close();
}

void Settings::clear() {
    LittleFS.remove(SETTINGS_FILE);
    *this = Settings();
    panel = boardPanel();
}
