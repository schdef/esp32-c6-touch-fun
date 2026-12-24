#pragma once

#include <WiFi.h>
#include <WebServer.h>
#include <DNSServer.h>
#include "board_hw.h"

// ─── App 7: Christmas Party "Meme / Message Beamer" (Wi-Fi AP + Captive Web) ──
// Starts Wi-Fi hotspot "XmasFunBox" (open) ONLY while this app is active!
// Anyone at the table joins Wi-Fi & visits http://192.168.4.1 (or captive popup)
// to beam funny Christmas roasts, messages, or theme badges straight to the screen.
class AppPartyBeamer {
public:
  bool apRunning = false;
  WebServer *server = nullptr;
  DNSServer *dns    = nullptr;

  String headline = "MERRY XMAS!";
  String message  = "Join WiFi 'XmasFunBox' & beam a funny roast here!";
  String sender   = "Santa HQ";
  uint8_t theme   = 0; // 0=Red/Gold, 1=Snow/Cyan, 2=Elf/Green, 3=Coal/Orange
  uint32_t msgCount = 0;
  uint32_t flashUntilMs = 0;
  uint8_t presetIdx = 0;

  void enter() {
    if (!apRunning) {
      WiFi.mode(WIFI_AP);
      WiFi.softAP("XmasFunBox"); // Open party hotspot for instant phone join
      delay(80);
      IPAddress ip = WiFi.softAPIP();

      dns = new DNSServer();
      dns->start(53, "*", ip);

      server = new WebServer(80);
      server->on("/", HTTP_GET, [this]() { handleRoot(); });
      server->on("/beam", HTTP_POST, [this]() { handleBeam(); });
      server->onNotFound([this]() { handleRoot(); });
      server->begin();
      apRunning = true;
    }
  }

  void leave() {
    if (apRunning) {
      if (server) { server->stop(); delete server; server = nullptr; }
      if (dns)    { dns->stop();    delete dns;    dns = nullptr; }
      WiFi.softAPdisconnect(true);
      WiFi.mode(WIFI_OFF);
      apRunning = false;
    }
  }

  bool update(BoardHW &hw, const InputState &in) {
    Arduino_GFX *g = hw.gfx;
    uint32_t now = in.now;

    if (apRunning) {
      if (dns)    dns->processNextRequest();
      if (server) server->handleClient();
    }

    // Tap bottom button to cycle built-in party roasts offline too!
    if (in.wasTap && in.ty > 246) {
      cycleBuiltInRoast(now);
    }

    // ─── Draw ────────────────────────────────────────────────────────────────
    uint16_t bgCol     = (theme == 0) ? 0x3801 : (theme == 1 ? C_NIGHT : (theme == 2 ? 0x0221 : 0x2080));
    uint16_t borderCol = (theme == 0) ? C_GOLD : (theme == 1 ? C_CYAN  : (theme == 2 ? C_GREEN : C_ORANGE));
    if (now < flashUntilMs && ((now / 120) % 2 == 0)) {
      bgCol = C_GOLD;
    }

    g->fillScreen(bgCol);
    bool goHome = hw.drawHeaderBar("PARTY BEAMER", C_NAVY, in);

    // Wi-Fi status pill
    int clients = WiFi.softAPgetStationNum();
    g->fillRoundRect(6, 30, LCD_W - 12, 34, 6, C_NIGHT_DEEP);
    g->drawRoundRect(6, 30, LCD_W - 12, 34, 6, C_ICE);
    g->setTextSize(1); g->setTextColor(C_CYAN);
    g->setCursor(12, 35);
    g->print("WiFi: XmasFunBox");
    g->setTextColor(C_GOLD);
    g->setCursor(12, 48);
    g->printf("192.168.4.1  (%d on)", clients);

    // Message Card
    g->fillRoundRect(6, 72, LCD_W - 12, 166, 10, C_NIGHT_DEEP);
    g->drawRoundRect(6, 72, LCD_W - 12, 166, 10, borderCol);
    g->drawRoundRect(7, 73, LCD_W - 14, 164, 9,  borderCol);

    // Theme icon + Headline
    drawThemeBadge(g, 86, 92, theme);
    hw.drawCenteredText(headline.c_str(), 108, 1, borderCol);
    g->drawFastHLine(16, 122, LCD_W - 32, C_GRAY_DARK);

    // Word-wrapped message body (up to 6 lines, ~23 chars/line)
    drawWrapped(g, message, 14, 130, 23, 6, C_WHITE);

    // Sender signature
    char fromBuf[32];
    snprintf(fromBuf, sizeof(fromBuf), "- %s", sender.c_str());
    hw.drawCenteredText(fromBuf, 222, 1, C_GOLD);

    // Bottom button: random funny preset
    g->fillRoundRect(16, 250, 140, 32, 7, C_RED_DARK);
    g->drawRoundRect(16, 250, 140, 32, 7, C_GOLD);
    hw.drawCenteredText("NEXT BUILT-IN ROAST", 262, 1, C_WHITE);

    char stat[32];
    snprintf(stat, sizeof(stat), "Beamed msgs: %lu", (unsigned long)msgCount);
    hw.drawCenteredText(stat, 294, 1, C_ICE);

    return goHome;
  }

private:
  void cycleBuiltInRoast(uint32_t now) {
    static const char *heads[] = {
      "SANTA ALERT!", "GIFT UPDATE", "ELF GOSSIP", "COOKIE TAX", "NORTH POLE"
    };
    static const char *msgs[] = {
      "Warning: Drinking eggnog increases dance confidence by 400%.",
      "Your gift was accidentally swapped for 12 pairs of beige socks.",
      "Rudolph says whoever ate the last cookie must confess now!",
      "All calories consumed on Dec 24-26 are legally invisible.",
      "Dear Santa: Define 'good' before checking my 2026 logs."
    };
    presetIdx = (presetIdx + 1) % 5;
    headline = heads[presetIdx];
    message  = msgs[presetIdx];
    sender   = "XmasFunBox";
    theme    = presetIdx % 4;
    flashUntilMs = now + 400;
  }

  void drawThemeBadge(Arduino_GFX *g, int16_t x, int16_t y, uint8_t t) {
    if (t == 0) {
      // Gold Star
      g->fillTriangle(x, y - 9, x - 7, y + 6, x + 7, y + 6, C_GOLD);
      g->fillTriangle(x, y + 9, x - 7, y - 4, x + 7, y - 4, C_GOLD);
    } else if (t == 1) {
      // Snowflake
      g->drawLine(x - 8, y, x + 8, y, C_CYAN);
      g->drawLine(x, y - 8, x, y + 8, C_CYAN);
      g->drawLine(x - 6, y - 6, x + 6, y + 6, C_WHITE);
      g->drawLine(x - 6, y + 6, x + 6, y - 6, C_WHITE);
    } else if (t == 2) {
      // Mini Tree
      g->fillTriangle(x, y - 9, x - 9, y + 7, x + 9, y + 7, C_GREEN);
      g->fillCircle(x, y - 9, 2, C_GOLD);
    } else {
      // Gift / Coal warning
      g->fillRoundRect(x - 8, y - 7, 16, 14, 3, C_ORANGE);
      g->fillRect(x - 1, y - 7, 3, 14, C_RED);
    }
  }

  void drawWrapped(Arduino_GFX *g, const String &txt, int16_t x, int16_t y, int maxCols, int maxLines, uint16_t col) {
    g->setTextSize(1);
    g->setTextColor(col);
    int len = txt.length();
    int pos = 0;
    int line = 0;
    while (pos < len && line < maxLines) {
      while (pos < len && txt[pos] == ' ') pos++;
      int take = min(maxCols, len - pos);
      if (pos + take < len) {
        int sp = txt.lastIndexOf(' ', pos + take);
        if (sp > pos) take = sp - pos;
      }
      g->setCursor(x, y + line * 13);
      g->print(txt.substring(pos, pos + take));
      pos += take;
      line++;
    }
  }

  void handleRoot() {
    String html = F(
      "<!doctype html><html><head><meta name=viewport content='width=device-width,initial-scale=1'>"
      "<title>XmasFunBox Beamer</title><style>"
      "body{font-family:system-ui,sans-serif;background:#0b132b;color:#fff;padding:18px;max-width:420px;margin:auto}"
      "h1{color:#ffd166;text-align:center}input,textarea,select,button{width:100%;box-sizing:border-box;"
      "margin:8px 0;padding:12px;border-radius:10px;border:1px solid #3a506b;font-size:16px}"
      "input,textarea,select{background:#1c2541;color:#fff}"
      "button{background:#d62828;color:#fff;font-weight:bold;border:none;cursor:pointer}"
      "</style></head><body><h1>XmasFunBox Beamer</h1>"
      "<form method=POST action=/beam>"
      "<input name=head maxlength=18 placeholder='Headline (e.g. HO HO ROAST!)' value='HO HO ROAST!'>"
      "<textarea name=msg rows=3 maxlength=120 placeholder='Type a funny Christmas message...' required></textarea>"
      "<input name=from maxlength=18 placeholder='From (optional)' value='Secret Elf'>"
      "<select name=theme><option value=0>Red & Gold Star</option><option value=1>Frost Snowflake</option>"
      "<option value=2>Elf Tree</option><option value=3>Coal Alert</option></select>"
      "<button type=submit>BEAM TO SCREEN!</button></form></body></html>"
    );
    server->send(200, "text/html", html);
  }

  void handleBeam() {
    if (server->hasArg("head") && server->arg("head").length() > 0) {
      headline = server->arg("head").substring(0, 18);
    }
    if (server->hasArg("msg") && server->arg("msg").length() > 0) {
      message = server->arg("msg").substring(0, 120);
      message.replace('\r', ' ');
      message.replace('\n', ' ');
    }
    sender = (server->hasArg("from") && server->arg("from").length() > 0)
               ? server->arg("from").substring(0, 18)
               : "Secret Elf";
    if (server->hasArg("theme")) {
      theme = (uint8_t)constrain(server->arg("theme").toInt(), 0, 3);
    }
    msgCount++;
    flashUntilMs = millis() + 900;
    server->sendHeader("Location", "/");
    server->send(303);
  }
};
