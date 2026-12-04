#include "Render.h"

#include <math.h>

#include <new>

#include "Forecast.h"

namespace {

constexpr int16_t W = 240;
constexpr int16_t H = 240;

// RGB565
constexpr uint16_t BLACK = 0x0000;
constexpr uint16_t WHITE = 0xFFFF;
constexpr uint16_t GRAY = 0x8410;
constexpr uint16_t DIM = 0x4208;
constexpr uint16_t FAINT = 0x2104;
constexpr uint16_t GREEN = 0x07E0;
constexpr uint16_t YELLOW = 0xFFE0;
constexpr uint16_t RED = 0xF800;
constexpr uint16_t ORANGE = 0xFD20;
constexpr uint16_t BAND = 0x0140;          // dark green: the target range on the graph
constexpr uint16_t BAND_EDGE = 0x0300;
constexpr uint16_t INSULIN = 0x4D3F;       // #4DA6FF: boluses
constexpr uint16_t INSULIN_AUTO = 0x2B76;  // #2F6FB0: automatic boluses
constexpr uint16_t INSULIN_LINE = 0x7DBC;  // #78B4E6: insulin activity curve
constexpr uint16_t PILL_INSULIN = 0xAEBD;  // #ADD8E6: IOB half of the pill
constexpr uint16_t CARBS = 0xEB54;         // #E86AA0 pink: carbs, active carbs
constexpr uint16_t CARBS_FILL = 0x48E6;    // #4A1F33 dark pink: the carb absorption area
constexpr uint16_t CARB_GAP = 0xFA74;      // #FF4FA0 hot pink: carbs outpacing insulin
constexpr uint16_t PILL_TEXT = 0x10A2;     // #151515
constexpr uint16_t LIGHT = 0xC618;         // food tags

// Layout of the value-and-graph view.
constexpr int16_t TOP_BAR_H = 26;
constexpr int16_t GRAPH_TOP = 132;
constexpr int16_t GRAPH_BOTTOM = 236;
constexpr int16_t GRAPH_LEFT = 4;
constexpr int16_t GRAPH_RIGHT = 235;
constexpr int16_t BELL_H = 30;  // carb and insulin curves: the bottom of the graph

uint16_t levelColor(Level l) {
    switch (l) {
        case Level::UrgentLow:
        case Level::UrgentHigh:
            return RED;
        case Level::Low:
        case Level::High:
            return YELLOW;
        default:
            return GREEN;
    }
}

// Everything below works in screen coordinates; this turns them into band coordinates.
struct Band {
    Adafruit_GFX& g;
    U8G2_FOR_ADAFRUIT_GFX& u8;
    int16_t top;
    int16_t height;

    bool touches(int16_t y0, int16_t y1) const { return y1 >= top && y0 < top + height; }
    int16_t y(int16_t screenY) const { return screenY - top; }

    void fillRect(int16_t x, int16_t yy, int16_t w, int16_t h, uint16_t c) {
        if (touches(yy, yy + h)) g.fillRect(x, y(yy), w, h, c);
    }
    void roundRect(int16_t x, int16_t yy, int16_t w, int16_t h, int16_t r, uint16_t c) {
        if (touches(yy, yy + h)) g.fillRoundRect(x, y(yy), w, h, r, c);
    }
    void hline(int16_t x, int16_t yy, int16_t w, uint16_t c) {
        if (touches(yy, yy + 1)) g.drawFastHLine(x, y(yy), w, c);
    }
    void vline(int16_t x, int16_t yy, int16_t h, uint16_t c) {
        if (h > 0 && touches(yy, yy + h)) g.drawFastVLine(x, y(yy), h, c);
    }
    void pixel(int16_t x, int16_t yy, uint16_t c) {
        if (touches(yy, yy + 1)) g.drawPixel(x, y(yy), c);
    }
    void dot(int16_t x, int16_t yy, int16_t r, uint16_t c) {
        if (touches(yy - r, yy + r + 1)) g.fillCircle(x, y(yy), r, c);
    }
    void triangle(float x0, float y0, float x1, float y1, float x2, float y2, uint16_t c) {
        const float lo = fminf(y0, fminf(y1, y2)), hi = fmaxf(y0, fmaxf(y1, y2));
        if (!touches((int16_t)lo, (int16_t)hi + 1)) return;
        g.fillTriangle(lroundf(x0), y(lroundf(y0)), lroundf(x1), y(lroundf(y1)), lroundf(x2), y(lroundf(y2)), c);
    }

    // Text with its baseline at screen row `baseline`.
    int16_t textWidth(const uint8_t* font, const char* s) {
        u8.setFont(font);
        return u8.getUTF8Width(s);
    }
    void text(const uint8_t* font, int16_t x, int16_t baseline, const char* s, uint16_t c) {
        u8.setFont(font);
        u8.setFontMode(1);  // transparent: setFont() turns it off whenever the font changes
        const int16_t asc = u8.getFontAscent(), desc = u8.getFontDescent();
        if (!touches(baseline - asc, baseline - desc + 1)) return;
        u8.setForegroundColor(c);
        u8.setCursor(x, y(baseline));
        u8.print(s);
    }
    void textCentered(const uint8_t* font, int16_t cx, int16_t baseline, const char* s, uint16_t c) {
        text(font, cx - textWidth(font, s) / 2, baseline, s, c);
    }
    void textRight(const uint8_t* font, int16_t right, int16_t baseline, const char* s, uint16_t c) {
        text(font, right - textWidth(font, s), baseline, s, c);
    }
};

// Degrees clockwise from pointing right; NAN when there is no arrow to draw.
float trendAngle(Trend t) {
    switch (t) {
        case Trend::DoubleUp:
        case Trend::SingleUp:
            return -90;
        case Trend::FortyFiveUp:
            return -45;
        case Trend::Flat:
            return 0;
        case Trend::FortyFiveDown:
            return 45;
        case Trend::SingleDown:
        case Trend::DoubleDown:
            return 90;
        default:
            return NAN;
    }
}

// A solid arrow of length `len` centred on (cx, cy).
void arrow(Band& b, float cx, float cy, float len, float deg, uint16_t c) {
    const float a = deg * (float)M_PI / 180.0f;
    const float dx = cosf(a), dy = sinf(a);   // along the arrow
    const float px = -dy, py = dx;            // across it
    const float head = len * 0.5f, headHalf = len * 0.36f, shaftHalf = len * 0.12f;
    const float tipX = cx + dx * len / 2, tipY = cy + dy * len / 2;
    const float tailX = cx - dx * len / 2, tailY = cy - dy * len / 2;
    const float neckX = tipX - dx * head, neckY = tipY - dy * head;
    b.triangle(tailX + px * shaftHalf, tailY + py * shaftHalf, tailX - px * shaftHalf, tailY - py * shaftHalf,
               neckX + px * shaftHalf, neckY + py * shaftHalf, c);
    b.triangle(tailX - px * shaftHalf, tailY - py * shaftHalf, neckX - px * shaftHalf, neckY - py * shaftHalf,
               neckX + px * shaftHalf, neckY + py * shaftHalf, c);
    b.triangle(tipX, tipY, neckX + px * headHalf, neckY + py * headHalf, neckX - px * headHalf, neckY - py * headHalf, c);
}

// One arrow, or two side by side for the double trends.
void trendArrows(Band& b, float cx, float cy, float len, Trend t, uint16_t c) {
    const float deg = trendAngle(t);
    if (isnan(deg)) return;
    if (t == Trend::DoubleUp || t == Trend::DoubleDown) {
        const float gap = len * 0.42f;
        arrow(b, cx - gap, cy, len, deg, c);
        arrow(b, cx + gap, cy, len, deg, c);
    } else {
        arrow(b, cx, cy, len, deg, c);
    }
}

void formatClock(const ScreenState& s, char* out, size_t len) {
    if (!s.clockValid) {
        snprintf(out, len, "--:--");
    } else if (s.use24h) {
        snprintf(out, len, "%02d:%02d", s.hour, s.minute);
    } else {
        const int h = s.hour % 12 == 0 ? 12 : s.hour % 12;
        snprintf(out, len, "%d:%02d %s", h, s.minute, s.hour < 12 ? "AM" : "PM");
    }
}

int ageMinutes(const ScreenState& s) {
    if (!s.clockValid || s.readings == nullptr || s.readings->empty()) return -1;
    const int64_t age = s.now - s.readings->latest().epoch;
    return age < 0 ? 0 : (int)(age / 60);
}

void formatAge(int minutes, char* out, size_t len) {
    if (minutes < 0) {
        snprintf(out, len, " ");
    } else if (minutes == 0) {
        snprintf(out, len, "now");
    } else if (minutes < 60) {
        snprintf(out, len, "%d min ago", minutes);
    } else {
        snprintf(out, len, "%d h ago", minutes / 60);
    }
}

// "23 min", "1h 05m"
void formatGap(int minutes, char* out, size_t len) {
    if (minutes < 60) {
        snprintf(out, len, "%d min", minutes);
    } else {
        snprintf(out, len, "%dh %02dm", minutes / 60, minutes % 60);
    }
}

// "2.3u", "-0.4u", "0u"
void formatUnits(int centi, char* out, size_t len) {
    const int tenths = centi >= 0 ? (centi + 5) / 10 : -((-centi + 5) / 10);
    const int a = tenths < 0 ? -tenths : tenths;
    if (a == 0) {
        snprintf(out, len, "0u");
    } else {
        snprintf(out, len, "%s%d.%du", tenths < 0 ? "-" : "", a / 10, a % 10);
    }
}

bool showsTreatments(const ScreenState& s) { return s.treatments != nullptr && s.clockValid; }

// Insulin on board as shown: Gluroo's own figure when it sends one, else counted from the boluses.
int iobNow(const ScreenState& s) {
    if (s.haveDeviceIob) return s.deviceIobCenti;
    return iobCenti(*s.treatments, s.now, s.iobMinutes);
}

// --- Graph geometry: history up to now, then (with treatments) a strip of the future for the forecast.

int futureMin(const ScreenState& s) { return showsTreatments(s) ? s.futureMinutes : 0; }
float pxPerSecond(const ScreenState& s) {
    return (float)(GRAPH_RIGHT - GRAPH_LEFT) / (HISTORY_SECONDS + futureMin(s) * 60);
}
int16_t nowX(const ScreenState& s) { return GRAPH_RIGHT - (int16_t)lroundf(futureMin(s) * 60 * pxPerSecond(s)); }
int16_t timeX(const ScreenState& s, int64_t epoch) {
    return nowX(s) - (int16_t)lroundf((s.now - epoch) * pxPerSecond(s));
}
int64_t xTime(const ScreenState& s, int16_t x) { return s.now + (int64_t)lroundf((x - nowX(s)) / pxPerSecond(s)); }

// --- Per-frame work. The screen is drawn in a dozen bands; the curves and the forecast are worked out
// once, when the top band is drawn, and kept here for the rest.

struct Frame {
    bool bells = false;
    uint8_t* carb = nullptr;     // carbs absorbed, g/h, per graph column (capped at 255); on the heap
    uint8_t* insulin = nullptr;  // insulin acting x carb ratio, g/h
    float bellMax = 30;   // g/h at the top of the curve area
    int forecastN = 0;    // forecast BG, one value per 5 minutes after the latest reading
    int16_t forecastBg[24];
    bool haveEst = false;
    int est = 0;          // estimated BG once the active carbs and insulin have acted
};
Frame frame;
// The curves and the model live on the heap only while the screen is drawn: renderReleaseCache() hands
// the memory back before each fetch, when TLS needs every byte.
Forecast* model = nullptr;

bool allocCache() {
    if (model == nullptr) model = new (std::nothrow) Forecast;
    if (frame.carb == nullptr) frame.carb = new (std::nothrow) uint8_t[W];
    if (frame.insulin == nullptr) frame.insulin = new (std::nothrow) uint8_t[W];
    return model != nullptr && frame.carb != nullptr && frame.insulin != nullptr;
}

uint8_t clampByte(float v) { return v <= 0 ? 0 : v >= 255 ? 255 : (uint8_t)lroundf(v); }

void prepareFrame(const ScreenState& s) {
    frame.bells = false;
    frame.forecastN = 0;
    frame.haveEst = false;
    if (s.mode != ScreenMode::Glucose || s.readings == nullptr || s.readings->empty() || !showsTreatments(s)) return;
    if (!allocCache()) return;  // short of memory: no curves or forecast this time
    Forecast& model = *::model;

    ForecastInputs in;
    in.treatments = s.treatments;
    in.basals = s.basals;
    in.schedCenti = s.schedCenti;
    in.utcOffset = s.utcOffset;
    in.carbMinutes = s.carbMinutes;
    in.carbPeakMin = s.carbPeakMin;
    in.insulinDiaMin = s.insulinDiaMin;
    in.insulinPeakMin = s.insulinPeakMin;
    in.iobMinutes = s.iobMinutes;
    in.isf = s.isf;
    in.carbRatio = s.carbRatio;
    in.now = s.now;
    model.prepare(in);

    // Curves for the graph; the scale is 30 g/h, or the next of 40/60/80/120 so nothing is cut off.
    float top = 0;
    for (int16_t x = GRAPH_LEFT; x <= GRAPH_RIGHT; x++) {
        const int64_t t = xTime(s, x);
        frame.carb[x] = clampByte(model.carbRate(t));
        frame.insulin[x] = s.carbRatio > 0 ? clampByte(model.insulinActivity(t) * s.carbRatio) : 0;
        if (frame.carb[x] > top) top = frame.carb[x];
        if (frame.insulin[x] > top) top = frame.insulin[x];
    }
    static const float steps[] = {30, 40, 60, 80, 120};
    frame.bellMax = steps[4];
    for (float v : steps) {
        if (top <= v) {
            frame.bellMax = v;
            break;
        }
    }
    frame.bells = true;

    if (!model.canForecast() || ageMinutes(s) >= s.staleMinutes) return;  // never project from an old value
    const Reading& r = s.readings->latest();
    if (s.forecast) {
        const float perGram = (float)s.isf / s.carbRatio;
        const int64_t end = s.now + (int64_t)futureMin(s) * 60;
        float bg = r.mgdl;
        for (int64_t t = r.epoch + 300; t <= end && frame.forecastN < 24; t += 300) {
            bg += model.netRate(t - 150) * (5.0f / 60.0f) * perGram;
            if (bg < 39) bg = 39;
            if (bg > 401) bg = 401;
            frame.forecastBg[frame.forecastN++] = (int16_t)lroundf(bg);
        }
        // "est." is where the forecast ends up once everything active has acted, so the two always agree.
        const int64_t until = model.activeUntil();
        frame.est = (int)lroundf(model.at(r, until > s.now ? until : s.now));
    } else {
        // Without the forecast: BG - IOB x CF + AC x CF / CR.
        const int ac = carbsOnBoard(*s.treatments, s.now, s.carbMinutes, s.carbPeakMin);
        frame.est = (int)lroundf(r.mgdl - iobNow(s) / 100.0f * s.isf + ac * (float)s.isf / s.carbRatio);
    }
    if (frame.est < 39) frame.est = 39;
    if (frame.est > 401) frame.est = 401;
    frame.haveEst = true;
}

// --- Drawing.

void drawTopBar(Band& b, const ScreenState& s) {
    if (!b.touches(0, TOP_BAR_H)) return;
    char clock[12], age[16];
    formatClock(s, clock, sizeof clock);
    b.text(u8g2_font_helvB14_tf, 6, 19, clock, WHITE);
    const int minutes = ageMinutes(s);
    formatAge(minutes, age, sizeof age);
    b.textRight(u8g2_font_helvR12_tf, 234, 18, age, minutes >= s.warnMinutes ? ORANGE : GRAY);
    b.hline(0, TOP_BAR_H, W, FAINT);
}

// The latest value, in its range color; gray and struck through once it is stale, and "---" once it is
// too old to show at all.
void drawValue(Band& b, const ScreenState& s, const uint8_t* digitsFont, const uint8_t* wordFont, int16_t x,
               int16_t baseline, bool centered, bool stale) {
    const Reading& r = s.readings->latest();
    char value[8];
    formatGlucose(r.mgdl, s.units, value, sizeof value);
    const bool hidden = ageMinutes(s) >= s.hideMinutes;
    const bool word = hidden || r.mgdl <= 39 || r.mgdl >= 401;
    if (hidden) snprintf(value, sizeof value, "---");
    const uint8_t* font = word ? wordFont : digitsFont;
    const uint16_t color = stale ? GRAY : levelColor(levelOf(r.mgdl, s.limits));
    if (centered) {
        b.textCentered(font, x, baseline, value, color);
    } else {
        b.text(font, x, baseline, value, color);
    }
    if (stale && !hidden) {
        // A line through the number, so an old value is never read as current.
        const int16_t w = b.textWidth(font, value);
        const int16_t left = centered ? x - w / 2 : x;
        b.fillRect(left - 4, baseline - 32, w + 8, 4, ORANGE);
    }
}

int16_t graphY(int mgdl, int top, int bottom, int lo, int hi) {
    if (mgdl < lo) mgdl = lo;
    if (mgdl > hi) mgdl = hi;
    return bottom - (int32_t)(mgdl - lo) * (bottom - top) / (hi - lo);
}

// Boluses hang from the top of the graph (height follows the dose); carbs sit on the bottom edge with
// their grams and food tag. Labels that would overlap move up a row, or are left out.
void drawTreatments(Band& b, const ScreenState& s, int16_t top, int16_t bottom) {
    const TreatmentBuffer& tb = *s.treatments;
    int16_t insRight = -100, carbRight[2] = {-100, -100};
    const int16_t xNow = nowX(s);
    for (size_t i = 0; i < tb.size(); i++) {
        const Treatment& t = tb[i];
        const int64_t age = s.now - t.epoch;
        if (age < 0 || age > HISTORY_SECONDS) continue;
        const int16_t x = timeX(s, t.epoch);
        if (t.insulinCenti) {
            int16_t h = (int16_t)(t.insulinCenti * 34 / 1000);
            if (h < 5) h = 5;
            if (h > 30) h = 30;
            const int16_t w = t.automatic ? 3 : 5;
            b.fillRect(x - w / 2, top + 12, w, t.automatic ? (h < 8 ? h : 8) : h, t.automatic ? INSULIN_AUTO : INSULIN);
            if (!t.automatic) {
                char u[8];
                const int tenths = (t.insulinCenti + 5) / 10;
                snprintf(u, sizeof u, "%d.%d", tenths / 10, tenths % 10);
                const int16_t lx = x + 4;
                const int16_t lw = b.textWidth(u8g2_font_helvB08_tf, u);
                if (lx > insRight + 2 && lx + lw <= xNow) {
                    b.text(u8g2_font_helvB08_tf, lx, top + 21, u, INSULIN);
                    insRight = lx + lw;
                }
            }
        }
        if (t.carbs) {
            b.triangle(x, bottom - 8, x - 4, bottom - 1, x + 4, bottom - 1, CARBS);
            char g[8];
            snprintf(g, sizeof g, "%ug", (unsigned)t.carbs);
            const int16_t gw = b.textWidth(u8g2_font_helvB08_tf, g);
            const int16_t tw = t.tag[0] ? b.textWidth(u8g2_font_helvR08_tf, t.tag) + 3 : 0;
            int16_t lx = x - gw / 2;
            if (lx < GRAPH_LEFT) lx = GRAPH_LEFT;
            for (int row = 0; row < 2; row++) {
                if (lx <= carbRight[row] + 3) continue;
                const int16_t base = bottom - 11 - row * 11;
                const bool withTag = tw && lx + gw + tw <= xNow;
                const int16_t right = lx + gw + (withTag ? tw : 0);
                if (right > xNow + 1) {
                    lx = xNow + 1 - gw;
                    if (lx <= carbRight[row] + 3) continue;
                }
                b.text(u8g2_font_helvB08_tf, lx, base, g, CARBS);
                if (withTag) b.text(u8g2_font_helvR08_tf, lx + gw + 3, base, t.tag, LIGHT);
                carbRight[row] = lx + gw + (withTag ? tw : 0);
                break;
            }
        }
    }
}

// Carbs absorbed (pink area) and insulin acting (light-blue line, in grams of carbs it covers per hour),
// along the bottom of the graph. Where carbs outpace insulin the gap is hot pink. Stippled or dashed past
// now, where it is projected.
void drawBells(Band& b, const ScreenState& s, int16_t bottom) {
    if (!frame.bells || !b.touches(bottom - BELL_H - 2, bottom + 1)) return;
    const int16_t xNow = nowX(s);
    const float scale = BELL_H / frame.bellMax;
    int16_t prevCarb = -1, prevIns = -1;
    for (int16_t x = GRAPH_LEFT; x <= GRAPH_RIGHT; x++) {
        const float cv = frame.carb[x] > frame.bellMax ? frame.bellMax : frame.carb[x];
        const float iv = frame.insulin[x] > frame.bellMax ? frame.bellMax : frame.insulin[x];
        const int16_t ch = (int16_t)lroundf(cv * scale), ih = (int16_t)lroundf(iv * scale);
        const int16_t cy = bottom - ch, iy = bottom - ih;
        const bool solid = x <= xNow || x % 2 == 0;
        if (ch > 0) {
            if (solid) b.vline(x, cy, ch, CARBS_FILL);
            if (cy < iy - 1 && solid) b.vline(x, cy + 1, iy - cy - 1, CARB_GAP);
            const int16_t a = prevCarb < 0 ? cy : (prevCarb < cy ? prevCarb : cy);
            const int16_t c = prevCarb < 0 ? cy : (prevCarb < cy ? cy : prevCarb);
            b.vline(x, a, c - a + 1, CARBS);
        } else if (prevCarb >= 0 && prevCarb < bottom) {
            b.vline(x, prevCarb, bottom - prevCarb, CARBS);
        }
        prevCarb = ch > 0 ? cy : -1;
        const bool dashOff = x > xNow && (x / 3) % 2 == 1;
        if (ih > 0 && !dashOff) {
            const int16_t a = prevIns < 0 ? iy : (prevIns < iy ? prevIns : iy);
            const int16_t c = prevIns < 0 ? iy : (prevIns < iy ? iy : prevIns);
            b.vline(x, a - 1, c - a + 2, INSULIN_LINE);
        }
        prevIns = ih > 0 ? iy : -1;
    }
}

// The forecast: dots from the latest value through the future strip, coloured by range. It ends with
// HIGH or LOW when it runs off the chart, or with its value at the end of the strip.
void drawForecast(Band& b, const ScreenState& s, int16_t top, int16_t bottom, int lo, int hi) {
    if (frame.forecastN == 0) return;
    const Reading& r = s.readings->latest();
    float px = nowX(s), py = graphY(r.mgdl, top + 3, bottom - 3, lo, hi);
    float carry = 0;
    const float gap = 4.0f;
    int last = r.mgdl;
    for (int i = 0; i < frame.forecastN; i++) {
        const int64_t t = r.epoch + 300 * (int64_t)(i + 1);
        if (t <= s.now) continue;
        const int v = frame.forecastBg[i];
        const float x = timeX(s, t), y = graphY(v, top + 3, bottom - 3, lo, hi);
        const uint16_t c = levelColor(levelOf(v, s.limits));
        const float dx = x - px, dy = y - py, len = sqrtf(dx * dx + dy * dy);
        for (float d = gap - carry; d <= len; d += gap) {
            b.dot((int16_t)lroundf(px + dx * d / len), (int16_t)lroundf(py + dy * d / len), 1, c);
            carry = 0;
        }
        carry = len > 0 ? fmodf(carry + len, gap) : carry;
        px = x;
        py = y;
        last = v;
        if (v >= 400 || v <= 40) {
            const char* word = v >= 400 ? "HIGH" : "LOW";
            b.textRight(u8g2_font_helvB08_tf, GRAPH_RIGHT, v >= 400 ? (int16_t)y + 12 : (int16_t)y - 4, word, c);
            return;
        }
    }
    char v[8];
    formatGlucose(last, s.units, v, sizeof v);
    const int16_t ly = py < top + 14 ? (int16_t)py + 12 : (int16_t)py - 5;
    b.textRight(u8g2_font_helvB08_tf, GRAPH_RIGHT, ly, v, levelColor(levelOf(last, s.limits)));
}

void drawGraph(Band& b, const ScreenState& s, int16_t top, int16_t bottom, bool stale) {
    if (!b.touches(top, bottom + 1)) return;
    const ReadingBuffer& rb = *s.readings;
    int lo = 40, hi = 300;
    for (size_t i = 0; i < rb.size(); i++) {
        if (rb[i].mgdl + 20 > hi) hi = rb[i].mgdl + 20;
    }
    for (int i = 0; i < frame.forecastN; i++) {
        if (frame.forecastBg[i] + 20 > hi) hi = frame.forecastBg[i] + 20;
    }
    if (hi > 420) hi = 420;
    const int16_t xNow = nowX(s);

    // Target range band and its edges.
    const int16_t yHigh = graphY(s.limits.high, top, bottom, lo, hi);
    const int16_t yLow = graphY(s.limits.low, top, bottom, lo, hi);
    b.fillRect(GRAPH_LEFT, yHigh, GRAPH_RIGHT - GRAPH_LEFT + 1, yLow - yHigh, BAND);
    for (int16_t x = GRAPH_LEFT; x <= GRAPH_RIGHT; x += 6) {
        b.hline(x, yHigh, 3, BAND_EDGE);
        b.hline(x, yLow, 3, BAND_EDGE);
    }

    // Hour lines, labelled back from now; with a future strip, a line at now too.
    for (int h = 1; h <= 2; h++) {
        const int16_t x = xNow - (int16_t)lroundf(h * 3600 * pxPerSecond(s));
        for (int16_t yy = top; yy < bottom; yy += 4) b.vline(x, yy, 2, DIM);
        char label[6];
        snprintf(label, sizeof label, "-%dh", h);
        b.textCentered(u8g2_font_helvR08_tf, x, top + 9, label, GRAY);
    }
    if (xNow < GRAPH_RIGHT) {
        for (int16_t yy = top; yy < bottom; yy += 4) b.vline(xNow, yy, 2, GRAY);
    }

    // Limit labels on the left, inside the band edges.
    char lim[8];
    formatGlucose(s.limits.high, s.units, lim, sizeof lim);
    b.text(u8g2_font_helvR08_tf, GRAPH_LEFT + 2, yHigh - 2, lim, GRAY);
    formatGlucose(s.limits.low, s.units, lim, sizeof lim);
    b.text(u8g2_font_helvR08_tf, GRAPH_LEFT + 2, yLow + 10, lim, GRAY);

    if (!s.clockValid) return;
    if (stale) {
        // No readings since the last real one: hatch that stretch so it never reads as data.
        int16_t x0 = timeX(s, rb.latest().epoch) + 4;
        if (x0 < GRAPH_LEFT) x0 = GRAPH_LEFT;
        for (int16_t yy = top; yy < bottom; yy++) {
            if (!b.touches(yy, yy + 1)) continue;
            for (int16_t x = x0; x < xNow; x++) {
                if ((x + yy) % 7 == 0) b.pixel(x, yy, DIM);
            }
        }
    }
    drawBells(b, s, bottom);
    if (s.treatments != nullptr) drawTreatments(b, s, top, bottom);
    for (size_t i = 0; i < rb.size(); i++) {
        const int64_t age = s.now - rb[i].epoch;
        if (age < 0 || age > HISTORY_SECONDS) continue;
        const int16_t x = timeX(s, rb[i].epoch);
        const int16_t yy = graphY(rb[i].mgdl, top + 3, bottom - 3, lo, hi);
        const bool last = i + 1 == rb.size();
        b.dot(x, yy, last ? 4 : 2, levelColor(levelOf(rb[i].mgdl, s.limits)));
    }
    drawForecast(b, s, top, bottom, lo, hi);
    if (stale) {
        // Over the hatched stretch: how long there has been nothing new.
        char gap[16], banner[28];
        formatGap(ageMinutes(s), gap, sizeof gap);
        snprintf(banner, sizeof banner, "NO NEW BG  %s", gap);
        const int16_t bw = b.textWidth(u8g2_font_helvB12_tf, banner);
        const int16_t cx = (GRAPH_LEFT + GRAPH_RIGHT) / 2, cy = top + 40;
        b.fillRect(cx - bw / 2 - 5, cy - 15, bw + 10, 20, BLACK);
        b.text(u8g2_font_helvB12_tf, cx - bw / 2, cy, banner, ORANGE);
    }
}

// Under the value: active carbs | insulin on board in a pill, then the estimated BG. Gray when the data
// behind them is old: insulin and carbs are never shown as if they were current.
void drawOnBoard(Band& b, const ScreenState& s, bool stale) {
    constexpr int16_t top = 110, h = 20, left = 8;
    if (!b.touches(top, top + h)) return;
    char carbs[8], ins[10];
    snprintf(carbs, sizeof carbs, "%dg", carbsOnBoard(*s.treatments, s.now, s.carbMinutes, s.carbPeakMin));
    formatUnits(iobNow(s), ins, sizeof ins);
    const uint8_t* font = u8g2_font_helvB12_tf;
    const int16_t cw = b.textWidth(font, carbs) + 12, iw = b.textWidth(font, ins) + 12;
    const bool grayed = stale || s.iobStale;
    const uint16_t carbFill = grayed ? DIM : CARBS, insFill = grayed ? DIM : PILL_INSULIN;
    const uint16_t textColor = grayed ? GRAY : PILL_TEXT;
    b.roundRect(left, top, cw + iw, h, 6, insFill);
    b.roundRect(left, top, cw + 6, h, 6, carbFill);
    b.fillRect(left + cw, top, 6, h, insFill);
    if (grayed) b.vline(left + cw, top + 3, h - 6, BLACK);
    b.textCentered(font, left + cw / 2, top + 15, carbs, textColor);
    b.textCentered(font, left + cw + iw / 2, top + 15, ins, textColor);

    const int16_t x = left + cw + iw + 6;
    if (!stale && s.iobStale) {
        b.text(u8g2_font_helvR10_tf, x, top + 15, "IOB old", GRAY);
    } else if (!stale && frame.haveEst) {
        char v[8];
        if (frame.est <= 39) {
            snprintf(v, sizeof v, s.units == Units::MmolL ? "<2.2" : "<40");
        } else if (frame.est >= 401) {
            snprintf(v, sizeof v, s.units == Units::MmolL ? ">22" : ">400");
        } else {
            formatGlucose(frame.est, s.units, v, sizeof v);
        }
        b.text(u8g2_font_helvR10_tf, x, top + 15, "est", GRAY);
        b.text(u8g2_font_helvB14_tf, x + b.textWidth(u8g2_font_helvR10_tf, "est") + 4, top + 16, v,
               levelColor(levelOf(frame.est, s.limits)));
    }
}

void drawValueAndGraph(Band& b, const ScreenState& s) {
    const int minutes = ageMinutes(s);
    const bool stale = minutes >= s.staleMinutes;
    drawTopBar(b, s);

    drawValue(b, s, u8g2_font_logisoso62_tn, u8g2_font_logisoso42_tr, 8, 104, false, stale);
    if (showsTreatments(s)) {
        drawOnBoard(b, s, stale);
    } else {
        const char* unit = s.units == Units::MmolL ? "mmol/L" : "mg/dL";
        b.text(u8g2_font_helvR10_tf, 10, 124, unit, GRAY);
    }

    if (!stale) {
        const Reading& r = s.readings->latest();
        const uint16_t c = WHITE;
        trendArrows(b, 196, 66, r.trend == Trend::DoubleUp || r.trend == Trend::DoubleDown ? 40 : 52, r.trend, c);
        char delta[10];
        if (formatDelta(*s.readings, s.units, delta, sizeof delta)) {
            b.textCentered(u8g2_font_helvB14_tf, 196, 122, delta, GRAY);
        }
    }
    drawGraph(b, s, GRAPH_TOP, GRAPH_BOTTOM, stale);
}

void drawLargeValue(Band& b, const ScreenState& s) {
    const int minutes = ageMinutes(s);
    const bool stale = minutes >= s.staleMinutes;
    char clock[12], age[16], delta[10];
    // The large digits font has no letters, so AM/PM is drawn beside it in a text font.
    if (!s.clockValid) {
        snprintf(clock, sizeof clock, "--:--");
    } else {
        snprintf(clock, sizeof clock, "%d:%02d", s.use24h ? s.hour : (s.hour % 12 == 0 ? 12 : s.hour % 12), s.minute);
    }
    const char* ampm = s.use24h || !s.clockValid ? "" : (s.hour < 12 ? "AM" : "PM");
    const int16_t clockW = b.textWidth(u8g2_font_logisoso28_tn, clock);
    const int16_t ampmW = *ampm ? b.textWidth(u8g2_font_helvB12_tf, ampm) + 4 : 0;
    const int16_t clockX = (W - clockW - ampmW) / 2;
    b.text(u8g2_font_logisoso28_tn, clockX, 38, clock, GRAY);
    if (*ampm) b.text(u8g2_font_helvB12_tf, clockX + clockW + 4, 38, ampm, GRAY);

    drawValue(b, s, u8g2_font_logisoso92_tn, u8g2_font_logisoso58_tr, W / 2, 158, true, stale);

    // Arrow and delta share one row above the age line, centred together; when stale, the time since the
    // last reading takes their place.
    if (stale) {
        char gap[16], banner[28];
        formatGap(minutes, gap, sizeof gap);
        snprintf(banner, sizeof banner, "NO NEW BG  %s", gap);
        b.textCentered(u8g2_font_helvB14_tf, W / 2, 200, banner, ORANGE);
    } else {
        const Reading& r = s.readings->latest();
        const bool hasDelta = formatDelta(*s.readings, s.units, delta, sizeof delta);
        const bool doubled = r.trend == Trend::DoubleUp || r.trend == Trend::DoubleDown;
        const int16_t arrowW = doubled ? 58 : 34;
        const int16_t deltaW = hasDelta ? b.textWidth(u8g2_font_helvB18_tf, delta) : 0;
        const int16_t rowW = arrowW + (hasDelta ? 12 + deltaW : 0);
        const int16_t rowX = (W - rowW) / 2;
        trendArrows(b, rowX + arrowW / 2, 194, 30, r.trend, WHITE);
        if (hasDelta) b.text(u8g2_font_helvB18_tf, rowX + arrowW + 12, 203, delta, WHITE);
    }
    formatAge(minutes, age, sizeof age);
    b.textCentered(u8g2_font_helvR12_tf, W / 2, 234, age, minutes >= s.warnMinutes ? ORANGE : GRAY);
}

void drawMessage(Band& b, const ScreenState& s, uint16_t titleColor) {
    char clock[12];
    formatClock(s, clock, sizeof clock);
    if (s.clockValid) b.textCentered(u8g2_font_helvB14_tf, W / 2, 26, clock, GRAY);
    // Long titles drop to a smaller font so they never run off the screen.
    const uint8_t* titleFont = b.textWidth(u8g2_font_helvB18_tf, s.title) <= W - 8 ? u8g2_font_helvB18_tf
                                                                                    : u8g2_font_helvB14_tf;
    b.textCentered(titleFont, W / 2, 92, s.title, titleColor);
    b.textCentered(u8g2_font_helvR12_tf, W / 2, 134, s.line1, WHITE);
    b.textCentered(u8g2_font_helvR12_tf, W / 2, 158, s.line2, WHITE);
    b.textCentered(u8g2_font_helvB12_tf, W / 2, 190, s.line3, YELLOW);
}

}  // namespace

void renderReleaseCache() {
    delete model;
    model = nullptr;
    delete[] frame.carb;
    delete[] frame.insulin;
    frame.carb = frame.insulin = nullptr;
    frame.bells = false;
    frame.forecastN = 0;
    frame.haveEst = false;
}

void renderBand(Adafruit_GFX& gfx, U8G2_FOR_ADAFRUIT_GFX& u8, int16_t bandTop, const ScreenState& s) {
    if (bandTop == 0) prepareFrame(s);  // bands are drawn top to bottom
    gfx.fillScreen(BLACK);
    u8.begin(gfx);
    u8.setFontMode(1);  // transparent background
    u8.setFontDirection(0);
    Band b{gfx, u8, bandTop, gfx.height()};

    switch (s.mode) {
        case ScreenMode::Setup:
            drawMessage(b, s, GREEN);
            break;
        case ScreenMode::Connecting:
        case ScreenMode::Waiting:
            drawMessage(b, s, WHITE);
            break;
        case ScreenMode::Error:
            drawMessage(b, s, ORANGE);
            break;
        case ScreenMode::Glucose:
            if (s.readings == nullptr || s.readings->empty()) {
                drawMessage(b, s, WHITE);
            } else if (s.view == View::LargeValue) {
                drawLargeValue(b, s);
            } else {
                drawValueAndGraph(b, s);
            }
            break;
    }
    (void)H;
}
