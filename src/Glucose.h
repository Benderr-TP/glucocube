// Glucose readings and the rules for showing them. No Arduino dependencies, so the host tests use it as is.
#pragma once

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>

enum class Trend : uint8_t {
    None,
    DoubleUp,
    SingleUp,
    FortyFiveUp,
    Flat,
    FortyFiveDown,
    SingleDown,
    DoubleDown,
    NotComputable,
    RateOutOfRange,
};

enum class Level : uint8_t { UrgentLow, Low, InRange, High, UrgentHigh };

enum class Units : uint8_t { MgDl, MmolL };

struct Reading {
    int64_t epoch = 0;  // seconds, UTC
    int16_t mgdl = 0;
    Trend trend = Trend::None;
};

struct Limits {
    int16_t urgentLow = 55;
    int16_t low = 70;
    int16_t high = 180;
    int16_t urgentHigh = 250;
};

// Readings arrive every 5 minutes and the screen shows 3 hours. Gluroo sends about 21 an hour (some
// readings twice, seconds apart, from a second uploader), so 3 hours there is about 63.
constexpr size_t MAX_READINGS = 72;
constexpr int64_t HISTORY_SECONDS = 3 * 60 * 60;

// Oldest first, unique by epoch.
class ReadingBuffer {
public:
    size_t size() const { return count_; }
    bool empty() const { return count_ == 0; }
    const Reading& operator[](size_t i) const { return items_[i]; }
    const Reading& latest() const { return items_[count_ - 1]; }

    // Adds a reading in epoch order; a reading already present is replaced. Returns true when it was new.
    bool add(const Reading& r) {
        size_t pos = count_;
        while (pos > 0 && items_[pos - 1].epoch > r.epoch) pos--;
        if (pos > 0 && items_[pos - 1].epoch == r.epoch) {
            items_[pos - 1] = r;
            return false;
        }
        if (count_ == MAX_READINGS) {
            if (pos == 0) return false;  // older than everything kept
            memmove(&items_[0], &items_[1], (MAX_READINGS - 1) * sizeof(Reading));
            count_--;
            pos--;
        }
        memmove(&items_[pos + 1], &items_[pos], (count_ - pos) * sizeof(Reading));
        items_[pos] = r;
        count_++;
        return true;
    }

    void dropOlderThan(int64_t epoch) {
        size_t keepFrom = 0;
        while (keepFrom < count_ && items_[keepFrom].epoch < epoch) keepFrom++;
        if (keepFrom == 0) return;
        memmove(&items_[0], &items_[keepFrom], (count_ - keepFrom) * sizeof(Reading));
        count_ -= keepFrom;
    }

    void clear() { count_ = 0; }

    // When Gluroo loses the sensor it keeps re-publishing the last value with a new timestamp every
    // 10-18 minutes, so a 2-hour-old value can look 13 minutes old. Real readings come every 5 minutes
    // (often twice, seconds apart) and the value nearly always moves. So: a reading with the same value
    // as the one before it, after a gap of more than REPOST_GAP, is a re-post, and so is every repeat
    // of that value after it. They are removed. Returns how many were removed.
    static constexpr int64_t REPOST_GAP = 450;  // 7.5 minutes
    size_t dropReposts() {
        size_t out = 0, removed = 0;
        bool reposting = false;
        for (size_t i = 0; i < count_; i++) {
            if (i > 0 && items_[i].mgdl == items_[i - 1].mgdl &&
                (reposting || items_[i].epoch - items_[i - 1].epoch > REPOST_GAP)) {
                reposting = true;
                removed++;
                continue;
            }
            reposting = false;
            items_[out++] = items_[i];
        }
        count_ = out;
        return removed;
    }

private:
    Reading items_[MAX_READINGS];
    size_t count_ = 0;
};

inline Level levelOf(int mgdl, const Limits& l) {
    if (mgdl <= l.urgentLow) return Level::UrgentLow;
    if (mgdl < l.low) return Level::Low;
    if (mgdl <= l.high) return Level::InRange;
    if (mgdl < l.urgentHigh) return Level::High;
    return Level::UrgentHigh;
}

// Dexcom reports values outside the sensor range as 39 ("LOW") and 401 ("HIGH").
inline void formatGlucose(int mgdl, Units units, char* out, size_t len) {
    if (mgdl <= 39) {
        snprintf(out, len, "LOW");
    } else if (mgdl >= 401) {
        snprintf(out, len, "HIGH");
    } else if (units == Units::MmolL) {
        const int tenths = (mgdl * 10 + 9) / 18;  // mg/dL / 18.0, rounded to 0.1
        snprintf(out, len, "%d.%d", tenths / 10, tenths % 10);
    } else {
        snprintf(out, len, "%d", mgdl);
    }
}

// The change between the two latest readings when they are about 5 minutes apart, as "+4" or "-0.3".
inline bool formatDelta(const ReadingBuffer& b, Units units, char* out, size_t len) {
    if (b.size() < 2) return false;
    const Reading& a = b[b.size() - 2];
    const Reading& c = b.latest();
    const int64_t gap = c.epoch - a.epoch;
    if (gap < 4 * 60 || gap > 6 * 60) return false;
    const int d = c.mgdl - a.mgdl;
    if (units == Units::MmolL) {
        const int tenths = (d >= 0 ? d * 10 + 9 : d * 10 - 9) / 18;
        const int abs = tenths < 0 ? -tenths : tenths;
        snprintf(out, len, "%c%d.%d", tenths < 0 ? '-' : '+', abs / 10, abs % 10);
    } else {
        snprintf(out, len, "%+d", d);
    }
    return true;
}

// Dexcom Share names trends as words in current responses and as numbers 0-9 in older ones.
inline Trend trendFromName(const char* s) {
    static const struct {
        const char* name;
        Trend trend;
    } names[] = {
        {"None", Trend::None},
        {"DoubleUp", Trend::DoubleUp},
        {"SingleUp", Trend::SingleUp},
        {"FortyFiveUp", Trend::FortyFiveUp},
        {"Flat", Trend::Flat},
        {"FortyFiveDown", Trend::FortyFiveDown},
        {"SingleDown", Trend::SingleDown},
        {"DoubleDown", Trend::DoubleDown},
        {"NotComputable", Trend::NotComputable},
        {"RateOutOfRange", Trend::RateOutOfRange},
    };
    if (s == nullptr) return Trend::None;
    for (const auto& n : names) {
        if (strcmp(s, n.name) == 0) return n.trend;
    }
    return Trend::None;
}

inline Trend trendFromNumber(int n) {
    return (n >= 0 && n <= 9) ? static_cast<Trend>(n) : Trend::None;
}

// "Date(1703182152000)" or "Date(1703182152000-0500)" -> 1703182152. Returns 0 when malformed.
inline int64_t parseDexcomDate(const char* s) {
    if (s == nullptr) return 0;
    const char* p = strstr(s, "Date(");
    if (p == nullptr) return 0;
    p += 5;
    int64_t ms = 0;
    int digits = 0;
    while (*p >= '0' && *p <= '9') {
        ms = ms * 10 + (*p - '0');
        p++;
        digits++;
    }
    return digits >= 10 ? ms / 1000 : 0;
}
