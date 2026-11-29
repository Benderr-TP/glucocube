#include "DexcomClient.h"

#include <ArduinoJson.h>

#include <ESP8266HTTPClient.h>
#include <WiFiClientSecureBearSSL.h>

#include "DexcomParse.h"
#include "RootCAs.h"

namespace dexcom {
namespace {

// The public application ID used by Dexcom's own Share apps and by open-source Share clients.
constexpr const char* APPLICATION_ID = "d89443d2-327c-4a6f-89e5-496bbb0317db";

char sessionId[40] = "";
Diag diag;

const char* host(DexcomRegion r) { return r == DexcomRegion::US ? "share2.dexcom.com" : "shareous1.dexcom.com"; }

struct Response {
    int status = -1;
    String body;
};

// POSTs to https://<host>/ShareWebServices/Services/<path>, verifying the server against the
// Google Trust Services roots that Dexcom's certificates chain to.
Response post(const Settings& s, const char* step, const String& path, const String& json) {
    Response res;
    diag = Diag();
    diag.step = step;
    const String url = String("https://") + host(s.region) + "/ShareWebServices/Services/" + path;
    BearSSL::WiFiClientSecure client;
    static BearSSL::X509List* anchors = nullptr;
    if (anchors == nullptr) anchors = new BearSSL::X509List(DEXCOM_ROOT_CAS);
    client.setTrustAnchors(anchors);
    // Dexcom sits behind Cloudflare, which ignores the max-fragment-length extension and sends the
    // certificate chain as one ~4 KB record (measured 3,990 bytes in Nov 2026). BearSSL needs 325
    // bytes on top of the largest record. Use the full 16 KB buffer when the heap allows it, else
    // 6 KB, which covers the handshake and the small records Cloudflare uses for short responses.
    const uint32_t full = 16384 + 325, small = 6144 + 325;
    diag.heapBefore = ESP.getFreeHeap();
    diag.maxBlockBefore = ESP.getMaxFreeBlockSize();
    const bool roomy = diag.maxBlockBefore > full + 2048 && diag.heapBefore > full + 14000;
    diag.tlsBuffer = roomy ? full : small;
    client.setBufferSizes(diag.tlsBuffer, 1024);
    client.setTimeout(15);
    HTTPClient http;
    http.setTimeout(15000);
    http.setReuse(false);
    if (!http.begin(client, url)) return res;
    http.addHeader("Content-Type", "application/json");
    http.addHeader("Accept", "application/json");
    http.addHeader("User-Agent", "GlucoCube/" GLUCOCUBE_VERSION);
    res.status = http.POST(json);
    if (res.status > 0) res.body = http.getString();
    diag.httpStatus = res.status;
    diag.bodyBytes = res.body.length();
    diag.sslError = client.getLastSSLError();
    http.end();
    return res;
}

String quoted(const String& s) {
    JsonDocument doc;
    doc.set(s);
    String out;
    serializeJson(doc, out);
    return out;
}

Result classify(const Response& r) {
    if (r.status <= 0) return Result::NetworkError;
    const ErrorKind e = parseError(r.body.c_str());
    if (e == ErrorKind::BadCredentials) return Result::BadCredentials;
    return Result::ServerError;
}

// Two steps, as in Dexcom's own apps: account name -> account ID, then account ID -> session ID.
Result login(const Settings& s) {
    sessionId[0] = '\0';
    char accountId[40];
    Response r = post(s, "auth", "General/AuthenticatePublisherAccount",
                      String("{\"accountName\":") + quoted(s.dexcomUsername) + ",\"password\":" +
                          quoted(s.dexcomPassword) + ",\"applicationId\":\"" + APPLICATION_ID + "\"}");
    if (r.status != 200) return classify(r);
    if (!parseId(r.body.c_str(), accountId, sizeof accountId)) return Result::BadCredentials;

    r = post(s, "login", "General/LoginPublisherAccountById",
             String("{\"accountId\":\"") + accountId + "\",\"password\":" + quoted(s.dexcomPassword) +
                 ",\"applicationId\":\"" + APPLICATION_ID + "\"}");
    if (r.status != 200) return classify(r);
    if (!parseId(r.body.c_str(), sessionId, sizeof sessionId)) return Result::BadCredentials;
    return Result::Ok;
}

Result read(const Settings& s, int minutes, int maxCount, ReadingBuffer& out, bool& sessionExpired) {
    sessionExpired = false;
    const String path = String("Publisher/ReadPublisherLatestGlucoseValues?sessionId=") + sessionId +
                        "&minutes=" + minutes + "&maxCount=" + maxCount;
    Response r = post(s, "read", path, "");
    if (r.status == 200) {
        return parseReadings(r.body.c_str(), out) >= 0 ? Result::Ok : Result::ServerError;
    }
    if (r.status > 0 && parseError(r.body.c_str()) == ErrorKind::SessionExpired) {
        sessionExpired = true;
        return Result::ServerError;
    }
    return classify(r);
}

}  // namespace

Result fetch(const Settings& s, int minutes, int maxCount, ReadingBuffer& out) {
    if (!s.hasDexcom()) return Result::BadCredentials;
    if (sessionId[0] == '\0') {
        const Result l = login(s);
        if (l != Result::Ok) return l;
    }
    bool expired = false;
    Result r = read(s, minutes, maxCount, out, expired);
    if (expired) {
        // Sessions last a few hours; log in again once and retry.
        const Result l = login(s);
        if (l != Result::Ok) return l;
        r = read(s, minutes, maxCount, out, expired);
    }
    return r;
}

void reset() { sessionId[0] = '\0'; }

const Diag& lastDiag() { return diag; }

const char* describe(Result r) {
    switch (r) {
        case Result::Ok:
            return "connected";
        case Result::BadCredentials:
            return "login failed";
        case Result::NetworkError:
            return "cannot reach Dexcom";
        default:
            return "unexpected Dexcom response";
    }
}

}  // namespace dexcom
