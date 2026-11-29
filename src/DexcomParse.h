// Parsing of Dexcom Share responses. Free of networking and Arduino types, so the host tests cover it.
#pragma once

#include <ArduinoJson.h>

#include <cstring>

#include "Glucose.h"

namespace dexcom {

// Dexcom answers a failed login with this ID instead of an error.
constexpr const char* NULL_ID = "00000000-0000-0000-0000-000000000000";

// Account and session IDs come back as a bare JSON string: "1234abcd-...". Copies it into `out`
// (at least 37 bytes) and returns false for anything else, including the all-zero ID.
inline bool parseId(const char* body, char* out, size_t outLen) {
    JsonDocument doc;
    if (deserializeJson(doc, body) != DeserializationError::Ok || !doc.is<const char*>()) return false;
    const char* id = doc.as<const char*>();
    if (id == nullptr || strlen(id) != 36 || strcmp(id, NULL_ID) == 0 || strlen(id) >= outLen) return false;
    strcpy(out, id);
    return true;
}

enum class ErrorKind : uint8_t { None, BadCredentials, SessionExpired, Other };

// Error bodies look like {"Code":"SessionIdNotFound","Message":"...", ...}.
inline ErrorKind parseError(const char* body) {
    JsonDocument doc;
    if (deserializeJson(doc, body) != DeserializationError::Ok) return ErrorKind::Other;
    const char* code = doc["Code"] | "";
    if (strstr(code, "Session") != nullptr) return ErrorKind::SessionExpired;
    if (strstr(code, "Password") != nullptr || strstr(code, "AccountNotFound") != nullptr ||
        strstr(code, "Authenticate") != nullptr) {
        return ErrorKind::BadCredentials;
    }
    return ErrorKind::Other;
}

// [{"WT":"Date(1703182152000)","ST":"...","DT":"...","Value":123,"Trend":"Flat"}, ...]
// Adds every valid reading to `out` and returns how many were valid, or -1 when the body is not a list.
inline int parseReadings(const char* body, ReadingBuffer& out) {
    JsonDocument filter;
    filter[0]["WT"] = true;
    filter[0]["Value"] = true;
    filter[0]["Trend"] = true;
    JsonDocument doc;
    if (deserializeJson(doc, body, DeserializationOption::Filter(filter)) != DeserializationError::Ok ||
        !doc.is<JsonArray>()) {
        return -1;
    }
    int valid = 0;
    for (JsonObject item : doc.as<JsonArray>()) {
        Reading r;
        r.epoch = parseDexcomDate(item["WT"] | "");
        r.mgdl = item["Value"] | 0;
        if (item["Trend"].is<const char*>()) {
            r.trend = trendFromName(item["Trend"]);
        } else {
            r.trend = trendFromNumber(item["Trend"] | 0);
        }
        if (r.epoch == 0 || r.mgdl <= 0 || r.mgdl > 1000) continue;
        out.add(r);
        valid++;
    }
    return valid;
}

}  // namespace dexcom
