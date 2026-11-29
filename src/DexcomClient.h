// Dexcom Share client: logs in as the sensor wearer's Dexcom account and reads recent readings.
#pragma once

#include <Arduino.h>

#include "Glucose.h"
#include "Settings.h"

namespace dexcom {

enum class Result : uint8_t {
    Ok,              // readings fetched (possibly none new)
    BadCredentials,  // Dexcom rejected the username or password; do not retry until settings change
    NetworkError,    // could not reach Dexcom or TLS failed; retry later
    ServerError,     // Dexcom answered with something unexpected; retry later
};

// Fetches up to `maxCount` readings from the last `minutes` and adds them to `out`.
// Logs in (or logs in again after the session expires) as needed.
Result fetch(const Settings& s, int minutes, int maxCount, ReadingBuffer& out);

// Forget the session, for example after the settings change.
void reset();

const char* describe(Result r);

// What happened on the last request, for the status page (no secrets).
struct Diag {
    const char* step = "";     // "auth", "login" or "read"
    int httpStatus = 0;        // HTTP status, or a negative HTTPClient error
    int bodyBytes = 0;
    int sslError = 0;          // BearSSL error code (ESP8266), 0 = none
    uint32_t tlsBuffer = 0;    // receive buffer used
    uint32_t heapBefore = 0;   // free heap and largest block just before connecting
    uint32_t maxBlockBefore = 0;
};
const Diag& lastDiag();

}  // namespace dexcom
