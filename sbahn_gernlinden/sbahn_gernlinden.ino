/*
 * Munich S3 Live Departure Monitor — Gernlinden <-> Donnersbergerbrücke
 * Board: Waveshare ESP32-C6-Touch-LCD-1.47 (320x172 landscape, rotation=1)
 *
 * Features:
 *   - Default view: Next 4 S3 departures Gernlinden -> München
 *   - Left on-screen button: Switch to next 4 S3 Donnersbergerbrücke -> Gernlinden
 *     (automatically paginates MVG's ~20-item trunk-line cap via offsetInMinutes
 *      so all 4 upcoming westbound S3 departures are reliably shown)
 *   - Tap right side: Force immediate refresh (auto-refresh every 30s)
 *   - Delay & cancellation highlighting:
 *       * On time:       green bar + dot + countdown
 *       * +1..+4 min:    amber row tint + amber "+X'" badge
 *       * >= +5 min:     red row tint + bright red "+X'" badge
 *       * Cancelled:     crimson row tint + strikethrough time + "FÄLLT AUS"
 *   - Built-in Wi-Fi setup captive portal ("S3-Gernlinden-Setup" @ 192.168.4.1)
 *     stored persistently in NVS. Hold BOOT (GPIO 9) >= 4s to reset Wi-Fi.
 */

#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <WebServer.h>
#include <DNSServer.h>
#include <Preferences.h>
#include <ArduinoJson.h>
#include <time.h>

#include "sbahn_logic.h"
#include "board_hw_landscape.h"

using sbahn_logic::Departure;
using sbahn_logic::MAX_DEP;
using sbahn_logic::MAX_FETCH_PAGES;
using sbahn_logic::MAX_OFFSET_MIN;
using sbahn_logic::VALID_EPOCH_MIN;

static const char *API_GERNLINDEN_BASE =
  "https://www.mvg.de/api/bgw-pt/v3/departures?globalId=de:09179:6130&transportTypes=SBAHN&limit=20&offsetInMinutes=";
static const char *API_DONNERSB_BASE =
  "https://www.mvg.de/api/bgw-pt/v3/departures?globalId=de:09162:8&transportTypes=SBAHN&limit=60&offsetInMinutes=";

static const uint32_t REFRESH_INTERVAL_MS    = 30000;
static const uint32_t WIFI_RETRY_INTERVAL_MS = 15000;
static const uint32_t BOOT_RESET_HOLD_MS     = 4000;

SBahnBoard board;
Preferences prefs;
WebServer *cfgServer = nullptr;
DNSServer *cfgDns    = nullptr;

enum AppMode : uint8_t { MODE_WIFI_SETUP, MODE_LIVE };
AppMode appMode = MODE_LIVE;

uint8_t currentDir = 0; // 0 = Gernlinden -> München, 1 = Donnersbergerbrücke -> Gernlinden
Departure deps[MAX_DEP];
int depCount = 0;

bool fetchOk = false;
char lastErr[40] = "";
char lastUpdateStr[8] = "--:--";
uint32_t lastFetchMs     = 0;
uint32_t lastDrawMs      = 0;
uint32_t lastWifiRetryMs = 0;
bool needFetch = true;
bool isFetching = false;
bool prevTouch = false;
uint32_t bootHoldStartMs = 0;
int lastBootHintSec = -1;
bool leftBtnFlash = false;
uint32_t leftBtnFlashUntil = 0;

String savedSsid = "";
String savedPass = "";
String cachedWifiOpts = "";
int lastApClients = -1;

// ─── Time Helpers ───────────────────────────────────────────────────────────
static String currentClockStr() {
  time_t now = time(nullptr);
  if ((int64_t)now < VALID_EPOCH_MIN) return "--:--";
  char buf[8];
  sbahn_logic::formatClockHHMM(now, buf, sizeof(buf));
  return String(buf);
}

// ─── Captive Wi-Fi Setup Portal ─────────────────────────────────────────────
static void scanNetworksForPortal() {
  WiFi.mode(WIFI_STA);
  WiFi.disconnect(false, false);
  delay(100);
  int n = WiFi.scanNetworks(false, false);
  cachedWifiOpts = "";
  for (int i = 0; i < n && i < 15; i++) {
    String s = WiFi.SSID(i);
    if (s.length() == 0) continue;
    String esc = s;
    esc.replace("&", "&amp;");
    esc.replace("<", "&lt;");
    esc.replace("\"", "&quot;");
    cachedWifiOpts += "<option value=\"" + esc + "\">" + esc + " (" + String(WiFi.RSSI(i)) + " dBm)</option>";
  }
  WiFi.scanDelete();
  Serial.printf("[SETUP] WLAN-Scan fertig: %d Netzwerke\n", n);
}

static void handleSetupRoot() {
  Serial.printf("[SETUP] HTTP %s %s\n",
                (cfgServer->method() == HTTP_GET) ? "GET" : "REQ",
                cfgServer->uri().c_str());

  String html = F(
    "<!doctype html><html lang=de><head><meta charset=utf-8>"
    "<meta name=viewport content='width=device-width,initial-scale=1'>"
    "<title>S3 Gernlinden WLAN</title><style>"
    "body{font-family:system-ui,sans-serif;background:#0a1e5e;color:#fff;padding:18px;max-width:420px;margin:auto}"
    "h1{font-size:20px;margin-bottom:6px}.badge{display:inline-block;background:#7b1fa2;padding:3px 10px;border-radius:6px;font-weight:bold;margin-right:8px}"
    "input,select,button{width:100%;box-sizing:border-box;margin:8px 0;padding:12px;border-radius:8px;border:1px solid #3b82f6;font-size:16px}"
    "input,select{background:#0b1428;color:#fff}button{background:#22c55e;color:#052e16;font-weight:bold;border:none;cursor:pointer}"
    "p{color:#cbd5e1;font-size:14px}</style></head><body>"
    "<h1><span class=badge>S3</span>Gernlinden Setup</h1>"
    "<p>WLAN auswählen oder eingeben, damit Live-Abfahrten von der MVG-API geladen werden:</p>"
    "<form method=POST action=/save>"
  );
  if (cachedWifiOpts.length() > 0) {
    html += "<select onchange=\"document.getElementById('ssid').value=this.value\"><option value=''>-- WLAN wählen --</option>" + cachedWifiOpts + "</select>";
  }
  html += F(
    "<input id=ssid name=ssid maxlength=32 placeholder='WLAN Name (SSID)' required>"
    "<input name=pass type=password maxlength=63 placeholder='WLAN Passwort'>"
    "<button type=submit>SPEICHERN &amp; STARTEN</button></form></body></html>"
  );
  cfgServer->sendHeader("Cache-Control", "no-store");
  cfgServer->send(200, "text/html; charset=utf-8", html);
}

static void handleSetupSave() {
  String s = cfgServer->arg("ssid");
  String p = cfgServer->arg("pass");
  s.trim();
  if (s.length() == 0 || s.length() > 32) {
    cfgServer->send(400, "text/plain; charset=utf-8", "Ungültiger WLAN-Name (SSID).");
    return;
  }
  prefs.begin("sbahn", false);
  prefs.putString("ssid", s);
  prefs.putString("pass", p);
  prefs.end();
  Serial.printf("[SETUP] WLAN gespeichert: '%s'\n", s.c_str());
  cfgServer->sendHeader("Cache-Control", "no-store");
  cfgServer->send(200, "text/html; charset=utf-8",
                  "<!doctype html><html><body style='font-family:system-ui;background:#0a1e5e;color:#fff;padding:24px;text-align:center'>"
                  "<h2>Gespeichert!</h2><p>ESP32 startet neu und verbindet sich mit dem WLAN...</p></body></html>");
  delay(800);
  ESP.restart();
}

static void startWifiSetupPortal() {
  appMode = MODE_WIFI_SETUP;
  // Scan BEFORE starting pure WIFI_AP so incoming HTTP requests are never dropped by channel hopping
  scanNetworksForPortal();

  WiFi.mode(WIFI_AP);
  WiFi.setSleep(false);
  IPAddress apIP(192, 168, 4, 1);
  IPAddress netmask(255, 255, 255, 0);
  WiFi.softAPConfig(apIP, apIP, netmask);
  bool apOk = WiFi.softAP("S3-Gernlinden-Setup", nullptr, 1, 0, 4);
  delay(150);
  IPAddress ip = WiFi.softAPIP();

  cfgDns = new DNSServer();
  cfgDns->start(53, "*", ip);

  cfgServer = new WebServer(80);
  cfgServer->on("/", HTTP_GET, handleSetupRoot);
  cfgServer->on("/save", HTTP_POST, handleSetupSave);
  cfgServer->on("/favicon.ico", HTTP_GET, []() { cfgServer->send(204); });
  cfgServer->onNotFound(handleSetupRoot);
  cfgServer->begin();

  lastApClients = WiFi.softAPgetStationNum();
  Serial.printf("[SETUP] AP=%s SSID='S3-Gernlinden-Setup' CH=1 IP=%s MAC=%s\n",
                apOk ? "OK" : "FEHLER",
                ip.toString().c_str(),
                WiFi.softAPmacAddress().c_str());
}

static void drawWifiSetupScreen() {
  Arduino_GFX *g = board.gfx;
  g->fillScreen(COL_SCREEN_BG);
  g->fillRect(0, 0, LCD_W, 30, COL_HEADER_BG);
  g->drawFastHLine(0, 29, LCD_W, COL_HEADER_LN);

  g->fillRoundRect(6, 4, 32, 22, 4, COL_S3_PURPLE);
  board.drawAACenteredIn(FONT_BOLD, "S3", 6, 32, 4, 22, COL_WHITE);
  board.drawAACenteredIn(FONT_HDR, "WLAN-Einrichtung erforderlich", 42, LCD_W - 46, 0, 29, COL_WHITE);

  board.drawAACenteredIn(FONT_HDR, "1. Mit WLAN verbinden:", 0, LCD_W, 38, 16, COL_MUTED);
  g->fillRoundRect(30, 56, LCD_W - 60, 28, 6, COL_BTN_BG);
  g->drawRoundRect(30, 56, LCD_W - 60, 28, 6, COL_BTN_BORDER);
  board.drawAACenteredIn(FONT_BOLD, "S3-Gernlinden-Setup", 30, LCD_W - 60, 56, 28, COL_AMBER_TXT);

  board.drawAACenteredIn(FONT_HDR, "2. Im Browser öffnen:", 0, LCD_W, 92, 16, COL_MUTED);
  board.drawAACenteredIn(FONT_BOLD, "http://192.168.4.1", 0, LCD_W, 110, 24, COL_CYAN);

  int clients = WiFi.softAPgetStationNum();
  char st[48];
  snprintf(st, sizeof(st), "AP aktiv (CH 1) | Verbunden: %d", clients);
  board.drawAACenteredIn(FONT_HDR, st, 0, LCD_W, 144, 18, clients > 0 ? COL_GREEN : COL_MUTED);
  board.flush();
}

static void drawConnectingScreen(const char *msg) {
  Arduino_GFX *g = board.gfx;
  g->fillScreen(COL_SCREEN_BG);
  g->fillRect(0, 0, LCD_W, 30, COL_HEADER_BG);
  g->drawFastHLine(0, 29, LCD_W, COL_HEADER_LN);
  g->fillRoundRect(6, 4, 32, 22, 4, COL_S3_PURPLE);
  board.drawAACenteredIn(FONT_BOLD, "S3", 6, 32, 4, 22, COL_WHITE);
  board.drawAACenteredIn(FONT_HDR, "Gernlinden → München", 42, LCD_W - 46, 0, 29, COL_WHITE);

  board.drawAACenteredIn(FONT_UI, msg, 0, LCD_W, 74, 24, COL_AMBER_TXT);
  board.drawAACenteredIn(FONT_HDR, "BOOT 4s halten = WLAN Setup", 0, LCD_W, 144, 18, COL_MUTED);
  board.flush();
}

static bool connectSavedWifi() {
  prefs.begin("sbahn", true);
  savedSsid = prefs.getString("ssid", "");
  savedPass = prefs.getString("pass", "");
  prefs.end();

  if (savedSsid.length() == 0) {
    return false;
  }

  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.begin(savedSsid.c_str(), savedPass.c_str());

  char msg[64];
  snprintf(msg, sizeof(msg), "Verbinde mit %.32s...", savedSsid.c_str());
  drawConnectingScreen(msg);

  uint32_t t0 = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - t0 < 12000) {
    delay(250);
  }
  if (WiFi.status() == WL_CONNECTED) {
    Serial.printf("[WIFI] Verbunden! IP=%s RSSI=%d dBm\n",
                  WiFi.localIP().toString().c_str(), WiFi.RSSI());
    configTzTime("CET-1CEST,M3.5.0/2,M10.5.0/3", "pool.ntp.org", "time.google.com");

    // Briefly wait for initial NTP sync so the first screen shows live clock & countdowns
    uint32_t ntpStart = millis();
    while ((int64_t)time(nullptr) < VALID_EPOCH_MIN && millis() - ntpStart < 3000) {
      delay(100);
    }
    Serial.printf("[NTP] Sync=%s (%ld)\n",
                  ((int64_t)time(nullptr) >= VALID_EPOCH_MIN) ? "OK" : "ausstehend",
                  (long)time(nullptr));
    return true;
  }
  Serial.println("[WIFI] Verbindung fehlgeschlagen.");
  return false;
}

// ─── MVG API Fetch (adaptive pagination for Donnersbergerbrücke) ────────────
static bool fetchDeparturesPage(uint8_t dir, int offsetMin, int64_t nowSec,
                                Departure *accum, int &accumCount,
                                int &rawItems, int64_t &maxPlanSec) {
  rawItems = 0;
  maxPlanSec = 0;

  WiFiClientSecure client;
  client.setInsecure(); // public read-only MVG departure board

  HTTPClient http;
  char url[160];
  const char *base = (dir == 0) ? API_GERNLINDEN_BASE : API_DONNERSB_BASE;
  snprintf(url, sizeof(url), "%s%d", base, offsetMin);

  http.setTimeout(9000);
  http.useHTTP10(true);
  if (!http.begin(client, url)) {
    strlcpy(lastErr, "HTTP init Fehler", sizeof(lastErr));
    return false;
  }
  http.addHeader("User-Agent", "ESP32-S3-Gernlinden/1.1");
  http.addHeader("Accept", "application/json");

  int code = http.GET();
  if (code != HTTP_CODE_OK) {
    snprintf(lastErr, sizeof(lastErr), "MVG HTTP %d", code);
    http.end();
    return false;
  }

  // Filter keeps memory footprint tiny on ESP32-C6 (no PSRAM)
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
  DeserializationError err = deserializeJson(doc, http.getStream(), DeserializationOption::Filter(filter));
  http.end();

  if (err) {
    snprintf(lastErr, sizeof(lastErr), "JSON %s", err.c_str());
    return false;
  }

  JsonArray arr = doc.as<JsonArray>();
  for (JsonObject d : arr) {
    rawItems++;
    int64_t planMs = d["plannedDepartureTime"] | (int64_t)0;
    int64_t planSec = planMs / 1000LL;
    if (planSec > maxPlanSec) maxPlanSec = planSec;

    const char *lbl = d["label"] | "";
    const char *dst = d["destination"] | "";
    int plat        = d["platform"] | 0;
    if (!sbahn_logic::matchesDirection(dir, lbl, dst, plat)) continue;

    int64_t realMs     = d["realtimeDepartureTime"] | planMs;
    bool hasDelay      = !d["delayInMinutes"].isNull();
    int delayRaw       = hasDelay ? (int)(d["delayInMinutes"] | 0) : 0;
    int delay          = sbahn_logic::computeEffectiveDelay(hasDelay, delayRaw, planMs, realMs);
    bool cancelled     = d["cancelled"] | false;
    bool platChanged   = d["platformChanged"] | false;
    int32_t tripCode   = d["tripCode"] | (int32_t)0;

    Departure cand{};
    sbahn_logic::safeCopy(cand.dest, sizeof(cand.dest), dst);
    sbahn_logic::formatClockHHMM((time_t)planSec, cand.planStr, sizeof(cand.planStr));
    cand.delayMin        = delay;
    cand.planEpochSec    = planSec;
    cand.realEpochSec    = (realMs > 0) ? (realMs / 1000LL) : planSec;
    cand.tripCode        = tripCode;
    cand.cancelled       = cancelled;
    cand.platformChanged = platChanged;

    sbahn_logic::addDepartureUnique(accum, accumCount, MAX_DEP, cand, nowSec);
  }
  return true;
}

static bool fetchDepartures(uint8_t dir) {
  if (WiFi.status() != WL_CONNECTED) {
    strlcpy(lastErr, "Kein WLAN", sizeof(lastErr));
    return false;
  }

  uint32_t t0 = millis();
  int64_t nowSec = (int64_t)time(nullptr);

  Departure accum[MAX_DEP];
  int accumCount = 0;
  int offsetMin = 0;
  int pagesFetched = 0;
  bool anyPageOk = false;

  // MVG caps Donnersbergerbrücke responses at ~20-22 items (~20-25 min window),
  // so paginate forward with a 2-minute overlap until 4 unique S3 trains are found.
  for (int page = 0; page < MAX_FETCH_PAGES && accumCount < MAX_DEP && offsetMin <= MAX_OFFSET_MIN; page++) {
    int rawItems = 0;
    int64_t maxPlanSec = 0;
    bool ok = fetchDeparturesPage(dir, offsetMin, nowSec, accum, accumCount, rawItems, maxPlanSec);
    if (!ok) {
      if (!anyPageOk) return false;
      Serial.printf("[MVG] Seite %d (off=%d) fehlgeschlagen: %s\n", page, offsetMin, lastErr);
      break;
    }
    anyPageOk = true;
    pagesFetched++;
    if (rawItems == 0) break;
    if (accumCount >= MAX_DEP) break;

    // On Gernlinden (single line), stop if one page already returned empty beyond window
    int nextOff = sbahn_logic::nextPageOffset(offsetMin, maxPlanSec, nowSec);
    if (nextOff <= offsetMin) break;
    offsetMin = nextOff;
  }

  // Copy into active state only after at least one page succeeded
  for (int i = 0; i < accumCount; i++) deps[i] = accum[i];
  depCount = accumCount;
  fetchOk = true;
  lastErr[0] = '\0';
  String clk = currentClockStr();
  strlcpy(lastUpdateStr, clk.c_str(), sizeof(lastUpdateStr));

  Serial.printf("[MVG] Dir=%u OK in %lu ms (%d S., %d S3, Heap=%lu B)\n",
                (unsigned)dir, (unsigned long)(millis() - t0),
                pagesFetched, depCount, (unsigned long)ESP.getFreeHeap());
  for (int i = 0; i < depCount; i++) {
    Serial.printf("  #%d %s -> %-18s +%d'%s\n",
                  i + 1, deps[i].planStr, deps[i].dest,
                  deps[i].delayMin, deps[i].cancelled ? " [CANCELLED]" : "");
  }
  return true;
}

// ─── UI Rendering (320x172 Landscape, NO Gl.1 pill) ─────────────────────────
static void drawWifiBars(int16_t x, int16_t y, uint16_t col) {
  Arduino_GFX *g = board.gfx;
  g->fillRect(x,     y + 6, 2, 3, col);
  g->fillRect(x + 3, y + 4, 2, 5, col);
  g->fillRect(x + 6, y + 1, 2, 8, col);
}

static void drawBoard() {
  Arduino_GFX *g = board.gfx;
  g->fillScreen(COL_SCREEN_BG);

  // ── Header (30 px, DB Navy, crisp Helvetica Neue) ────────────────────────
  g->fillRect(0, 0, LCD_W, 30, COL_HEADER_BG);
  g->drawFastHLine(0, 29, LCD_W, COL_HEADER_LN);

  // Left switch button
  bool btnLit = leftBtnFlash && ((int32_t)(leftBtnFlashUntil - millis()) > 0);
  g->fillRoundRect(3, 4, 84, 22, 4, btnLit ? COL_BTN_ACTIVE : COL_BTN_BG);
  g->drawRoundRect(3, 4, 84, 22, 4, COL_BTN_BORDER);
  board.drawAACenteredIn(FONT_HDR, currentDir == 0 ? "< Donnersb." : "< Gernlinden", 3, 84, 4, 22, COL_WHITE);

  // Title
  const char *title = (currentDir == 0) ? "Gernlinden → München" : "Donnersb. → Gernlinden";
  board.drawAACenteredIn(FONT_HDR, title, 90, 166, 0, 29, COL_WHITE);

  // Clock & Wi-Fi bars
  String clk = currentClockStr();
  board.drawAAText(FONT_HDR, clk.c_str(), 266, 0, 29, COL_AMBER_TXT);
  drawWifiBars(306, 9, WiFi.status() == WL_CONNECTED ? COL_GREEN : COL_RED);

  // ── 4 Departure Rows (31 px each, ~55% bigger anti-aliased text, NO Gl.1) ─
  int64_t nowSec = (int64_t)time(nullptr);
  int16_t y = 30;

  if (!fetchOk && depCount == 0) {
    board.drawAACenteredIn(FONT_UI, lastErr[0] ? lastErr : "Lade MVG Live-Daten...", 0, LCD_W, 68, 24, COL_AMBER_TXT);
    board.drawAACenteredIn(FONT_HDR, "Rechts tippen: Neu laden", 0, LCD_W, 102, 18, COL_MUTED);
  } else if (depCount == 0) {
    board.drawAACenteredIn(FONT_UI, "Keine S3-Abfahrten gefunden", 0, LCD_W, 74, 24, COL_MUTED);
  } else {
    for (int i = 0; i < MAX_DEP; i++) {
      if (i >= depCount) {
        g->fillRect(0, y, LCD_W, 31, (i % 2 == 0) ? COL_ROW_EVEN : COL_ROW_ODD);
        g->drawFastHLine(0, y + 31, LCD_W, COL_DIVIDER);
        y += 32;
        continue;
      }

      const Departure &d = deps[i];
      uint16_t bg, accent;
      if (d.cancelled) {
        bg = COL_ROW_CANCEL; accent = COL_RED;
      } else if (d.delayMin >= 5) {
        bg = COL_ROW_MAJOR; accent = COL_RED;
      } else if (d.delayMin > 0) {
        bg = COL_ROW_MINOR; accent = COL_AMBER;
      } else {
        bg = (i % 2 == 0) ? COL_ROW_EVEN : COL_ROW_ODD;
        accent = COL_GREEN;
      }

      g->fillRect(0, y, LCD_W, 31, bg);
      g->fillRect(0, y, 4, 31, accent);
      g->drawFastHLine(0, y + 31, LCD_W, COL_DIVIDER);

      // S3 purple badge
      g->fillRoundRect(7, y + 5, 32, 22, 4, COL_S3_PURPLE);
      board.drawAACenteredIn(FONT_BOLD, "S3", 7, 32, y + 5, 22, COL_WHITE);

      // Destination (clipped cleanly before 168px time column)
      board.drawAAText(FONT_UI, d.dest, 45, y, 31, d.cancelled ? COL_MUTED : COL_WHITE, 164);

      // Scheduled time (bold, double red strikethrough when cancelled)
      board.drawAAText(FONT_BOLD, d.planStr, 168, y, 31, d.cancelled ? COL_MUTED : COL_WHITE);
      if (d.cancelled) {
        g->drawFastHLine(166, y + 15, 40, COL_RED);
        g->drawFastHLine(166, y + 16, 40, COL_RED);
      }

      // Countdown string
      char etaBuf[16];
      sbahn_logic::formatEta(d.realEpochSec, nowSec, etaBuf, sizeof(etaBuf));

      // Delay badge & ETA
      if (d.cancelled) {
        g->fillRoundRect(214, y + 4, 100, 23, 4, COL_RED_DARK);
        board.drawAACenteredIn(FONT_BOLD, "FÄLLT AUS", 214, 100, y + 5, 22, COL_WHITE);
      } else if (d.delayMin >= 5) {
        char dbuf[12];
        snprintf(dbuf, sizeof(dbuf), "+%d'", d.delayMin);
        g->fillRoundRect(214, y + 5, 40, 22, 4, COL_RED_DARK);
        board.drawAACenteredIn(FONT_BOLD, dbuf, 214, 40, y + 5, 22, COL_WHITE);
        board.drawAAText(FONT_UI, etaBuf, 261, y, 31, COL_RED);
      } else if (d.delayMin > 0) {
        char dbuf[12];
        snprintf(dbuf, sizeof(dbuf), "+%d'", d.delayMin);
        g->fillRoundRect(214, y + 5, 40, 22, 4, COL_AMBER);
        board.drawAACenteredIn(FONT_BOLD, dbuf, 214, 40, y + 5, 22, COL_BLACK);
        board.drawAAText(FONT_UI, etaBuf, 261, y, 31, COL_AMBER_TXT);
      } else {
        g->fillCircle(234, y + 16, 4, COL_GREEN);
        board.drawAAText(FONT_UI, etaBuf, 261, y, 31, COL_GREEN);
      }

      y += 32;
    }
  }

  // ── Footer (14 px) ───────────────────────────────────────────────────────
  g->fillRect(0, 158, LCD_W, 14, COL_FOOTER_BG);
  g->drawFastHLine(0, 158, LCD_W, COL_DIVIDER);
  char foot[80];
  uint16_t footCol = COL_MUTED;
  if (bootHoldStartMs != 0 && (millis() - bootHoldStartMs) >= 1000) {
    int rem = (int)((BOOT_RESET_HOLD_MS - (millis() - bootHoldStartMs) + 999) / 1000);
    if (rem < 1) rem = 1;
    snprintf(foot, sizeof(foot), "BOOT halten: WLAN Reset in %ds...", rem);
    footCol = COL_AMBER_TXT;
  } else if (isFetching) {
    snprintf(foot, sizeof(foot), "Aktualisiere %s...", (currentDir == 0) ? "Gernlinden" : "Donnersb.");
    footCol = COL_CYAN;
  } else {
    sbahn_logic::formatFooter(lastErr, lastUpdateStr, foot, sizeof(foot));
    if (lastErr[0]) footCol = COL_AMBER_TXT;
  }
  board.drawCenteredIn(foot, 0, LCD_W, 161, 1, footCol);

  board.flush();
}

// ─── Arduino Lifecycle ──────────────────────────────────────────────────────
void setup() {
  Serial.begin(115200);
  delay(500);
  Serial.println("\n=== Munich S3 Departure Monitor (Gernlinden <-> Donnersb.) ===");
  Serial.printf("[CFG] LCD_ROTATION=%d (320x172 landscape)\n", LCD_ROTATION);

  board.begin();
  Serial.printf("[LCD] Canvas=%d Touch=%d Heap=%lu B\n",
                board.useCanvas ? 1 : 0, board.touchOk ? 1 : 0,
                (unsigned long)ESP.getFreeHeap());

  if (!connectSavedWifi()) {
    startWifiSetupPortal();
    drawWifiSetupScreen();
    return;
  }

  appMode = MODE_LIVE;
  drawBoard();
  needFetch = true;
}

void loop() {
  uint32_t now = millis();

  // Long-press BOOT (GPIO 9) >= 4s -> reset saved Wi-Fi & launch setup portal
  if (digitalRead(BOOT_BTN_PIN) == LOW) {
    if (bootHoldStartMs == 0) {
      bootHoldStartMs = now;
      lastBootHintSec = -1;
    } else {
      uint32_t held = now - bootHoldStartMs;
      if (held >= BOOT_RESET_HOLD_MS) {
        Serial.println("[BOOT] 4s gehalten -> WLAN-Daten gelöscht, Neustart...");
        prefs.begin("sbahn", false);
        prefs.clear();
        prefs.end();
        delay(100);
        ESP.restart();
      } else if (appMode == MODE_LIVE && held >= 1000) {
        int rem = (int)((BOOT_RESET_HOLD_MS - held + 999) / 1000);
        if (rem != lastBootHintSec) {
          lastBootHintSec = rem;
          drawBoard();
        }
      }
    }
  } else if (bootHoldStartMs != 0) {
    bool hadHint = (lastBootHintSec != -1);
    bootHoldStartMs = 0;
    lastBootHintSec = -1;
    if (hadHint && appMode == MODE_LIVE) drawBoard();
  }

  if (appMode == MODE_WIFI_SETUP) {
    if (cfgDns)    cfgDns->processNextRequest();
    if (cfgServer) cfgServer->handleClient();
    int c = WiFi.softAPgetStationNum();
    if (c != lastApClients) {
      lastApClients = c;
      Serial.printf("[SETUP] Verbundene Geräte: %d\n", c);
      drawWifiSetupScreen();
    }
    delay(10);
    return;
  }

  // Non-blocking Wi-Fi reconnect if router dropped out
  if (WiFi.status() != WL_CONNECTED && (now - lastWifiRetryMs >= WIFI_RETRY_INTERVAL_MS)) {
    lastWifiRetryMs = now;
    Serial.println("[WIFI] Verbindung verloren -> reconnect...");
    WiFi.reconnect();
  }

  // Clear left button flash promptly once timer expires
  if (leftBtnFlash && (int32_t)(now - leftBtnFlashUntil) >= 0) {
    leftBtnFlash = false;
    drawBoard();
    lastDrawMs = now;
  }

  // Touch input: ONLY the left button switches direction; right side refreshes
  int16_t tx = 0, ty = 0;
  bool touching = board.readTouch(tx, ty);
  if (touching && !prevTouch) {
    Serial.printf("[TOUCH] x=%d y=%d\n", tx, ty);
    if (sbahn_logic::isLeftButtonHit(tx, ty)) {
      currentDir = (currentDir == 0) ? 1 : 0;
      leftBtnFlash = true;
      leftBtnFlashUntil = now + 220;
      depCount = 0;
      fetchOk = false;
      lastErr[0] = '\0';
      isFetching = true;
      drawBoard();
      needFetch = true;
    } else {
      isFetching = true;
      drawBoard();
      needFetch = true;
    }
  }
  prevTouch = touching;

  // Periodic refresh every 30s
  if (needFetch || (now - lastFetchMs >= REFRESH_INTERVAL_MS)) {
    needFetch = false;
    lastFetchMs = now;
    isFetching = true;
    fetchDepartures(currentDir);
    isFetching = false;
    drawBoard();
    lastDrawMs = now;
  }

  // Update clock / countdown every 10s
  if (now - lastDrawMs >= 10000) {
    drawBoard();
    lastDrawMs = now;
  }

  delay(30);
}
