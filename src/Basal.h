// Delivered basal rates ("Temp Basal" treatments from Gluroo, sent about every 5-30 minutes). Each rate
// holds until the next one. No Arduino dependencies, so the host tests use it as is.
#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>

struct BasalRate {
    uint32_t epoch = 0;  // seconds, UTC (32 bits keeps the buffer small on the ESP8266)
    uint16_t centi = 0;  // units/hour x 100
};

// 8 hours of rates at one every 5 minutes, the busiest a pump reports.
constexpr size_t MAX_BASALS = 100;

// Oldest first, unique by epoch.
class BasalBuffer {
public:
    size_t size() const { return count_; }
    bool empty() const { return count_ == 0; }
    const BasalRate& operator[](size_t i) const { return items_[i]; }
    const BasalRate& latest() const { return items_[count_ - 1]; }

    void add(const BasalRate& b) {
        size_t pos = count_;
        while (pos > 0 && items_[pos - 1].epoch > b.epoch) pos--;
        if (pos > 0 && items_[pos - 1].epoch == b.epoch) {
            items_[pos - 1] = b;
            return;
        }
        if (count_ == MAX_BASALS) {
            if (pos == 0) return;
            memmove(&items_[0], &items_[1], (MAX_BASALS - 1) * sizeof(BasalRate));
            count_--;
            pos--;
        }
        memmove(&items_[pos + 1], &items_[pos], (count_ - pos) * sizeof(BasalRate));
        items_[pos] = b;
        count_++;
    }

    // The rate in effect at `t` (the last record at or before it), or -1 before the first record.
    int centiAt(int64_t t) const {
        if (count_ == 0 || t < (int64_t)items_[0].epoch) return -1;
        size_t lo = 0, hi = count_;
        while (hi - lo > 1) {
            const size_t mid = (lo + hi) / 2;
            if ((int64_t)items_[mid].epoch <= t) lo = mid; else hi = mid;
        }
        return items_[lo].centi;
    }

    void clear() { count_ = 0; }

private:
    BasalRate items_[MAX_BASALS];
    size_t count_ = 0;
};

// "0:00=2.2,6:30=1.8,12:00=2.2" -> 48 half-hour slots of local time (u/hr x 100). False when nothing
// parses (the slots are then left alone).
inline bool parseBasalSchedule(const char* text, uint16_t* slots) {
    int startSlot[24];
    uint16_t rate[24];
    int n = 0;
    const char* p = text;
    while (p && *p && n < 24) {
        while (*p == ' ' || *p == ',') p++;
        int h = 0, m = 0, digits = 0;
        while (*p >= '0' && *p <= '9') h = h * 10 + (*p++ - '0'), digits++;
        bool ok = digits > 0 && *p == ':';
        if (ok) {
            p++;
            digits = 0;
            while (*p >= '0' && *p <= '9') m = m * 10 + (*p++ - '0'), digits++;
            ok = digits > 0 && *p == '=';
        }
        float r = -1;
        if (ok) {
            p++;
            float whole = 0, frac = 0, scale = 1;
            digits = 0;
            while (*p >= '0' && *p <= '9') whole = whole * 10 + (*p++ - '0'), digits++;
            if (*p == '.') {
                p++;
                while (*p >= '0' && *p <= '9') scale /= 10, frac += (*p++ - '0') * scale, digits++;
            }
            if (digits > 0) r = whole + frac;
        }
        if (ok && r >= 0 && r <= 20 && h <= 23 && m <= 59) {
            startSlot[n] = (h * 60 + m) / 30;
            rate[n] = (uint16_t)(r * 100 + 0.5f);
            n++;
        }
        while (*p && *p != ',') p++;  // skip the rest of a bad entry
    }
    if (n == 0) return false;
    for (int slot = 0; slot < 48; slot++) {
        int best = -1;  // the latest entry starting at or before this slot; before the first, the last one (wraps)
        for (int i = 0; i < n; i++) {
            if (startSlot[i] <= slot && (best < 0 || startSlot[i] >= startSlot[best])) best = i;
        }
        if (best < 0) {
            for (int i = 0; i < n; i++) {
                if (best < 0 || startSlot[i] > startSlot[best]) best = i;
            }
        }
        slots[slot] = rate[best];
    }
    return true;
}
