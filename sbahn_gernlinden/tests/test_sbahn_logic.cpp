/*
 * Host-side C++ unit & live-API integration tests for sbahn_logic.h
 * Uses the exact same ArduinoJson v7 filter and logic compiled into ESP32-C6 firmware.
 *
 * Usage:
 *   ./test_sbahn_logic                                # run unit tests
 *   ./test_sbahn_logic --parse <dir> <nowSec> <off>   # parse MVG JSON from stdin (live test)
 */

#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <iostream>

#include "../sbahn_logic.h"

#ifdef HAS_ARDUINO_JSON
#include <ArduinoJson.h>
#endif

using namespace sbahn_logic;

static int testsPassed = 0;
static int testsFailed = 0;

#define CHECK(cond, msg) do { \
  if (!(cond)) { \
    fprintf(stderr, "FAIL [%s:%d]: %s\n", __FILE__, __LINE__, msg); \
    testsFailed++; \
  } else { \
    testsPassed++; \
  } \
} while (0)

static void testDirectionFiltering() {
  // Gernlinden -> München (dir = 0)
  CHECK(matchesDirection(0, "S3", "Holzkirchen", 1), "Gernlinden->Holzkirchen plat 1");
  CHECK(matchesDirection(0, "S3", "Deisenhofen", 1), "Gernlinden->Deisenhofen plat 1");
  CHECK(matchesDirection(0, "S3", "München Ost", 1), "Gernlinden->München Ost plat 1");
  CHECK(matchesDirection(0, "S3", "Holzkirchen", 2), "Gernlinden->Holzkirchen plat 2 (track change!)");
  CHECK(!matchesDirection(0, "S3", "Mammendorf", 2), "Gernlinden excludes Mammendorf");
  CHECK(!matchesDirection(0, "S3", "Maisach", 2), "Gernlinden excludes Maisach");
  CHECK(!matchesDirection(0, "S3", "Gernlinden", 2), "Gernlinden excludes terminating Gernlinden");
  CHECK(!matchesDirection(0, "S3", "Malching", 2), "Gernlinden excludes Malching");
  CHECK(matchesDirection(0, "S3", "", 1), "Gernlinden empty dest fallback plat 1");
  CHECK(!matchesDirection(0, "S3", "", 2), "Gernlinden empty dest fallback plat 2");
  CHECK(!matchesDirection(0, "S4", "Holzkirchen", 1), "Non-S3 excluded (S4)");
  CHECK(!matchesDirection(0, "S8", "Flughafen München", 1), "Non-S3 excluded (S8)");
  CHECK(!matchesDirection(0, "RB", "München Hbf", 1), "Non-S3 excluded (RB)");

  // Donnersbergerbrücke -> Gernlinden (dir = 1)
  CHECK(matchesDirection(1, "S3", "Mammendorf", 1), "Donnersb->Mammendorf");
  CHECK(matchesDirection(1, "S3", "Maisach", 1), "Donnersb->Maisach");
  CHECK(matchesDirection(1, "S3", "Gernlinden", 1), "Donnersb->Gernlinden");
  CHECK(matchesDirection(1, "S3", "Malching", 1), "Donnersb->Malching");
  CHECK(matchesDirection(1, "S3", "Mammendorf", 2), "Donnersb->Mammendorf track change");
  CHECK(!matchesDirection(1, "S3", "Olching", 1), "Donnersb excludes Olching short turn");
  CHECK(!matchesDirection(1, "S3", "Pasing", 1), "Donnersb excludes Pasing short turn");
  CHECK(!matchesDirection(1, "S3", "Holzkirchen", 3), "Donnersb excludes eastbound Holzkirchen");
  CHECK(!matchesDirection(1, "S3", "Deisenhofen", 3), "Donnersb excludes eastbound Deisenhofen");
  CHECK(!matchesDirection(1, "S1", "Freising", 1), "Donnersb excludes S1");
  CHECK(!matchesDirection(1, "S2", "Petershausen", 1), "Donnersb excludes S2");
  CHECK(!matchesDirection(1, "S4", "Geltendorf", 1), "Donnersb excludes S4");
}

static void testDelayCalculation() {
  int64_t t0 = 1798299600000LL;
  CHECK(computeEffectiveDelay(false, 0, t0, t0) == 0, "null delay, same time -> 0");
  CHECK(computeEffectiveDelay(false, 0, t0, t0 + 180000LL) == 3, "null delay, +3m real -> 3");
  CHECK(computeEffectiveDelay(false, 0, t0, t0 + 60000LL) == 1, "null delay, +1m real -> 1");
  CHECK(computeEffectiveDelay(false, 0, t0, t0 + 20000LL) == 0, "null delay, +20s -> 0");
  CHECK(computeEffectiveDelay(true, 0, t0, t0 + 300000LL) == 5, "zero field but +5m real -> 5");
  CHECK(computeEffectiveDelay(true, 7, t0, t0 + 420000LL) == 7, "explicit +7 -> 7");
  CHECK(computeEffectiveDelay(true, -2, t0, t0 - 120000LL) == 0, "negative early train clamped -> 0");
}

static void testDedupSortAndPagination() {
  int64_t now = 1798299000LL;
  Departure list[MAX_DEP];
  int count = 0;

  Departure d1{"Holzkirchen", "16:40", 0, now + 600, now + 600, 101, false, false};
  Departure d2{"Deisenhofen", "17:00", 5, now + 1800, now + 2100, 102, false, false};
  Departure d3{"Holzkirchen", "16:20", 12, now - 60, now + 660, 103, false, false}; // delayed past d1!
  Departure d4{"Holzkirchen", "16:40", 2, now + 600, now + 720, 101, false, false}; // duplicate trip 101 updated!
  Departure d5{"Ostbahnhof",  "17:20", 0, now + 3000, now + 3000, 104, true, false}; // cancelled
  Departure d6{"Holzkirchen", "17:40", 0, now + 4200, now + 4200, 105, false, false}; // 5th train, should drop
  Departure stale{"Holzkirchen", "16:10", 0, now - 600, now - 600, 99, false, false};

  CHECK(!addDepartureUnique(list, count, MAX_DEP, stale, now), "stale train dropped");
  CHECK(count == 0, "count still 0");

  CHECK(addDepartureUnique(list, count, MAX_DEP, d2, now), "insert d2");
  CHECK(addDepartureUnique(list, count, MAX_DEP, d1, now), "insert d1");
  CHECK(addDepartureUnique(list, count, MAX_DEP, d3, now), "insert d3");
  CHECK(count == 3, "3 unique trains");
  CHECK(list[0].tripCode == 101, "d1 (16:40 real) sorts before d3 (16:41 real)");
  CHECK(list[1].tripCode == 103, "d3 (16:41 real) second");
  CHECK(list[2].tripCode == 102, "d2 (17:05 real) third");

  CHECK(!addDepartureUnique(list, count, MAX_DEP, d4, now), "dup tripCode 101 not added twice");
  CHECK(count == 3, "still 3 trains after dedup");
  CHECK(list[1].tripCode == 101 && list[1].delayMin == 2, "updated trip 101 re-sorted behind d3");
  CHECK(list[0].tripCode == 103, "d3 stays first when d1 updated to +2'");

  CHECK(addDepartureUnique(list, count, MAX_DEP, d5, now), "insert cancelled d5");
  CHECK(count == 4, "count == 4");
  CHECK(list[3].cancelled, "cancelled d5 in slot 4");

  CHECK(!addDepartureUnique(list, count, MAX_DEP, d6, now), "5th later train dropped");
  CHECK(count == 4, "count capped at MAX_DEP=4");

  // Pagination offset progression
  int off = 0;
  int o1 = nextPageOffset(off, now + 22 * 60, now);
  CHECK(o1 == 20, "nextPageOffset(0, +22m) == 20 (2m overlap)");
  int o2 = nextPageOffset(o1, now + 25 * 60, now);
  CHECK(o2 == 35, "minimum forward step is +15m when span small");
  int o3 = nextPageOffset(MAX_OFFSET_MIN, now + 240 * 60, now);
  CHECK(o3 > MAX_OFFSET_MIN, "terminates cleanly past MAX_OFFSET_MIN");
  int o4 = nextPageOffset(0, 0, 0);
  CHECK(o4 == 15, "unsynced clock still advances by +15m");
}

static void testUtf8AndTruncation() {
  char cp[32];
  size_t len = utf8ToCp437("München äöüÄÖÜß", cp, sizeof(cp));
  CHECK(len == 15, "utf8ToCp437 glyph length == 15");
  CHECK((uint8_t)cp[1] == 0x81, "ü -> 0x81");
  CHECK((uint8_t)cp[8] == 0x84, "ä -> 0x84");
  CHECK((uint8_t)cp[9] == 0x94, "ö -> 0x94");
  CHECK((uint8_t)cp[10] == 0x81, "ü -> 0x81");
  CHECK((uint8_t)cp[11] == 0x8E, "Ä -> 0x8E");
  CHECK((uint8_t)cp[12] == 0x99, "Ö -> 0x99");
  CHECK((uint8_t)cp[13] == 0x9A, "Ü -> 0x9A");
  CHECK((uint8_t)cp[14] == 0xE1, "ß -> 0xE1");

  // Buffer overflow protection
  char small[4];
  size_t slen = utf8ToCp437("München", small, sizeof(small));
  CHECK(slen == 3 && small[3] == '\0', "utf8ToCp437 respects dstSize");

  // Visual glyph truncation (multi-byte UTF-8 safe!)
  char tr[40];
  size_t g1 = truncateDisplayText("Flughafen München", 20, tr, sizeof(tr));
  CHECK(g1 == 17 && strcmp(tr, "Flughafen München") == 0, "short UTF-8 string untouched");

  size_t g2 = truncateDisplayText("München Donnersbergerbrücke", 20, tr, sizeof(tr));
  CHECK(g2 == 20, "long UTF-8 string truncated to 20 glyphs");
  CHECK(countDisplayGlyphs(tr) == 20, "countDisplayGlyphs matches 20");
  CHECK(tr[strlen(tr) - 1] == '.', "ellipsis '.' appended");

  // Footer invariant
  char foot[80];
  formatFooter("", "16:23", foot, sizeof(foot));
  CHECK(countDisplayGlyphs(foot) <= MAX_FOOTER_GLYPHS, "normal footer fits 320px");
  formatFooter("A very very long unexpected MVG server error message", "16:23", foot, sizeof(foot));
  CHECK(countDisplayGlyphs(foot) <= MAX_FOOTER_GLYPHS, "error footer fits 320px");
}

static void testEtaAndTouch() {
  int64_t now = 1798299600LL;
  char buf[16];
  formatEta(now + 10, now, buf, sizeof(buf));
  CHECK(strcmp(buf, "sofort") == 0, "eta +10s -> sofort");
  formatEta(now + 60, now, buf, sizeof(buf));
  CHECK(strcmp(buf, "in 1'") == 0, "eta +60s -> in 1'");
  formatEta(now + 12 * 60, now, buf, sizeof(buf));
  CHECK(strcmp(buf, "in 12'") == 0, "eta +12m -> in 12'");
  formatEta(now + 600, 0, buf, sizeof(buf));
  CHECK(buf[0] == '\0', "unsynced clock -> empty ETA");

  // Touch rotation=1 (MX|MV, USB-C RIGHT): tx = ry, ty = rx
  int16_t tx = 0, ty = 0;
  mapTouchToLandscape(10, 20, 1, tx, ty);
  CHECK(tx == 20 && ty == 10, "rot=1 maps (rx=10,ry=20)->(tx=20,ty=10)");
  mapTouchToLandscape(171, 319, 1, tx, ty);
  CHECK(tx == 319 && ty == 171, "rot=1 max corner");
  mapTouchToLandscape(500, 900, 1, tx, ty);
  CHECK(tx == 319 && ty == 171, "rot=1 clamped");
  CHECK(!isRawTouchValid(0x0FFF, 0x0FFF), "AXS5106L 0xFFF spike rejected");
  CHECK(isRawTouchValid(100, 200), "normal touch accepted");

  // Touch rotation=3 (MY|MV, USB-C LEFT): tx = 319-ry, ty = 171-rx
  mapTouchToLandscape(10, 20, 3, tx, ty);
  CHECK(tx == 299 && ty == 161, "rot=3 maps (rx=10,ry=20)->(tx=299,ty=161)");

  // Left switch button hit-box boundaries
  CHECK(isLeftButtonHit(4, 4), "button top-left hit");
  CHECK(isLeftButtonHit(89, 23), "button bottom-right hit");
  CHECK(isLeftButtonHit(97, 39), "hit-box margin hit");
  CHECK(!isLeftButtonHit(98, 20), "right side refresh x=98");
  CHECK(!isLeftButtonHit(40, 40), "below button refresh y=40");
}

#ifdef HAS_ARDUINO_JSON
static int runLiveParse(int dir, int64_t nowSec) {
  setenv("TZ", "CET-1CEST,M3.5.0/2,M10.5.0/3", 1);
  tzset();

  // Read stdin JSON (one JSON array per line from curl pages, or single JSON array)
  std::string line;
  Departure accum[MAX_DEP];
  int accumCount = 0;
  int64_t maxPlanSec = 0;
  int rawTotal = 0;

  while (std::getline(std::cin, line)) {
    if (line.empty()) continue;
    JsonDocument filter;
    JsonObject fo = filter[0].to<JsonObject>();
    fo["label"]                 = true;
    fo["destination"]           = true;
    fo["platform"]              = true;
    fo["platformChanged"]       = true;
    fo["plannedDepartureTime"]  = true;
    fo["realtimeDepartureTime"] = true;
    fo["delayInMinutes"]        = true;
    fo["cancelled"]             = true;
    fo["tripCode"]              = true;

    JsonDocument doc;
    DeserializationError err = deserializeJson(doc, line, DeserializationOption::Filter(filter));
    if (err) {
      fprintf(stderr, "JSON error: %s\n", err.c_str());
      return 2;
    }
    JsonArray arr = doc.as<JsonArray>();
    for (JsonObject d : arr) {
      rawTotal++;
      int64_t planMs  = d["plannedDepartureTime"] | (int64_t)0;
      int64_t planSec = planMs / 1000LL;
      if (planSec > maxPlanSec) maxPlanSec = planSec;

      const char *lbl = d["label"] | "";
      const char *dst = d["destination"] | "";
      int plat        = d["platform"] | 0;
      if (!matchesDirection((uint8_t)dir, lbl, dst, plat)) continue;

      int64_t realMs   = d["realtimeDepartureTime"] | planMs;
      bool hasDelay    = !d["delayInMinutes"].isNull();
      int delayRaw     = hasDelay ? (int)(d["delayInMinutes"] | 0) : 0;
      int delay        = computeEffectiveDelay(hasDelay, delayRaw, planMs, realMs);
      bool cancelled   = d["cancelled"] | false;
      bool platChanged = d["platformChanged"] | false;
      int32_t tripCode = d["tripCode"] | (int32_t)0;

      Departure cand{};
      safeCopy(cand.dest, sizeof(cand.dest), dst);
      formatClockHHMM((time_t)planSec, cand.planStr, sizeof(cand.planStr));
      cand.delayMin        = delay;
      cand.planEpochSec    = planSec;
      cand.realEpochSec    = (realMs > 0) ? (realMs / 1000LL) : planSec;
      cand.tripCode        = tripCode;
      cand.cancelled       = cancelled;
      cand.platformChanged = platChanged;

      addDepartureUnique(accum, accumCount, MAX_DEP, cand, nowSec);
    }
  }

  // Output compact JSON summary for downstream verification & rendering
  printf("{\"dir\":%d,\"rawTotal\":%d,\"maxPlanSec\":%lld,\"count\":%d,\"departures\":[",
         dir, rawTotal, (long long)maxPlanSec, accumCount);
  for (int i = 0; i < accumCount; i++) {
    char eta[16];
    formatEta(accum[i].realEpochSec, nowSec, eta, sizeof(eta));
    char destDisp[40];
    truncateDisplayText(accum[i].dest, MAX_DEST_GLYPHS, destDisp, sizeof(destDisp));
    if (i > 0) printf(",");
    printf("{\"dest\":\"%s\",\"planStr\":\"%s\",\"delayMin\":%d,\"eta\":\"%s\",\"tripCode\":%d,\"cancelled\":%s}",
           destDisp, accum[i].planStr, accum[i].delayMin, eta,
           (int)accum[i].tripCode, accum[i].cancelled ? "true" : "false");
  }
  printf("]}\n");
  return 0;
}
#endif

int main(int argc, char **argv) {
  setenv("TZ", "CET-1CEST,M3.5.0/2,M10.5.0/3", 1);
  tzset();

  if (argc >= 4 && strcmp(argv[1], "--parse") == 0) {
#ifdef HAS_ARDUINO_JSON
    return runLiveParse(atoi(argv[2]), strtoll(argv[3], nullptr, 10));
#else
    fprintf(stderr, "Compiled without HAS_ARDUINO_JSON\n");
    return 1;
#endif
  }

  testDirectionFiltering();
  testDelayCalculation();
  testDedupSortAndPagination();
  testUtf8AndTruncation();
  testEtaAndTouch();

  printf("Unit tests: %d passed, %d failed\n", testsPassed, testsFailed);
  return testsFailed == 0 ? 0 : 1;
}
