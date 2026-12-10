#include "NightscoutClient.h"

#include <ESP8266HTTPClient.h>
#include <WiFiClientSecureBearSSL.h>
#include <time.h>

#include "NightscoutParse.h"
#include "RootCAs.h"

namespace nightscout {
namespace {

Diag diag;
BearSSL::Session session;  // resuming it skips the slow elliptic-curve handshake
int fragmentSupport = -1;  // -1 unknown, 0 no, 1 the server accepts 4 KB TLS records

// Splits "host" or "host:port".
void splitHost(const String& site, String& host, uint16_t& port) {
    const int colon = site.indexOf(':');
    host = colon < 0 ? site : site.substring(0, colon);
    port = colon < 0 ? 443 : (uint16_t)site.substring(colon + 1).toInt();
}

}  // namespace

Result fetch(const Settings& s, int maxCount, ReadingBuffer& out) {
    if (!s.hasSource()) return Result::BadCredentials;
    String host;
    uint16_t port;
    splitHost(s.siteHost, host, port);

    diag = Diag();
    const uint32_t started = millis();

    // A server that accepts the max-fragment-length extension lets a small buffer be enough. Only a
    // "yes" is remembered, because a failed probe may just be the network.
    if (fragmentSupport != 1) {
        fragmentSupport = BearSSL::WiFiClientSecure::probeMaxFragmentLength(host.c_str(), port, 4096) ? 1 : 0;
    }

    BearSSL::WiFiClientSecure client;
    static BearSSL::X509List* anchors = nullptr;
    if (anchors == nullptr) anchors = new BearSSL::X509List(SITE_ROOT_CAS);
    client.setTrustAnchors(anchors);
    client.setSession(&session);
    diag.heapBefore = ESP.getFreeHeap();
    diag.maxBlockBefore = ESP.getMaxFreeBlockSize();
    diag.tlsBuffer = fragmentSupport == 1 ? 4096 : 16384 + 325;
    client.setBufferSizes(diag.tlsBuffer, 512);
    client.setTimeout(20000);

    HTTPClient http;
    http.setTimeout(20000);
    http.setReuse(false);
    http.useHTTP10(true);  // no chunked encoding, so the body can be parsed straight from the stream
    const String path = String("/api/v1/entries/sgv.json?count=") + maxCount;
    if (!http.begin(client, host, port, path, true)) return Result::NetworkError;
    if (tokenIsBearer(s.siteToken.c_str())) {
        http.addHeader("Authorization", String("Bearer ") + s.siteToken);
    } else {
        http.addHeader("api-secret", s.siteToken);
    }
    http.addHeader("Accept", "application/json");
    http.setUserAgent("GlucoCube/" GLUCOCUBE_VERSION);

    Result result;
    const int status = http.GET();
    diag.httpStatus = status;
    if (status == 200) {
        diag.readings = parseEntries(http.getStream(), out, (int64_t)time(nullptr));
        result = diag.readings >= 0 ? Result::Ok : Result::ServerError;
    } else if (status == 401 || status == 403) {
        result = Result::BadCredentials;
    } else {
        result = status <= 0 ? Result::NetworkError : Result::ServerError;
    }
    diag.sslError = client.getLastSSLError();
    diag.tookMs = millis() - started;
    http.end();
    return result;
}

void reset() {
    session = BearSSL::Session();
    fragmentSupport = -1;
}

const Diag& lastDiag() { return diag; }

const char* describe(Result r) {
    switch (r) {
        case Result::Ok:
            return "connected";
        case Result::BadCredentials:
            return "token refused";
        case Result::NetworkError:
            return "cannot reach the site";
        default:
            return "unexpected site response";
    }
}

}  // namespace nightscout
