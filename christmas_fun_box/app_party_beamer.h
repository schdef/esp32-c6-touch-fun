#pragma once

#include <WiFi.h>
#include <WebServer.h>
#include <DNSServer.h>
#include "board_hw.h"

// ─── App 8: Party Beamer (WLAN-Spruchwand) ──────────────────────────────────
class AppPartyBeamer {
public:
  bool apRunning = false;
  WebServer *server = nullptr;
  DNSServer *dns    = nullptr;

  String headline = "FROHES FEST!";
  String message  = "WLAN 'XmasFunBox' öffnen & lustigen Spruch senden!";
  String sender   = "Nordpol-Zentrale";
  uint8_t theme   = 0;
  uint32_t msgCount = 0;
  uint32_t flashUntilMs = 0;
  uint8_t presetIdx = 0;

  void enter() {
    if (!apRunning) {
      WiFi.mode(WIFI_AP);
      WiFi.softAP("XmasFunBox");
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

    if (in.wasTap && in.ty > 246) {
      cycleBuiltInRoast(now);
    }

    uint16_t bgCol     = (theme == 0) ? 0x3801 : (theme == 1 ? C_NIGHT : (theme == 2 ? 0x0221 : 0x2080));
    uint16_t borderCol = (theme == 0) ? C_GOLD : (theme == 1 ? C_CYAN  : (theme == 2 ? C_GREEN : C_ORANGE));
    if (now < flashUntilMs && ((now / 120) % 2 == 0)) {
      bgCol = C_GOLD;
    }

    g->fillScreen(bgCol);
    bool goHome = hw.drawHeaderBar("PARTY BEAMER", C_NAVY, in);

    int clients = WiFi.softAPgetStationNum();
    g->fillRoundRect(6, 30, LCD_W - 12, 34, 6, C_NIGHT_DEEP);
    g->drawRoundRect(6, 30, LCD_W - 12, 34, 6, C_ICE);
    hw.drawText("WLAN: XmasFunBox", 12, 35, 1, C_CYAN);
    char ipBuf[32];
    snprintf(ipBuf, sizeof(ipBuf), "192.168.4.1  (%d an)", clients);
    hw.drawText(ipBuf, 12, 48, 1, C_GOLD);

    g->fillRoundRect(6, 72, LCD_W - 12, 166, 10, C_NIGHT_DEEP);
    g->drawRoundRect(6, 72, LCD_W - 12, 166, 10, borderCol);
    g->drawRoundRect(7, 73, LCD_W - 14, 164, 9,  borderCol);

    drawThemeBadge(g, 86, 92, theme);
    hw.drawCenteredText(headline.c_str(), 108, 1, borderCol);
    g->drawFastHLine(16, 122, LCD_W - 32, C_GRAY_DARK);

    drawWrappedCp437(g, message.c_str(), 14, 130, 23, 6, C_WHITE);

    char fromBuf[36];
    snprintf(fromBuf, sizeof(fromBuf), "- %s", sender.c_str());
    hw.drawCenteredText(fromBuf, 222, 1, C_GOLD);

    g->fillRoundRect(16, 250, 140, 32, 7, C_RED_DARK);
    g->drawRoundRect(16, 250, 140, 32, 7, C_GOLD);
    hw.drawCenteredText("NÄCHSTER SPRUCH", 262, 1, C_WHITE);

    char stat[36];
    snprintf(stat, sizeof(stat), "Gesendete Grüße: %lu", (unsigned long)msgCount);
    hw.drawCenteredText(stat, 294, 1, C_ICE);

    return goHome;
  }

private:
  void cycleBuiltInRoast(uint32_t now) {
    static const char *heads[] = {
      "NIKOLAUS-ALARM!", "GESCHENK-INFO", "WICHTEL-KLATSCH", "KEKS-STEUER", "NORDPOL-NEWS"
    };
    static const char *msgs[] = {
      "Achtung: Glühwein hebt das Tanz-Selbstbewusstsein um 400%.",
      "Dein Geschenk wurde leider in 12 Paar graue Socken getauscht.",
      "Rudolph fragt, wer den letzten Zimtstern gemopst hat!",
      "Kalorien vom 24. bis 26. Dez. sind gesetzlich unsichtbar.",
      "Lieber Nikolaus: Definiere 'artig' vor Prüfung meiner Logs."
    };
    presetIdx = (presetIdx + 1) % 5;
    headline = heads[presetIdx];
    message  = msgs[presetIdx];
    sender   = "WeihnachtsBox";
    theme    = presetIdx % 4;
    flashUntilMs = now + 400;
  }

  void drawThemeBadge(Arduino_GFX *g, int16_t x, int16_t y, uint8_t t) {
    if (t == 0) {
      g->fillTriangle(x, y - 9, x - 7, y + 6, x + 7, y + 6, C_GOLD);
      g->fillTriangle(x, y + 9, x - 7, y - 4, x + 7, y - 4, C_GOLD);
    } else if (t == 1) {
      g->drawLine(x - 8, y, x + 8, y, C_CYAN);
      g->drawLine(x, y - 8, x, y + 8, C_CYAN);
      g->drawLine(x - 6, y - 6, x + 6, y + 6, C_WHITE);
      g->drawLine(x - 6, y + 6, x + 6, y - 6, C_WHITE);
    } else if (t == 2) {
      g->fillTriangle(x, y - 9, x - 9, y + 7, x + 9, y + 7, C_GREEN);
      g->fillCircle(x, y - 9, 2, C_GOLD);
    } else {
      g->fillRoundRect(x - 8, y - 7, 16, 14, 3, C_ORANGE);
      g->fillRect(x - 1, y - 7, 3, 14, C_RED);
    }
  }

  // Konvertiert UTF-8 -> CP437 vor dem Zeilenumbruch, damit Umlaute 1 Spalte zählen
  void drawWrappedCp437(Arduino_GFX *g, const char *utf8, int16_t x, int16_t y, int maxCols, int maxLines, uint16_t col) {
    char cp[160];
    int len = (int)BoardHW::utf8ToCp437(utf8, cp, sizeof(cp));
    g->setTextSize(1);
    g->setTextColor(col);
    int pos = 0;
    int line = 0;
    while (pos < len && line < maxLines) {
      while (pos < len && cp[pos] == ' ') pos++;
      int take = min(maxCols, len - pos);
      if (pos + take < len) {
        int sp = -1;
        for (int k = pos + take; k > pos; k--) {
          if (cp[k] == ' ') { sp = k; break; }
        }
        if (sp > pos) take = sp - pos;
      }
      char lineBuf[32];
      int n = min(take, (int)sizeof(lineBuf) - 1);
      memcpy(lineBuf, cp + pos, n);
      lineBuf[n] = '\0';
      g->setCursor(x, y + line * 13);
      g->print(lineBuf);
      pos += take;
      line++;
    }
  }

  void handleRoot() {
    String html = F(
      "<!doctype html><html lang=de><head><meta charset=utf-8>"
      "<meta name=viewport content='width=device-width,initial-scale=1'>"
      "<title>WeihnachtsBox Beamer</title><style>"
      "body{font-family:system-ui,sans-serif;background:#0b132b;color:#fff;padding:18px;max-width:420px;margin:auto}"
      "h1{color:#ffd166;text-align:center}input,textarea,select,button{width:100%;box-sizing:border-box;"
      "margin:8px 0;padding:12px;border-radius:10px;border:1px solid #3a506b;font-size:16px}"
      "input,textarea,select{background:#1c2541;color:#fff}"
      "button{background:#d62828;color:#fff;font-weight:bold;border:none;cursor:pointer}"
      "</style></head><body><h1>WeihnachtsBox Beamer</h1>"
      "<form method=POST action=/beam>"
      "<input name=head maxlength=18 placeholder='Überschrift (z.B. HO HO ROAST!)' value='HO HO ROAST!'>"
      "<textarea name=msg rows=3 maxlength=120 placeholder='Lustige Weihnachtsnachricht eingeben...' required></textarea>"
      "<input name=from maxlength=18 placeholder='Von (optional)' value='Geheimer Wichtel'>"
      "<select name=theme><option value=0>Rot & Gold Stern</option><option value=1>Eiskristall</option>"
      "<option value=2>Wichtel-Tanne</option><option value=3>Kohle-Alarm</option></select>"
      "<button type=submit>AUFS DISPLAY SENDEN!</button></form></body></html>"
    );
    server->send(200, "text/html; charset=utf-8", html);
  }

  void handleBeam() {
    if (server->hasArg("head") && server->arg("head").length() > 0) {
      headline = server->arg("head").substring(0, 22);
    }
    if (server->hasArg("msg") && server->arg("msg").length() > 0) {
      message = server->arg("msg").substring(0, 140);
      message.replace('\r', ' ');
      message.replace('\n', ' ');
    }
    sender = (server->hasArg("from") && server->arg("from").length() > 0)
               ? server->arg("from").substring(0, 22)
               : "Geheimer Wichtel";
    if (server->hasArg("theme")) {
      theme = (uint8_t)constrain(server->arg("theme").toInt(), 0, 3);
    }
    msgCount++;
    flashUntilMs = millis() + 900;
    server->sendHeader("Location", "/");
    server->send(303);
  }
};
