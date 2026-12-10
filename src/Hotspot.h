// The setup hotspot's WiFi password. No Arduino dependencies, so the host tests use it as is.
#pragma once

#include <cstddef>

// Public, so it only keeps out people who do not know GlucoCube. Change it on the settings page.
constexpr const char* DEFAULT_HOTSPOT_PASSWORD = "glucocube";

// 8 characters is the WPA2 minimum; 16 still fits on the screen. Printable ASCII only.
inline bool hotspotPasswordValid(const char* s) {
    if (s == nullptr) return false;
    size_t n = 0;
    for (; s[n] != '\0'; n++) {
        if (n >= 16 || s[n] < 32 || s[n] > 126) return false;
    }
    return n >= 8;
}
