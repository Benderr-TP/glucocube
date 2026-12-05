// Renders every screen with the firmware's own drawing code into PPM images: make -C test/host preview
// The screen is drawn in bands, exactly as on the device, so band seams would show up here too.
#include <Adafruit_GFX.h>
#include <U8g2_for_Adafruit_GFX.h>

#include <cmath>
#include <cstdio>
#include <vector>

#include "Basal.h"
#include "Render.h"

static const int BAND_H = 40;  // the firmware's band height
static const int64_t NOW = 1795430000;

static void writePpm(const char* path, const std::vector<uint16_t>& px) {
    FILE* f = fopen(path, "wb");
    fprintf(f, "P6\n240 240\n255\n");
    for (uint16_t c : px) {
        const uint8_t rgb[3] = {(uint8_t)(((c >> 11) & 0x1F) * 255 / 31), (uint8_t)(((c >> 5) & 0x3F) * 255 / 63),
                                (uint8_t)((c & 0x1F) * 255 / 31)};
        fwrite(rgb, 1, 3, f);
    }
    fclose(f);
}

static void render(const char* name, const ScreenState& s) {
    std::vector<uint16_t> screen(240 * 240);
    GFXcanvas16 band(240, BAND_H);
    U8G2_FOR_ADAFRUIT_GFX u8;
    for (int top = 0; top < 240; top += BAND_H) {
        renderBand(band, u8, top, s);
        for (int y = 0; y < BAND_H && top + y < 240; y++) {
            for (int x = 0; x < 240; x++) screen[(top + y) * 240 + x] = band.getBuffer()[y * 240 + x];
        }
    }
    char path[128];
    snprintf(path, sizeof path, "build/%s.ppm", name);
    writePpm(path, screen);
    printf("wrote %s\n", path);
}

// Three hours of readings, one every 5 minutes, ending `ageMin` minutes before NOW.
static ReadingBuffer series(double (*f)(double), Trend trend, int ageMin = 2) {
    ReadingBuffer rb;
    for (int i = 36; i >= 0; i--) {
        const double t = i / 36.0;  // 1 = three hours ago, 0 = latest
        rb.add({NOW - ageMin * 60 - i * 300, (int16_t)lround(f(t)), i == 0 ? trend : Trend::Flat});
    }
    return rb;
}

static ScreenState base(const ReadingBuffer* rb) {
    ScreenState s;
    s.mode = ScreenMode::Glucose;
    s.readings = rb;
    s.now = NOW;
    s.clockValid = true;
    s.hour = 14;
    s.minute = 35;
    return s;
}

int main() {
    ReadingBuffer steady = series([](double t) { return 112 + 14 * sin(t * 7); }, Trend::Flat);
    ReadingBuffer rising = series([](double t) { return t > 0.4 ? 105 + 6 * sin(t * 9) : 105 + (0.4 - t) * 160; },
                                  Trend::FortyFiveUp);
    ReadingBuffer high = series([](double t) { return 150 + (1 - t) * 120; }, Trend::DoubleUp);
    ReadingBuffer falling = series([](double t) { return t > 0.35 ? 140 : 140 - (0.35 - t) * 250; }, Trend::DoubleDown);
    ReadingBuffer low = series([](double t) { return t > 0.2 ? 80 - (1 - t) * 10 : 50 - (0.2 - t) * 60; }, Trend::SingleDown);

    ScreenState s = base(&steady);
    render("01-steady", s);
    s = base(&rising);
    render("02-rising", s);
    s = base(&high);
    render("03-urgent-high", s);
    s = base(&falling);
    render("04-falling", s);
    s = base(&low);
    render("05-urgent-low-LOW", s);

    s = base(&rising);
    s.units = Units::MmolL;
    render("06-mmol", s);

    ReadingBuffer old = series([](double t) { return 125 + 10 * sin(t * 5); }, Trend::Flat, 23);
    s = base(&old);
    render("07-stale", s);

    s = base(&rising);
    s.view = View::LargeValue;
    s.use24h = false;
    render("08-large-view", s);

    s = base(&steady);
    s.view = View::LargeValue;
    render("12-large-steady", s);
    s = base(&falling);
    s.view = View::LargeValue;
    render("13-large-falling", s);
    s = base(&high);
    s.view = View::LargeValue;
    render("14-large-urgent-high", s);
    s = base(&old);
    s.view = View::LargeValue;
    render("15-large-stale", s);
    s = base(&low);
    s.view = View::LargeValue;
    render("16-large-LOW", s);

    // Nightscout / Gluroo: boluses, carbs, the active carbs | IOB pill, estimate, carb and insulin curves,
    // forecast and stale data, with the default CF / CR / basal schedule.
    static uint16_t sched[48];
    parseBasalSchedule("0:00=2.2,6:30=1.8,12:00=2.2,17:00=2.2,22:00=2.1", sched);
    auto gluroo = [&](ScreenState st) {
        st.isf = 35;
        st.carbRatio = 5;
        st.schedCenti = sched;
        st.utcOffset = -6 * 3600;
        return st;
    };
    // Gluroo sends its own IOB; here it is worked out from the scene's boluses (5 h insulin).
    auto glurooIob = [](ScreenState& st) {
        st.haveDeviceIob = true;
        st.deviceIobCenti = iobCenti(*st.treatments, NOW, 300);
    };
    auto treat = [](TreatmentBuffer& tb, int minAgo, double units, int carbs, const char* tag, bool automatic = false) {
        Treatment t;
        t.epoch = NOW - minAgo * 60;
        t.insulinCenti = (uint16_t)lround(units * 100);
        t.carbs = (uint16_t)carbs;
        t.automatic = automatic;
        snprintf(t.tag, sizeof t.tag, "%s", tag);
        tb.add(t);
    };
    ReadingBuffer meal = series([](double t) { return t > 0.62 ? 118 + 3 * sin(t * 9) : t > 0.4 ? 118 + (0.62 - t) * 250 : 173 - (0.4 - t) * 115; },
                                Trend::FortyFiveDown);
    TreatmentBuffer mealT;
    treat(mealT, 112, 6.5, 0, "");
    treat(mealT, 110, 0, 45, "Pizza, 2 slices");
    treat(mealT, 75, 0.6, 0, "", true);
    treat(mealT, 50, 0.4, 0, "", true);
    treat(mealT, 30, 0, 15, "Apple");
    s = gluroo(base(&meal));
    s.treatments = &mealT;
    glurooIob(s);
    render("17-ns-meal", s);

    ReadingBuffer corr = series([](double t) { return t > 0.7 ? 200 + (1 - t) * 50 : 215 - (0.7 - t) * 105; }, Trend::FortyFiveDown);
    TreatmentBuffer corrT;
    treat(corrT, 300, 5.0, 60, "Breakfast");
    treat(corrT, 160, 0.5, 0, "", true);
    treat(corrT, 125, 2.8, 0, "");
    treat(corrT, 95, 0.3, 0, "", true);
    s = gluroo(base(&corr));
    s.treatments = &corrT;
    glurooIob(s);
    render("18-ns-correction", s);

    TreatmentBuffer noneT;
    s = gluroo(base(&steady));
    s.treatments = &noneT;
    render("19-ns-no-insulin", s);

    // Basal: on schedule, then Control-IQ raising it after the meal.
    BasalBuffer mealB;
    for (int m = 400; m >= 0; m -= 15) {
        BasalRate br;
        br.epoch = (uint32_t)(NOW - m * 60);
        br.centi = m < 100 && m > 40 ? 330 : 220;
        mealB.add(br);
    }
    // A meal 40 minutes ago, bolused late: rising, carbs still outpacing insulin.
    ReadingBuffer lunch = series([](double t) { return t > 0.24 ? 112 + 4 * sin(t * 11) : 112 + (0.24 - t) * 330; },
                                 Trend::FortyFiveUp);
    TreatmentBuffer lunchT;
    treat(lunchT, 42, 0, 60, "Pasta");
    treat(lunchT, 30, 8.0, 0, "");
    treat(lunchT, 150, 0.5, 0, "", true);
    s = gluroo(base(&lunch));
    s.treatments = &lunchT;
    glurooIob(s);
    s.basals = &mealB;
    render("20-gluroo-meal-rising", s);

    // Big correction on board after a high: the forecast heads for a low.
    ReadingBuffer drop = series([](double t) { return t > 0.5 ? 240 + (1 - t) * 30 : 255 - (0.5 - t) * 190; },
                                Trend::SingleDown);
    TreatmentBuffer dropT;
    treat(dropT, 95, 6.0, 0, "");
    treat(dropT, 50, 2.0, 0, "");
    s = gluroo(base(&drop));
    s.treatments = &dropT;
    glurooIob(s);
    s.basals = &mealB;
    render("21-gluroo-forecast-low", s);

    // Gluroo's own IOB (negative: basal withheld) and nothing else on board.
    s = gluroo(base(&steady));
    s.treatments = &noneT;
    s.haveDeviceIob = true;
    s.deviceIobCenti = -40;
    render("22-gluroo-negative-iob", s);

    // The phone lost the pump/sensor 23 minutes ago: NO NEW BG, gray pill, hatched gap, no forecast.
    ReadingBuffer lost = series([](double t) { return 150 + (1 - t) * 30; }, Trend::FortyFiveUp, 23);
    s = gluroo(base(&lost));
    s.treatments = &lunchT;
    glurooIob(s);
    s.basals = &mealB;
    render("23-gluroo-stale", s);

    // Over an hour with nothing new: the value is not shown at all.
    ReadingBuffer gone = series([](double t) { return 150 + (1 - t) * 30; }, Trend::Flat, 75);
    s = gluroo(base(&gone));
    s.treatments = &lunchT;
    glurooIob(s);
    render("24-gluroo-no-data-75min", s);
    s.view = View::LargeValue;
    render("25-large-no-data-75min", s);

    // BG is current but Gluroo's IOB has not refreshed: no estimate.
    s = gluroo(base(&lunch));
    s.treatments = &lunchT;
    s.basals = &mealB;
    s.haveDeviceIob = true;
    s.deviceIobCenti = 720;
    s.iobStale = true;
    render("26-gluroo-iob-old", s);

    // Forecast off: the estimate uses BG - IOB x CF + AC x CF / CR.
    s = gluroo(base(&lunch));
    s.treatments = &lunchT;
    glurooIob(s);
    s.basals = &mealB;
    s.forecast = false;
    render("27-gluroo-forecast-off", s);

    // 12 minutes old: the age turns orange before the stale limit.
    ReadingBuffer late = series([](double t) { return 130 + 10 * sin(t * 4); }, Trend::Flat, 12);
    s = gluroo(base(&late));
    s.treatments = &lunchT;
    glurooIob(s);
    s.basals = &mealB;
    render("28-gluroo-12min-warn", s);

    s = base(nullptr);
    s.mode = ScreenMode::Setup;
    s.clockValid = false;
    s.title = "Welcome to GlucoCube";
    s.line1 = "On your phone, join WiFi";
    s.line2 = "\"GlucoCube-Setup\" and open";
    s.line3 = "http://192.168.4.1";
    render("09-setup", s);

    s = base(nullptr);
    s.mode = ScreenMode::Error;
    s.title = "Dexcom login failed";
    s.line1 = "Check the username and";
    s.line2 = "password in settings:";
    s.line3 = "http://192.168.4.47";
    render("10-error", s);

    s = base(nullptr);
    s.mode = ScreenMode::Waiting;
    s.title = "Waiting for Dexcom";
    s.line1 = "Connected to HomeWiFi";
    s.line2 = "Settings at";
    s.line3 = "http://192.168.4.47";
    render("11-waiting", s);
    return 0;
}
