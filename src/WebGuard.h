// Tells our own settings page and scripts apart from other web pages. No Arduino dependencies, so
// the host tests use it as is.
#pragma once

#include <cctype>
#include <cstddef>
#include <cstring>

// Case-insensitive: is `s` (of length n) exactly `want` followed by `suffix`?
inline bool sameName(const char* s, size_t n, const char* want, const char* suffix = "") {
    const size_t a = strlen(want), b = strlen(suffix);
    if (a == 0 || n != a + b) return false;
    for (size_t i = 0; i < n; i++) {
        const char c = i < a ? want[i] : suffix[i - a];
        if (tolower((unsigned char)s[i]) != tolower((unsigned char)c)) return false;
    }
    return true;
}

// Is the Host header this device's address or name? A page using DNS rebinding sends its own name.
inline bool hostIsDevice(const char* host, const char* ip, const char* name) {
    if (host == nullptr) return false;
    const char* colon = strchr(host, ':');
    if (colon != nullptr && strcmp(colon, ":80") != 0) return false;
    const size_t n = colon != nullptr ? (size_t)(colon - host) : strlen(host);
    return sameName(host, n, ip) || sameName(host, n, name) || sameName(host, n, name, ".local") ||
           sameName(host, n, name, ".lan");
}

// Browsers name the page that sent a POST in Origin; scripts such as curl send none.
inline bool originIsOwnPage(const char* origin, const char* host) {
    if (origin == nullptr || origin[0] == '\0') return true;
    return host != nullptr && strncmp(origin, "http://", 7) == 0 && sameName(origin + 7, strlen(origin + 7), host);
}
