#pragma once

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

namespace sbahn_logic {

static constexpr int MAX_DEP = 4;
static constexpr int MAX_FETCH_PAGES = 6;
static constexpr int MAX_OFFSET_MIN = 180;
static constexpr int64_t VALID_EPOCH_MIN = 1700000000LL;
static constexpr int16_t LANDSCAPE_W = 320;
static constexpr int16_t LANDSCAPE_H = 172;
static constexpr int MAX_DEST_GLYPHS = 20;
static constexpr int MAX_FOOTER_GLYPHS = 53;

struct Departure {
  char dest[40];
  char planStr[8];
  int delayMin;
  int64_t planEpochSec;
  int64_t realEpochSec;
  int32_t tripCode;
  bool cancelled;
  bool platformChanged;
};

static inline void safeCopy(char *dst, size_t dstSize, const char *src) {
  if (dstSize == 0) return;
  if (!src) {
    dst[0] = '\0';
    return;
  }
  size_t n = strlen(src);
  if (n >= dstSize) n = dstSize - 1;
  memcpy(dst, src, n);
  dst[n] = '\0';
}

static inline int16_t clampInt16(int32_t v, int16_t lo, int16_t hi) {
  if (v < lo) return lo;
  if (v > hi) return hi;
  return (int16_t)v;
}

static inline bool containsStr(const char *haystack, const char *needle) {
  return haystack && needle && (strstr(haystack, needle) != nullptr);
}

// ─── UTF-8 -> CP437 (Adafruit/Arduino_GFX glcdfont.h German umlauts) ────────
static inline size_t utf8ToCp437(const char *src, char *dst, size_t dstSize) {
  if (dstSize == 0) return 0;
  size_t i = 0;
  const uint8_t *p = (const uint8_t *)(src ? src : "");
  while (*p && i + 1 < dstSize) {
    if (p[0] == 0xC3 && p[1] != 0) {
      switch (p[1]) {
        case 0xA4: dst[i++] = (char)0x84; p += 2; continue; // ä
        case 0xB6: dst[i++] = (char)0x94; p += 2; continue; // ö
        case 0xBC: dst[i++] = (char)0x81; p += 2; continue; // ü
        case 0x84: dst[i++] = (char)0x8E; p += 2; continue; // Ä
        case 0x96: dst[i++] = (char)0x99; p += 2; continue; // Ö
        case 0x9C: dst[i++] = (char)0x9A; p += 2; continue; // Ü
        case 0x9F: dst[i++] = (char)0xE1; p += 2; continue; // ß
        default: break;
      }
    }
    dst[i++] = (char)(*p++);
  }
  dst[i] = '\0';
  return i;
}

static inline size_t countDisplayGlyphs(const char *utf8) {
  size_t count = 0;
  const uint8_t *p = (const uint8_t *)(utf8 ? utf8 : "");
  while (*p) {
    if ((*p & 0xC0) != 0x80) count++;
    p++;
  }
  return count;
}

// Truncates UTF-8 text by visual glyph count (never splits a multi-byte char)
// and appends '.' when truncated so it never collides with adjacent columns.
static inline size_t truncateDisplayText(const char *src, size_t maxGlyphs, char *dst, size_t dstSize) {
  if (dstSize == 0 || maxGlyphs == 0) {
    if (dstSize > 0) dst[0] = '\0';
    return 0;
  }
  const char *s = src ? src : "";
  size_t totalGlyphs = countDisplayGlyphs(s);
  if (totalGlyphs <= maxGlyphs) {
    safeCopy(dst, dstSize, s);
    return totalGlyphs;
  }

  size_t targetGlyphs = (maxGlyphs > 1) ? (maxGlyphs - 1) : maxGlyphs;
  size_t glyphs = 0;
  size_t out = 0;
  const uint8_t *p = (const uint8_t *)s;
  while (*p && glyphs < targetGlyphs) {
    size_t seqLen = 1;
    if ((*p & 0xE0) == 0xC0 && p[1] != 0) seqLen = 2;
    else if ((*p & 0xF0) == 0xE0 && p[1] != 0 && p[2] != 0) seqLen = 3;
    else if ((*p & 0xF8) == 0xF0 && p[1] != 0 && p[2] != 0 && p[3] != 0) seqLen = 4;

    if (out + seqLen + 2 > dstSize) break; // reserve '.' + '\0'
    for (size_t k = 0; k < seqLen; k++) dst[out++] = (char)p[k];
    p += seqLen;
    glyphs++;
  }
  if (maxGlyphs > 1 && out + 2 <= dstSize) {
    dst[out++] = '.';
    glyphs++;
  }
  dst[out] = '\0';
  return glyphs;
}

// ─── Time & Formatting ──────────────────────────────────────────────────────
static inline void formatClockHHMM(time_t t, char *buf, size_t bufSize) {
  if (bufSize == 0) return;
  struct tm ti;
  localtime_r(&t, &ti);
  snprintf(buf, bufSize, "%02d:%02d", ti.tm_hour, ti.tm_min);
}

static inline void formatEta(int64_t realEpochSec, int64_t nowSec, char *buf, size_t bufSize) {
  if (bufSize == 0) return;
  if (nowSec < VALID_EPOCH_MIN || realEpochSec < VALID_EPOCH_MIN) {
    buf[0] = '\0';
    return;
  }
  int64_t diff = realEpochSec - nowSec;
  int mins = (diff >= 0) ? (int)((diff + 30) / 60) : (int)((diff - 30) / 60);
  if (mins <= 0) {
    safeCopy(buf, bufSize, "sofort");
  } else {
    snprintf(buf, bufSize, "in %d'", mins);
  }
}

static inline void formatFooter(const char *lastErr, const char *lastUpdateStr, char *buf, size_t bufSize) {
  if (bufSize == 0) return;
  if (lastErr && lastErr[0] != '\0') {
    char shortErr[32];
    truncateDisplayText(lastErr, 28, shortErr, sizeof(shortErr));
    snprintf(buf, bufSize, "Fehler: %s | Rechts: Neu", shortErr);
  } else {
    const char *upd = (lastUpdateStr && lastUpdateStr[0]) ? lastUpdateStr : "--:--";
    snprintf(buf, bufSize, "Links: Richtung  |  Rechts: Neu  |  Stand %s", upd);
  }
  // Ensure footer never exceeds 320px width (53 chars)
  char tmp[80];
  truncateDisplayText(buf, MAX_FOOTER_GLYPHS, tmp, sizeof(tmp));
  safeCopy(buf, bufSize, tmp);
}

// ─── MVG S3 Filtering, Delay Calculation, Deduplication & Pagination ────────
static inline bool isWestOfGernlindenOrTerminus(const char *dst) {
  return containsStr(dst, "Mammendorf") ||
         containsStr(dst, "Maisach") ||
         containsStr(dst, "Gernlinden") ||
         containsStr(dst, "Malching") ||
         containsStr(dst, "Nannhofen") ||
         containsStr(dst, "Althegnenberg") ||
         containsStr(dst, "Haspelmoor");
}

static inline bool matchesDirection(uint8_t dir, const char *label, const char *dst, int platform) {
  if (!label || strcmp(label, "S3") != 0) return false;

  if (dir == 0) {
    // Gernlinden -> München: exclude west-bound termini; do NOT drop Munich-bound
    // trains solely because of platform==2 during a platformChanged event.
    if (dst && dst[0] != '\0') {
      return !isWestOfGernlindenOrTerminus(dst);
    }
    return platform != 2;
  }

  // Donnersbergerbrücke -> Gernlinden: must continue past Pasing/Olching!
  return containsStr(dst, "Mammendorf") ||
         containsStr(dst, "Maisach") ||
         containsStr(dst, "Gernlinden") ||
         containsStr(dst, "Malching");
}

static inline int computeEffectiveDelay(bool hasDelayField, int delayFieldVal, int64_t planMs, int64_t realMs) {
  int computed = 0;
  if (planMs > 0 && realMs > 0) {
    int64_t diffMs = realMs - planMs;
    if (diffMs >= 30000) {
      computed = (int)((diffMs + 30000) / 60000);
    }
  }
  int delay = hasDelayField ? delayFieldVal : computed;
  if (delay < 0) delay = 0;
  if (delay == 0 && computed > 0) delay = computed;
  return delay;
}

static inline int64_t sortKey(const Departure &d) {
  if (d.cancelled) return d.planEpochSec;
  return (d.realEpochSec > 0) ? d.realEpochSec : d.planEpochSec;
}

// Inserts a departure into a sorted array (deduplicated by tripCode or planEpochSec+dest).
// Returns true if inserted (or updated), false if duplicate/stale/beyond buffer.
static inline bool addDepartureUnique(Departure *list, int &count, int maxCount, const Departure &cand, int64_t nowSec) {
  if (cand.planEpochSec <= 0) return false;

  // Drop trains that already departed more than 90s ago (when clock is synced)
  if (!cand.cancelled && nowSec >= VALID_EPOCH_MIN) {
    int64_t effSec = (cand.realEpochSec > 0) ? cand.realEpochSec : cand.planEpochSec;
    if (effSec < nowSec - 90) return false;
  }

  // Deduplicate overlapping pagination windows (update in place & re-sort)
  for (int i = 0; i < count; i++) {
    bool sameTrip = (cand.tripCode > 0 && list[i].tripCode > 0 && cand.tripCode == list[i].tripCode);
    bool samePlan = (cand.planEpochSec == list[i].planEpochSec && strcmp(cand.dest, list[i].dest) == 0);
    if (sameTrip || samePlan) {
      list[i] = cand;
      for (int a = 0; a < count - 1; a++) {
        for (int b = a + 1; b < count; b++) {
          int64_t ka = sortKey(list[a]);
          int64_t kb = sortKey(list[b]);
          if (kb < ka || (kb == ka && list[b].planEpochSec < list[a].planEpochSec)) {
            Departure tmp = list[a];
            list[a] = list[b];
            list[b] = tmp;
          }
        }
      }
      return false;
    }
  }

  // Insert in ascending chronological order
  Departure buf[MAX_DEP + 1];
  int cap = (maxCount <= MAX_DEP) ? maxCount : MAX_DEP;
  int n = 0;
  bool inserted = false;
  int64_t candKey = sortKey(cand);

  for (int i = 0; i < count; i++) {
    int64_t curKey = sortKey(list[i]);
    if (!inserted && (candKey < curKey || (candKey == curKey && cand.planEpochSec < list[i].planEpochSec))) {
      buf[n++] = cand;
      inserted = true;
    }
    if (n < cap + 1) {
      buf[n++] = list[i];
    }
  }
  if (!inserted && n < cap + 1) {
    buf[n++] = cand;
    inserted = true;
  }

  int newCount = (n < cap) ? n : cap;
  for (int i = 0; i < newCount; i++) list[i] = buf[i];
  bool kept = (count < newCount);
  if (!kept) {
    // Check if candidate displaced the last entry
    for (int i = 0; i < newCount; i++) {
      if (list[i].planEpochSec == cand.planEpochSec && strcmp(list[i].dest, cand.dest) == 0) {
        kept = true;
        break;
      }
    }
  }
  count = newCount;
  return kept;
}

// Advances offsetInMinutes based on the latest plannedDepartureTime seen in the page,
// maintaining a 2-minute overlap so boundary departures are never skipped.
static inline int nextPageOffset(int currentOffsetMin, int64_t maxPlanEpochSec, int64_t nowSec) {
  int step = currentOffsetMin + 15;
  if (nowSec >= VALID_EPOCH_MIN && maxPlanEpochSec > nowSec) {
    int spanMin = (int)((maxPlanEpochSec - nowSec) / 60) - 2;
    if (spanMin > step) step = spanMin;
  }
  if (step <= currentOffsetMin) step = currentOffsetMin + 15;
  if (step > MAX_OFFSET_MIN) step = MAX_OFFSET_MIN + 1;
  return step;
}

// ─── Verified Landscape Touch Mapping (Waveshare ESP32-C6-Touch-LCD-1.47) ───
// Verified portrait (rotation=0): px = 171 - rx, py = ry (USB-C at bottom, py=319)
// rotation=1 (MX|MV): USB-C exits RIGHT (lx=319) -> tx = ry,       ty = rx
// rotation=3 (MY|MV): USB-C exits LEFT  (lx=0)   -> tx = 319 - ry, ty = 171 - rx
static inline void mapTouchToLandscape(uint16_t rx, uint16_t ry, uint8_t rotation, int16_t &tx, int16_t &ty) {
  if (rotation == 3) {
    tx = clampInt16((int32_t)(LANDSCAPE_W - 1) - (int32_t)ry, 0, LANDSCAPE_W - 1);
    ty = clampInt16((int32_t)(LANDSCAPE_H - 1) - (int32_t)rx, 0, LANDSCAPE_H - 1);
  } else {
    // rotation == 1 (default: USB-C exits RIGHT into cantilever mast)
    tx = clampInt16((int32_t)ry, 0, LANDSCAPE_W - 1);
    ty = clampInt16((int32_t)rx, 0, LANDSCAPE_H - 1);
  }
}

static inline bool isRawTouchValid(uint16_t rx, uint16_t ry) {
  // Filter occasional 0x0FFF disconnect spikes from AXS5106L
  return rx <= 240 && ry <= 400;
}

static inline bool isLeftButtonHit(int16_t tx, int16_t ty) {
  return tx >= 0 && tx < 98 && ty >= 0 && ty < 40;
}

} // namespace sbahn_logic
