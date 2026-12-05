// Parses Nightscout API v1 responses (also served by Gluroo Global Connect). Shared by the firmware and
// the host tests: only ArduinoJson, no network code.
#pragma once

#include <ArduinoJson.h>

#include "Basal.h"
#include "Glucose.h"
#include "Treatments.h"

namespace nightscout {

// Nightscout spells two trends differently from Dexcom Share.
inline Trend trendFromDirection(const char* d) {
    if (d == nullptr) return Trend::None;
    if (strcmp(d, "NOT COMPUTABLE") == 0) return Trend::NotComputable;
    if (strcmp(d, "RATE OUT OF RANGE") == 0) return Trend::RateOutOfRange;
    return trendFromName(d);
}

// Keeps only the fields we use, so a long response fits in the ESP8266's heap.
inline void entriesFilter(JsonDocument& f) {
    f[0]["sgv"] = true;
    f[0]["date"] = true;
    f[0]["direction"] = true;
    f[0]["trend"] = true;
    f[0]["device"] = true;
}

inline void treatmentsFilter(JsonDocument& f) {
    f[0]["created_at"] = true;
    f[0]["mills"] = true;
    f[0]["date"] = true;
    f[0]["insulin"] = true;
    f[0]["carbs"] = true;
    f[0]["notes"] = true;
    f[0]["foodType"] = true;
    f[0]["eventType"] = true;
    f[0]["automatic"] = true;
    f[0]["absolute"] = true;
    f[0]["rate"] = true;
}

// One entry object -> a reading in `out`. Returns true when one was kept.
inline bool readEntry(JsonObject e, ReadingBuffer& out) {
    const int sgv = e["sgv"] | 0;
    const int64_t ms = e["date"] | (int64_t)0;
    if (sgv <= 0 || ms < 1000000000000LL) return false;
    Reading r;
    r.epoch = ms / 1000;
    r.mgdl = (int16_t)(sgv > 401 ? 401 : sgv);
    r.trend = e["direction"].is<const char*>() ? trendFromDirection(e["direction"]) : trendFromNumber(e["trend"] | 0);
    out.add(r);
    return true;
}

// The uploader named in an entry's "device" field (empty when it has none), cut to fit `out`.
inline void entryDevice(JsonObject e, char* out, size_t len) {
    if (len == 0) return;
    const char* d = e["device"] | "";
    strncpy(out, d, len - 1);
    out[len - 1] = '\0';
}

// /api/v1/entries/sgv.json -> readings. Returns how many were read, or -1 if it is not an array.
inline int readEntries(JsonDocument& doc, ReadingBuffer& out) {
    JsonArray arr = doc.as<JsonArray>();
    if (arr.isNull()) return -1;
    int n = 0;
    for (JsonObject e : arr) n += readEntry(e, out) ? 1 : 0;
    return n;
}

inline int64_t treatmentTime(JsonObject t) {
    const int64_t ms = t["mills"] | (int64_t)0;
    if (ms > 1000000000000LL) return ms / 1000;
    const int64_t d = t["date"] | (int64_t)0;
    if (d > 1000000000000LL) return d / 1000;
    return parseIsoTime(t["created_at"] | "");
}

// One treatment object -> a bolus and/or carbs in `out`. Returns true when one was kept.
inline bool readTreatment(JsonObject j, TreatmentBuffer& out) {
    Treatment t;
    t.epoch = treatmentTime(j);
    if (t.epoch == 0) return false;
    const float u = j["insulin"] | 0.0f;
    const float g = j["carbs"] | 0.0f;
    if (u > 0 && u < 100) t.insulinCenti = (uint16_t)lroundf(u * 100);
    if (g > 0 && g < 1000) t.carbs = (uint16_t)lroundf(g);
    if (t.insulinCenti == 0 && t.carbs == 0) return false;
    const char* ev = j["eventType"] | "";
    t.automatic = (j["automatic"] | false) || strstr(ev, "Automatic") != nullptr || strstr(ev, "SMB") != nullptr;
    if (t.carbs) {
        const char* food = j["foodType"] | "";
        shortTag(*food ? food : (j["notes"] | ""), t.tag, sizeof t.tag);
    }
    out.add(t);
    return true;
}

// One "Temp Basal" treatment object -> a delivered rate in `out`. Returns true when one was kept.
inline bool readBasal(JsonObject j, BasalBuffer& out) {
    const char* ev = j["eventType"] | "";
    if (strcmp(ev, "Temp Basal") != 0) return false;
    BasalRate b;
    const int64_t epoch = treatmentTime(j);
    const float rate = j["absolute"].is<float>() ? (j["absolute"] | 0.0f) : (j["rate"] | -1.0f);
    if (epoch <= 0 || rate < 0 || rate > 50) return false;
    b.epoch = (uint32_t)epoch;
    b.centi = (uint16_t)lroundf(rate * 100);
    out.add(b);
    return true;
}

// /api/v1/treatments.json -> boluses and carbs. Returns how many were kept, or -1 if not an array.
inline int readTreatments(JsonDocument& doc, TreatmentBuffer& out) {
    JsonArray arr = doc.as<JsonArray>();
    if (arr.isNull()) return -1;
    int n = 0;
    for (JsonObject j : arr) n += readTreatment(j, out) ? 1 : 0;
    return n;
}

// /api/v1/treatments.json -> delivered basal rates. Returns how many were read, or -1 if not an array.
inline int readBasals(JsonDocument& doc, BasalBuffer& out) {
    JsonArray arr = doc.as<JsonArray>();
    if (arr.isNull()) return -1;
    int n = 0;
    for (JsonObject j : arr) n += readBasal(j, out) ? 1 : 0;
    return n;
}

// /api/v1/devicestatus.json?count=1 -> Gluroo's own insulin on board (glurooIob, or an OpenAPS iob),
// units x 100. False when the answer has none. It can be negative (basal withheld).
inline void deviceStatusFilter(JsonDocument& f) {
    f[0]["glurooIob"] = true;
    f[0]["glurooCob"] = true;
    f[0]["openaps"]["iob"]["iob"] = true;
    f[0]["created_at"] = true;
    f[0]["mills"] = true;
    f[0]["date"] = true;
}

// The newest device status -> IOB (u x 100) and when it was worked out (UTC seconds, 0 if not given).
inline bool readDeviceIob(JsonDocument& doc, int& iobCenti, int64_t& epoch) {
    JsonObject d = doc[0];
    if (d.isNull()) return false;
    epoch = treatmentTime(d);
    if (d["glurooIob"].is<float>()) {
        iobCenti = (int)lroundf(d["glurooIob"].as<float>() * 100);
        return true;
    }
    if (d["openaps"]["iob"]["iob"].is<float>()) {
        iobCenti = (int)lroundf(d["openaps"]["iob"]["iob"].as<float>() * 100);
        return true;
    }
    return false;
}

}  // namespace nightscout
