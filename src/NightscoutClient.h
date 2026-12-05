// Nightscout-compatible client (Nightscout sites and Gluroo Global Connect): glucose entries, boluses
// and carbs over HTTPS, read with a URL and an optional access token.
#pragma once

#include <Arduino.h>

#include "Basal.h"
#include "Glucose.h"
#include "Settings.h"
#include "Treatments.h"

namespace nightscout {

enum class Result : uint8_t {
    Ok,
    BadCredentials,  // 401/403: the token is wrong
    NetworkError,    // could not connect or TLS failed
    ServerError,     // unexpected answer
};

// `device` receives the uploader named by the newest entry read (left as it was when none was read).
Result fetchEntries(const Settings& s, int count, ReadingBuffer& out, char* device, size_t deviceLen);
// Boluses and carbs into `out`, delivered basal rates into `basals` (one request), since `sinceEpoch`.
Result fetchTreatments(const Settings& s, int64_t sinceEpoch, TreatmentBuffer& out, BasalBuffer& basals);
// Gluroo's own insulin on board (devicestatus glurooIob): units x 100. `found` is false when the answer
// has none (a Nightscout without a loop).
Result fetchDeviceIob(const Settings& s, int& iobCenti, int64_t& epoch, bool& found);
const char* describe(Result r);

struct Diag {
    const char* step = "";
    int httpStatus = 0;
    int items = 0;
    int sslError = 0;
    uint32_t heapBefore = 0;
    uint32_t maxBlockBefore = 0;
    uint32_t tlsBuffer = 0;   // receive buffer used (0 = plain http)
    uint32_t heapDuring = 0;  // free heap with the connection open
};
const Diag& lastDiag();

}  // namespace nightscout
