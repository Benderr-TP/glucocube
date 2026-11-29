// Host tests for the glucose model and the Dexcom Share parser: make -C test/host test
#include <cstdio>
#include <cstring>

#include "DexcomParse.h"
#include "Glucose.h"
#include "Schedule.h"

static int failures = 0;
#define CHECK(cond)                                                    \
    do {                                                               \
        if (!(cond)) {                                                 \
            printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond);     \
            failures++;                                                \
        }                                                              \
    } while (0)

static void testDates() {
    CHECK(parseDexcomDate("Date(1703182152000)") == 1703182152);
    CHECK(parseDexcomDate("/Date(1703182152000-0500)/") == 1703182152);
    CHECK(parseDexcomDate("Date()") == 0);
    CHECK(parseDexcomDate("nonsense") == 0);
    CHECK(parseDexcomDate(nullptr) == 0);
}

static void testTrends() {
    CHECK(trendFromName("Flat") == Trend::Flat);
    CHECK(trendFromName("DoubleDown") == Trend::DoubleDown);
    CHECK(trendFromName("Sideways") == Trend::None);
    CHECK(trendFromNumber(4) == Trend::Flat);
    CHECK(trendFromNumber(42) == Trend::None);
}

static void testLevelsAndFormat() {
    Limits l;
    CHECK(levelOf(50, l) == Level::UrgentLow);
    CHECK(levelOf(55, l) == Level::UrgentLow);
    CHECK(levelOf(69, l) == Level::Low);
    CHECK(levelOf(70, l) == Level::InRange);
    CHECK(levelOf(180, l) == Level::InRange);
    CHECK(levelOf(181, l) == Level::High);
    CHECK(levelOf(250, l) == Level::UrgentHigh);
    char b[8];
    formatGlucose(123, Units::MgDl, b, sizeof b);
    CHECK(strcmp(b, "123") == 0);
    formatGlucose(100, Units::MmolL, b, sizeof b);
    CHECK(strcmp(b, "5.6") == 0);
    formatGlucose(39, Units::MgDl, b, sizeof b);
    CHECK(strcmp(b, "LOW") == 0);
    formatGlucose(401, Units::MmolL, b, sizeof b);
    CHECK(strcmp(b, "HIGH") == 0);
}

static void testBuffer() {
    ReadingBuffer rb;
    for (int i = 0; i < 50; i++) rb.add({1000 + i * 300, (int16_t)(100 + i), Trend::Flat});
    CHECK(rb.size() == MAX_READINGS);
    CHECK(rb[0].epoch == 1000 + 10 * 300);
    CHECK(rb.latest().mgdl == 149);
    // Out-of-order and duplicate readings.
    ReadingBuffer b2;
    CHECK(b2.add({600, 120, Trend::Flat}));
    CHECK(b2.add({0, 100, Trend::Flat}));
    CHECK(b2.add({300, 110, Trend::Flat}));
    CHECK(!b2.add({300, 111, Trend::Flat}));
    CHECK(b2.size() == 3 && b2[1].mgdl == 111 && b2[0].epoch == 0 && b2[2].epoch == 600);
    b2.dropOlderThan(300);
    CHECK(b2.size() == 2 && b2[0].epoch == 300);

    char d[10];
    CHECK(formatDelta(b2, Units::MgDl, d, sizeof d) && strcmp(d, "+9") == 0);
    ReadingBuffer gap;
    gap.add({0, 100, Trend::Flat});
    gap.add({900, 130, Trend::Flat});
    CHECK(!formatDelta(gap, Units::MgDl, d, sizeof d));
    ReadingBuffer mm;
    mm.add({0, 100, Trend::Flat});
    mm.add({300, 94, Trend::Flat});
    CHECK(formatDelta(mm, Units::MmolL, d, sizeof d) && strcmp(d, "-0.3") == 0);
}

static void testDexcomParsing() {
    char id[40];
    CHECK(dexcom::parseId("\"1234abcd-12ab-34cd-56ef-1234567890ab\"", id, sizeof id));
    CHECK(strcmp(id, "1234abcd-12ab-34cd-56ef-1234567890ab") == 0);
    CHECK(!dexcom::parseId("\"00000000-0000-0000-0000-000000000000\"", id, sizeof id));
    CHECK(!dexcom::parseId("{\"Code\":\"x\"}", id, sizeof id));

    CHECK(dexcom::parseError("{\"Code\":\"SessionIdNotFound\",\"Message\":\"m\"}") ==
          dexcom::ErrorKind::SessionExpired);
    CHECK(dexcom::parseError("{\"Code\":\"AccountPasswordInvalid\"}") == dexcom::ErrorKind::BadCredentials);
    CHECK(dexcom::parseError("{\"Code\":\"SSO_AuthenticateAccountNotFound\"}") ==
          dexcom::ErrorKind::BadCredentials);
    CHECK(dexcom::parseError("<html>") == dexcom::ErrorKind::Other);

    const char* body =
        "[{\"WT\":\"Date(1703182452000)\",\"ST\":\"Date(1703182452000)\",\"DT\":\"Date(1703182452000-0500)\","
        "\"Value\":131,\"Trend\":\"FortyFiveUp\"},"
        "{\"WT\":\"Date(1703182152000)\",\"Value\":120,\"Trend\":4},"
        "{\"WT\":\"bad\",\"Value\":99,\"Trend\":\"Flat\"}]";
    ReadingBuffer rb;
    CHECK(dexcom::parseReadings(body, rb) == 2);
    CHECK(rb.size() == 2);
    CHECK(rb[0].epoch == 1703182152 && rb[0].mgdl == 120 && rb[0].trend == Trend::Flat);
    CHECK(rb.latest().mgdl == 131 && rb.latest().trend == Trend::FortyFiveUp);
    CHECK(dexcom::parseReadings("{\"Code\":\"x\"}", rb) == -1);
    CHECK(dexcom::parseReadings("[]", rb) == 0);
}

static void testNightWindow() {
    // 22:00-06:00 wraps midnight
    CHECK(inDailyWindow(22 * 60, 22 * 60, 6 * 60));
    CHECK(inDailyWindow(23 * 60 + 59, 22 * 60, 6 * 60));
    CHECK(inDailyWindow(0, 22 * 60, 6 * 60));
    CHECK(inDailyWindow(5 * 60 + 59, 22 * 60, 6 * 60));
    CHECK(!inDailyWindow(6 * 60, 22 * 60, 6 * 60));
    CHECK(!inDailyWindow(12 * 60, 22 * 60, 6 * 60));
    // same-day window 13:00-15:00
    CHECK(inDailyWindow(14 * 60, 13 * 60, 15 * 60));
    CHECK(!inDailyWindow(15 * 60, 13 * 60, 15 * 60));
    CHECK(!inDailyWindow(12 * 60, 13 * 60, 15 * 60));
    // empty window
    CHECK(!inDailyWindow(600, 600, 600));
    CHECK(parseClockMinutes("22:30", -1) == 1350);
    CHECK(parseClockMinutes("06:00", -1) == 360);
    CHECK(parseClockMinutes("6:05", -1) == 365);
    CHECK(parseClockMinutes("24:00", -1) == -1);
    CHECK(parseClockMinutes("12:60", -1) == -1);
    CHECK(parseClockMinutes("12:5", -1) == -1);
    CHECK(parseClockMinutes("", -1) == -1);
    CHECK(parseClockMinutes("abc", -1) == -1);
    CHECK(parseClockMinutes("10:00x", -1) == -1);
}

int main() {
    testNightWindow();
    testDates();
    testTrends();
    testLevelsAndFormat();
    testBuffer();
    testDexcomParsing();
    if (failures == 0) printf("All tests passed.\n");
    return failures == 0 ? 0 : 1;
}
