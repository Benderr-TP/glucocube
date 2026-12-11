// Parsing for the Nightscout v1 API as served by Nocturne (or Nightscout). Free of networking and
// Arduino types, so the host tests cover it.
#pragma once

#include <ArduinoJson.h>

#include <cctype>
#include <cstring>

#include "Glucose.h"

namespace nightscout {

// Turns what was typed ("https://example.com/", "Example.com") into a bare host, optionally with
// ":port". Returns false for anything else, including http:// (the token must not travel in the
// clear), a path, a query or a login.
inline bool normalizeHost(const char* in, char* out, size_t outLen) {
    if (in == nullptr) return false;
    while (isspace((unsigned char)*in)) in++;
    const char* scheme = strstr(in, "://");
    if (scheme != nullptr) {
        const char* want = "https";
        if (scheme - in != 5) return false;
        for (int i = 0; i < 5; i++)
            if (tolower((unsigned char)in[i]) != want[i]) return false;
        in = scheme + 3;
    }
    size_t n = 0;
    for (; *in != '\0' && *in != '/' && !isspace((unsigned char)*in); in++) {
        const char c = (char)tolower((unsigned char)*in);
        if (!(isalnum((unsigned char)c) || c == '.' || c == '-' || c == ':')) return false;
        if (n + 1 >= outLen) return false;
        out[n++] = c;
    }
    if (*in == '/') in++;
    while (isspace((unsigned char)*in)) in++;
    if (*in != '\0' || n == 0) return false;
    out[n] = '\0';
    return true;
}

// Nocturne takes its "noc_" tokens as "Authorization: Bearer". Nightscout reads that header as a
// signed login (JWT) and refuses an access token there, but accepts one in "api-secret".
inline bool tokenIsBearer(const char* token) { return token != nullptr && strncmp(token, "noc_", 4) == 0; }

// A token goes out as an HTTP header value: printable ASCII with no spaces, at most 200 characters.
inline bool tokenValid(const char* token) {
    if (token == nullptr) return false;
    size_t n = 0;
    for (; token[n] != '\0'; n++) {
        if (n >= 200 || token[n] < 33 || token[n] > 126) return false;
    }
    return n > 0;
}

// Nightscout's "direction" strings. They match Dexcom's names except for the last two.
inline Trend trendFromDirection(const char* s) {
    if (s == nullptr) return Trend::None;
    if (strcmp(s, "NOT COMPUTABLE") == 0) return Trend::NotComputable;
    if (strcmp(s, "RATE OUT OF RANGE") == 0) return Trend::RateOutOfRange;
    return trendFromName(s);
}

// [{"sgv":123,"date":1703182152000,"direction":"Flat", ...}, ...], newest first.
// `input` is a string or a stream. Only the three fields used are kept, so long entries cost no
// memory. Adds every valid reading to `out` and returns how many were valid, or -1 when the input
// is not a complete JSON list. `now` is UTC seconds; readings too far ahead of it are not valid.
template <typename TInput>
int parseEntries(TInput&& input, ReadingBuffer& out, int64_t now) {
    JsonDocument filter;
    filter[0]["sgv"] = true;
    filter[0]["date"] = true;
    filter[0]["direction"] = true;
    JsonDocument doc;
    if (deserializeJson(doc, input, DeserializationOption::Filter(filter)) != DeserializationError::Ok ||
        !doc.is<JsonArray>()) {
        return -1;
    }
    int valid = 0;
    for (JsonObject item : doc.as<JsonArray>()) {
        const double ms = item["date"] | 0.0;
        const double sgv = item["sgv"] | 0.0;
        if (ms < 1e12 || sgv < 0.5 || sgv > 1000.0) continue;  // check before converting
        if (ms / 1000.0 > (double)(now + MAX_FUTURE_SECONDS)) continue;
        Reading r;
        r.epoch = (int64_t)(ms / 1000.0);
        r.mgdl = (int16_t)(sgv + 0.5);
        r.trend = trendFromDirection(item["direction"] | "");
        out.add(r);
        valid++;
    }
    return valid;
}

}  // namespace nightscout
