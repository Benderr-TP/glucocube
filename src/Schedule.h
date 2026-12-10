// Night dimming window. Times are minutes after local midnight; the window may wrap past midnight.
#pragma once

#include <cstring>

inline bool inDailyWindow(int minute, int start, int end) {
    if (start == end) return false;  // an empty window, not "all day"
    return start < end ? (minute >= start && minute < end) : (minute >= start || minute < end);
}

// "22:30" -> 1350; anything malformed -> fallback.
inline int parseClockMinutes(const char* s, int fallback) {
    if (s == nullptr) return fallback;
    int h = 0, m = 0, i = 0, digits = 0;
    while (s[i] >= '0' && s[i] <= '9' && digits < 2) { h = h * 10 + (s[i++] - '0'); digits++; }
    if (digits == 0 || s[i] != ':') return fallback;
    i++;
    digits = 0;
    while (s[i] >= '0' && s[i] <= '9' && digits < 2) { m = m * 10 + (s[i++] - '0'); digits++; }
    if (digits != 2 || s[i] != '\0' || h > 23 || m > 59) return fallback;
    return h * 60 + m;
}

// The time zones the settings page offers.
inline bool timezoneOffered(const char* tz) {
    static const char* const zones[] = {
        "EST5EDT,M3.2.0,M11.1.0",
        "CST6CDT,M3.2.0,M11.1.0",
        "MST7MDT,M3.2.0,M11.1.0",
        "MST7",
        "PST8PDT,M3.2.0,M11.1.0",
        "AKST9AKDT,M3.2.0,M11.1.0",
        "HST10",
        "GMT0BST,M3.5.0/1,M10.5.0",
        "CET-1CEST,M3.5.0,M10.5.0/3",
        "AEST-10AEDT,M10.1.0,M4.1.0/3",
        "UTC0",
    };
    for (const char* z : zones)
        if (strcmp(tz, z) == 0) return true;
    return false;
}
