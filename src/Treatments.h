// Boluses and carbs from a Nightscout-compatible source (Nightscout, Gluroo Global Connect), and
// insulin on board. No Arduino dependencies, so the host tests use it as is.
#pragma once

#include <math.h>

#include <cstddef>
#include <cstdint>
#include <cstring>

struct Treatment {
    int64_t epoch = 0;          // seconds, UTC
    uint16_t insulinCenti = 0;  // units x 100 (0 = none)
    uint16_t carbs = 0;         // grams (0 = none)
    bool automatic = false;     // a pump's automatic bolus (drawn smaller, no label)
    char tag[11] = "";          // short food note (11 bytes keeps the record at 24), for example "pizza"
};

// The graph shows 3 hours; a carb bell at its left edge needs the 5 hours before that, and insulin on
// board up to 8 hours.
constexpr size_t MAX_TREATMENTS = 48;
constexpr int64_t TREATMENT_SECONDS = 8 * 60 * 60;

// Oldest first. Entries with the same time and kind replace each other.
class TreatmentBuffer {
public:
    size_t size() const { return count_; }
    bool empty() const { return count_ == 0; }
    const Treatment& operator[](size_t i) const { return items_[i]; }

    void add(const Treatment& t) {
        if (t.insulinCenti == 0 && t.carbs == 0) return;
        for (size_t i = 0; i < count_; i++) {
            if (items_[i].epoch == t.epoch && (items_[i].insulinCenti > 0) == (t.insulinCenti > 0) &&
                (items_[i].carbs > 0) == (t.carbs > 0)) {
                items_[i] = t;
                return;
            }
        }
        size_t pos = count_;
        while (pos > 0 && items_[pos - 1].epoch > t.epoch) pos--;
        if (count_ == MAX_TREATMENTS) {
            if (pos == 0) return;
            memmove(&items_[0], &items_[1], (MAX_TREATMENTS - 1) * sizeof(Treatment));
            count_--;
            pos--;
        }
        memmove(&items_[pos + 1], &items_[pos], (count_ - pos) * sizeof(Treatment));
        items_[pos] = t;
        count_++;
    }

    void dropOlderThan(int64_t epoch) {
        size_t keepFrom = 0;
        while (keepFrom < count_ && items_[keepFrom].epoch < epoch) keepFrom++;
        if (keepFrom == 0) return;
        memmove(&items_[0], &items_[keepFrom], (count_ - keepFrom) * sizeof(Treatment));
        count_ -= keepFrom;
    }

    void clear() { count_ = 0; }

private:
    Treatment items_[MAX_TREATMENTS];
    size_t count_ = 0;
};

// Fraction of a bolus still active `minutes` after it was given, using the exponential insulin curve
// that Loop and oref use (peak 75 minutes for rapid-acting insulin).
inline float insulinRemaining(float minutes, float durationMin, float peakMin = 75.0f) {
    if (minutes <= 0) return 1.0f;
    if (minutes >= durationMin) return 0.0f;
    if (durationMin < 2.5f * peakMin) durationMin = 2.5f * peakMin;  // the curve needs td well above tp
    const float td = durationMin, tp = peakMin, t = minutes;
    const float tau = tp * (1 - tp / td) / (1 - 2 * tp / td);
    const float a = 2 * tau / td;
    const float S = 1 / (1 - a + (1 + a) * expf(-td / tau));
    const float r = 1 - S * (1 - a) * ((t * t / (tau * td * (1 - a)) - t / tau - 1) * expf(-t / tau) + 1);
    return r < 0 ? 0 : (r > 1 ? 1 : r);
}

// Bolus insulin on board in units x 100. Basal changes are not counted.
inline int iobCenti(const TreatmentBuffer& b, int64_t now, int durationMin) {
    float total = 0;
    for (size_t i = 0; i < b.size(); i++) {
        const Treatment& t = b[i];
        if (t.insulinCenti == 0 || t.epoch > now) continue;
        total += t.insulinCenti * insulinRemaining((now - t.epoch) / 60.0f, (float)durationMin);
    }
    return (int)lroundf(total);
}

// Carbs still to be absorbed (grams). Absorption follows a bell-shaped curve that peaks at `peakMin`
// (default 40% of `absorbMin`: 2 hours of 5) and ends at `absorbMin`: the same curve as insulinRemaining().
inline int carbsOnBoard(const TreatmentBuffer& b, int64_t now, int absorbMin, int peakMin = 0) {
    if (peakMin <= 0) peakMin = absorbMin * 2 / 5;
    float total = 0;
    for (size_t i = 0; i < b.size(); i++) {
        const Treatment& t = b[i];
        if (t.carbs == 0 || t.epoch > now) continue;
        total += t.carbs * insulinRemaining((now - t.epoch) / 60.0f, (float)absorbMin, (float)peakMin);
    }
    return (int)lroundf(total);
}

// Days since 1970-01-01 for a proleptic Gregorian date (Howard Hinnant's algorithm).
inline int64_t daysFromCivil(int y, unsigned m, unsigned d) {
    y -= m <= 2;
    const int era = (y >= 0 ? y : y - 399) / 400;
    const unsigned yoe = (unsigned)(y - era * 400);
    const unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return (int64_t)era * 146097 + (int64_t)doe - 719468;
}

// "2026-11-30T05:12:00.000Z", "2026-11-30T05:12:00Z" or "2026-11-30T00:12:00-05:00" -> UTC seconds.
// Returns 0 when malformed.
inline int64_t parseIsoTime(const char* s) {
    if (s == nullptr || strlen(s) < 19) return 0;
    auto num = [](const char* p, int n) {
        int v = 0;
        for (int i = 0; i < n; i++) {
            if (p[i] < '0' || p[i] > '9') return -1;
            v = v * 10 + (p[i] - '0');
        }
        return v;
    };
    const int y = num(s, 4), mo = num(s + 5, 2), d = num(s + 8, 2), h = num(s + 11, 2), mi = num(s + 14, 2),
              se = num(s + 17, 2);
    if (y < 1970 || mo < 1 || mo > 12 || d < 1 || d > 31 || h < 0 || h > 23 || mi < 0 || se < 0) return 0;
    int64_t t = daysFromCivil(y, (unsigned)mo, (unsigned)d) * 86400 + h * 3600 + mi * 60 + se;
    const char* p = s + 19;
    if (*p == '.') {
        p++;
        while (*p >= '0' && *p <= '9') p++;
    }
    if (*p == '+' || *p == '-') {
        const int oh = num(p + 1, 2);
        const int om = p[3] == ':' ? num(p + 4, 2) : num(p + 3, 2);
        if (oh < 0 || om < 0) return 0;
        const int off = oh * 3600 + om * 60;
        t += *p == '+' ? -off : off;
    }
    return t;
}

// Copies the first word-ish part of a food note into `out` ("Pizza, 2 slices" -> "Pizza").
inline void shortTag(const char* note, char* out, size_t len) {
    out[0] = '\0';
    if (note == nullptr || len == 0) return;
    while (*note == ' ') note++;
    size_t n = 0;
    while (note[n] && note[n] != ',' && note[n] != ';' && note[n] != '\n' && note[n] != '(' && n + 1 < len) n++;
    while (n > 0 && note[n - 1] == ' ') n--;
    memcpy(out, note, n);
    out[n] = '\0';
}
