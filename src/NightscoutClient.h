// Reads recent glucose entries from a Nocturne (or Nightscout) site over HTTPS.
#pragma once

#include <Arduino.h>

#include "Glucose.h"
#include "Settings.h"

namespace nightscout {

enum class Result : uint8_t {
    Ok,              // readings fetched (possibly none new)
    BadCredentials,  // the site refused the token; do not retry until settings change
    NetworkError,    // could not reach the site or TLS failed; retry later
    ServerError,     // the site answered with something unexpected; retry later
};

// Fetches up to `maxCount` of the newest readings and adds them to `out`.
Result fetch(const Settings& s, int maxCount, ReadingBuffer& out);

// Forget the TLS session and buffer size, for example after the settings change.
void reset();

const char* describe(Result r);

// What happened on the last request, for the status page (no secrets).
struct Diag {
    int httpStatus = 0;        // HTTP status, or a negative HTTPClient error
    int readings = 0;          // valid entries in the last response
    int sslError = 0;          // BearSSL error code, 0 = none
    uint32_t tlsBuffer = 0;    // receive buffer used
    uint32_t heapBefore = 0;   // free heap and largest block just before connecting
    uint32_t maxBlockBefore = 0;
    uint32_t tookMs = 0;       // connect, TLS handshake, request and parsing
};
const Diag& lastDiag();

}  // namespace nightscout
