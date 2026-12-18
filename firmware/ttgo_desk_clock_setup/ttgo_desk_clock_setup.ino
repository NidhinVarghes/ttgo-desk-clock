/*
  TTGO T-Display desk clock with "very important only" notifications
  ------------------------------------------------------------------
  Board  : ESP32 Dev Module (LilyGO TTGO T-Display v1.1, 135x240 ST7789)
  Core   : esp32 by Espressif 2.0.17
  Library: TFT_eSPI with User_Setups/Setup25_TTGO_T_Display.h selected

  What it does
    - one firmware for every clock: login, ntfy topic and start-screen word are entered on the
      clock's own setup page (it opens its own WiFi "Clock-XXXX"; details on the screen)
    - joins eduroam (WPA2-Enterprise, PEAP) or a normal WiFi and gets the time by NTP
    - shows a clock (Europe/Berlin, summer time handled)
    - polls a private ntfy.sh topic; only messages with priority >= MIN_PRIORITY
      take over the screen
    - right button (GPIO35): dismiss the notification
    - left button  (GPIO0) : show the last notification again
    - a notification also clears by itself after ALERT_SHOW_MS (the crown
      enclosure covers both buttons)

  Send a test from any PC or phone:
    curl -H "Title: Test" -H "Priority: urgent" -d "Hello desk" https://ntfy.sh/<your topic>
*/

#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <FS.h>         // before TFT_eSPI: it hides the global FS name that WebServer needs
#include <Preferences.h>
#include <WebServer.h>
#include <DNSServer.h>
#include <TFT_eSPI.h>
#include "themes.h"   // colours and pictures of the display themes
#include <time.h>


// No secrets.h any more: the same firmware goes on every clock. Login, ntfy topic and the
// name on the start screen are typed into the clock's own setup page and kept in its memory.
// The setup page opens by itself (1) on a new clock, (2) when the network rejects the login,
// e.g. after a password change, (3) when the left button is pressed during the start screen.

// Optional: root certificate of the university's eduroam server (PEM). With it the clock gives
// the login only to the real eduroam. Paste it between the markers and remove the comment slashes.
// #define EDUROAM_CA_PEM R"PEM(
// -----BEGIN CERTIFICATE-----
// -----END CERTIFICATE-----
// )PEM"

#define DEFAULT_SPLASH        "CLOCK"
#define DEFAULT_THEME         "crown"    // id of a theme in themes.h, used until one is chosen on the setup page
#define AUTH_FAILS_FOR_SETUP  6          // rejected logins before the setup page opens ...
#define OFFLINE_FOR_SETUP_MS  120000UL   // ... and only after this long without a connection
#define PORTAL_TIMEOUT_MS     300000UL   // unused setup page closes and the clock tries the stored login again

#define MIN_PRIORITY   4        // ntfy: 1 min, 2 low, 3 default, 4 high, 5 urgent
#define POLL_MS        15000UL  // how often to ask ntfy for new messages
#define ALERT_SHOW_MS  300000UL // a notification goes back to the clock after this time (0 = stay until a button)
#define WIFI_RETRY_MS  30000UL

const char *TZ_BERLIN = "CET-1CEST,M3.5.0,M10.5.0/3";

const int BTN_LEFT  = 0;
const int BTN_RIGHT = 35;

TFT_eSPI tft = TFT_eSPI();

String lastId = "";
String curTitle = "";
String curMsg = "";
bool alertActive = false;
unsigned long alertSince = 0;
bool haveAlert = false;
bool hadTime = false;
bool lastWifiOk = false;
bool blinkOn = false;
int lastMinute = -1;
unsigned long lastPoll = 0;
unsigned long lastBlink = 0;
unsigned long lastTick = 0;
unsigned long lastWifiTry = 0;
unsigned long lastOnline = 0;
volatile int authFails = 0;

struct Config { bool eduroam; String ssid, ident, user, pass, topic, splash, theme; } cfg;
int themeIdx = 0;                 // index into THEMES (themes.h)
Preferences prefs;

void loadConfig() {
  prefs.begin("clock", false);
  cfg.eduroam = prefs.getBool("edu", true);
  cfg.ssid    = prefs.isKey("ssid")   ? prefs.getString("ssid")   : String("");
  cfg.ident   = prefs.isKey("ident")  ? prefs.getString("ident")  : String("");
  cfg.user    = prefs.isKey("user")   ? prefs.getString("user")   : String("");
  cfg.pass    = prefs.isKey("pass")   ? prefs.getString("pass")   : String("");
  cfg.topic   = prefs.isKey("topic")  ? prefs.getString("topic")  : String("");
  cfg.splash  = prefs.isKey("splash") ? prefs.getString("splash") : String(DEFAULT_SPLASH);
  cfg.theme   = prefs.isKey("theme")  ? prefs.getString("theme")  : String(DEFAULT_THEME);
  themeIdx = themeIndex(cfg.theme.c_str());
  prefs.end();
}

void saveConfig(bool edu, const String &user, const String &ssid, const String &pass,
                const String &topic, const String &splash, const String &theme) {
  prefs.begin("clock", false);
  prefs.putBool("edu", edu);
  prefs.putString("user", user);
  prefs.putString("ssid", ssid);
  if (pass.length()) prefs.putString("pass", pass);      // empty = keep the stored password
  prefs.putString("topic", topic);
  prefs.putString("splash", splash.length() ? splash : String(DEFAULT_SPLASH));
  if (theme.length()) prefs.putString("theme", THEMES[themeIndex(theme.c_str())].id);   // empty = keep the stored theme
  prefs.end();
}

bool configComplete() {
  return cfg.eduroam ? (cfg.user.length() > 0 && cfg.pass.length() > 0) : (cfg.ssid.length() > 0);
}

// ---------- small helpers ----------

// Display fonts are ASCII only: map German umlauts, replace the rest with '?'.
String toAscii(const String &in) {
  String out;
  for (int i = 0; i < (int)in.length(); i++) {
    uint8_t c = (uint8_t)in[i];
    if (c < 0x80) { out += (char)c; continue; }
    if (c == 0xC3 && i + 1 < (int)in.length()) {
      uint8_t d = (uint8_t)in[++i];
      switch (d) {
        case 0xA4: out += "ae"; break;
        case 0xB6: out += "oe"; break;
        case 0xBC: out += "ue"; break;
        case 0x84: out += "Ae"; break;
        case 0x96: out += "Oe"; break;
        case 0x9C: out += "Ue"; break;
        case 0x9F: out += "ss"; break;
        default:   out += '?';  break;
      }
      continue;
    }
    if (c >= 0xC0) out += '?';   // start of another multi-byte character
    // continuation bytes (0x80..0xBF) are dropped
  }
  return out;
}

// Minimal JSON string field reader: returns the value of "key":"...".
String jsonStr(const String &s, const char *key) {
  String pat = String("\"") + key + "\":\"";
  int i = s.indexOf(pat);
  if (i < 0) return "";
  i += pat.length();
  String out;
  while (i < (int)s.length()) {
    char c = s[i++];
    if (c == '"') break;
    if (c == '\\' && i < (int)s.length()) {
      char e = s[i++];
      if (e == 'n' || e == 't' || e == 'r') out += ' ';
      else if (e == 'u') { i += 4; out += '?'; }
      else out += e;
      continue;
    }
    out += c;
  }
  return out;
}

int jsonInt(const String &s, const char *key, int fallback) {
  String pat = String("\"") + key + "\":";
  int i = s.indexOf(pat);
  if (i < 0) return fallback;
  return s.substring(i + pat.length()).toInt();
}

void drawWrapped(const String &text, int x, int y, int maxW, int font, int lineH, int maxLines) {
  String line = "";
  String word = "";
  int lines = 0;
  int n = (int)text.length();
  for (int i = 0; i <= n && lines < maxLines; i++) {
    char c = (i < n) ? text[i] : ' ';
    if (c != ' ') { word += c; continue; }
    if (word.length() == 0) continue;
    String test = line.length() ? line + " " + word : word;
    if (line.length() && tft.textWidth(test, font) > maxW) {
      tft.drawString(line, x, y + lines * lineH, font);
      lines++;
      line = word;
    } else {
      line = test;
    }
    word = "";
  }
  if (line.length() && lines < maxLines) {
    tft.drawString(line, x, y + lines * lineH, font);
  }
}

// ---------- WiFi ----------

void connectWiFi() {
  WiFi.disconnect(true);
  WiFi.mode(WIFI_STA);
  if (cfg.eduroam) {
    const char *outer = cfg.ident.length() ? cfg.ident.c_str() : cfg.user.c_str();
#ifdef EDUROAM_CA_PEM
    WiFi.begin("eduroam", WPA2_AUTH_PEAP, outer, cfg.user.c_str(), cfg.pass.c_str(), EDUROAM_CA_PEM);
#else
    WiFi.begin("eduroam", WPA2_AUTH_PEAP, outer, cfg.user.c_str(), cfg.pass.c_str());
#endif
  } else {
    WiFi.begin(cfg.ssid.c_str(), cfg.pass.c_str());
  }
}

// Counts logins the network rejected. "Network not found" is not counted: the clock is just out of range.
void onWiFiEvent(WiFiEvent_t event, WiFiEventInfo_t info) {
  if (event == ARDUINO_EVENT_WIFI_STA_GOT_IP) {
    authFails = 0;
  } else if (event == ARDUINO_EVENT_WIFI_STA_DISCONNECTED) {
    uint8_t r = info.wifi_sta_disconnected.reason;
    if (r == WIFI_REASON_AUTH_FAIL || r == WIFI_REASON_802_1X_AUTH_FAILED || r == WIFI_REASON_AUTH_EXPIRE ||
        r == WIFI_REASON_HANDSHAKE_TIMEOUT || r == WIFI_REASON_4WAY_HANDSHAKE_TIMEOUT) authFails++;
  }
}

// ---------- login over USB (sent by the install script) ----------
// Line format: CFG1 <mode>|<user>|<ssid>|<pass>|<topic>|<splash>\n  (mode "edu" or "wifi", the rest hex-encoded UTF-8)

String serialLine;

int hexVal(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  return -1;
}

bool unhex(const String &h, String &out) {
  out = "";
  if (h.length() % 2) return false;
  for (int i = 0; i < (int)h.length(); i += 2) {
    int a = hexVal(h[i]), b = hexVal(h[i + 1]);
    if (a < 0 || b < 0) return false;
    out += (char)(a * 16 + b);
  }
  return true;
}

void checkSerialConfig() {
  while (Serial.available()) {
    char c = (char)Serial.read();
    if (c == '\r') continue;
    if (c != '\n') { if (serialLine.length() < 1500) serialLine += c; continue; }
    String line = serialLine;
    serialLine = "";
    if (!line.startsWith("CFG1 ")) continue;
    String f[7];
    int n = 0, start = 5;
    for (int i = 5; i <= (int)line.length() && n < 7; i++) {
      if (i == (int)line.length() || line[i] == '|') { f[n++] = line.substring(start, i); start = i + 1; }
    }
    String user, ssid, pass, topic, splash, theme;
    if (n < 6 || (n == 7 && !unhex(f[6], theme)) || theme.length() > 16 || !unhex(f[1], user) || !unhex(f[2], ssid) || !unhex(f[3], pass) || !unhex(f[4], topic) || !unhex(f[5], splash)) {
      Serial.println("CFG-ERR format"); continue;
    }
    bool edu = f[0] != "wifi";
    if (edu ? (user.length() == 0 || pass.length() == 0) : ssid.length() == 0) { Serial.println("CFG-ERR empty"); continue; }
    if (user.length() > 100 || ssid.length() > 32 || pass.length() > 100 || topic.length() > 64 || splash.length() > 10) {
      Serial.println("CFG-ERR length"); continue;
    }
    splash.toUpperCase();
    saveConfig(edu, user, ssid, pass, topic, splash, theme);
    Serial.println("CFG-OK");
    Serial.flush();
    delay(300);
    ESP.restart();
  }
}

// ---------- setup page ----------

String htmlEsc(const String &s) {
  String o;
  for (int i = 0; i < (int)s.length(); i++) {
    char c = s[i];
    if (c == '&') o += "&amp;"; else if (c == '<') o += "&lt;"; else if (c == '>') o += "&gt;";
    else if (c == '"') o += "&quot;"; else o += c;
  }
  return o;
}

String portalPage(const char *why) {
  String p = F("<!doctype html><html><head><meta charset=utf-8><meta name=viewport content='width=device-width,initial-scale=1'>"
               "<title>Clock setup</title><style>body{font-family:sans-serif;max-width:26em;margin:1em auto;padding:0 1em;background:#111;color:#eee}"
               "input[type=text],input[type=password],select{width:100%;padding:.6em;margin:.2em 0 .9em;box-sizing:border-box;font-size:1em}"
               "button{width:100%;padding:.8em;font-size:1.1em;background:#fc0;border:0;border-radius:.3em}"
               "small{color:#aaa}h2{color:#fc0}fieldset{border:1px solid #444;margin:0 0 1em}</style></head><body><h2>Clock setup</h2><p>");
  p += htmlEsc(why);
  p += F("</p><form method=post action=/save><fieldset><legend>Network</legend>"
         "<label><input type=radio name=mode value=edu");
  if (cfg.eduroam) p += F(" checked");
  p += F("> eduroam</label> &nbsp; <label><input type=radio name=mode value=wifi");
  if (!cfg.eduroam) p += F(" checked");
  p += F("> other WiFi / hotspot</label><br><br>"
         "eduroam login (e.g. name@uos.de)<input type=text name=user autocapitalize=none autocorrect=off value=\"");
  p += htmlEsc(cfg.user);
  p += F("\">Name of the other WiFi <small>(only for 'other WiFi')</small><input type=text name=ssid autocapitalize=none value=\"");
  p += htmlEsc(cfg.ssid);
  p += F("\">Password <small>(empty = keep the stored one)</small><input type=password name=pass>"
         "</fieldset><fieldset><legend>Clock</legend>Notification topic (ntfy.sh)<input type=text name=topic autocapitalize=none value=\"");
  p += htmlEsc(cfg.topic);
  p += F("\">Word on the start screen<input type=text name=splash maxlength=10 value=\"");
  p += htmlEsc(cfg.splash);
  p += F("\">Look of the display<select name=theme>");
  for (int i = 0; i < THEME_COUNT; i++) {
    p += F("<option value=\""); p += THEMES[i].id; p += (i == themeIdx) ? F("\" selected>") : F("\">");
    p += THEMES[i].label; p += F("</option>");
  }
  p += F("</select></fieldset><button>Save and restart</button></form>"
         "<p><small>The password is stored in the clock and can be read out by someone who has the clock.</small></p></body></html>");
  return p;
}

// Opens the clock's own WiFi with a setup page. Never returns: the clock restarts afterwards.
void runPortal(const char *why) {
  WiFi.disconnect(true);
  delay(100);
  WiFi.mode(WIFI_AP);
  char apName[16], apPass[9];
  snprintf(apName, sizeof(apName), "Clock-%04X", (unsigned)(ESP.getEfuseMac() >> 32) & 0xFFFF);
  snprintf(apPass, sizeof(apPass), "%08lu", (unsigned long)(esp_random() % 100000000UL));   // new for every setup
  WiFi.softAP(apName, apPass);
  delay(200);
  IPAddress ip = WiFi.softAPIP();

  DNSServer dns;
  dns.start(53, "*", ip);          // every name leads to the clock, so the phone shows the page by itself
  WebServer web(80);
  bool saved = false;

  web.on("/", HTTP_GET, [&]() { web.send(200, "text/html", portalPage(why)); });
  web.on("/save", HTTP_POST, [&]() {
    bool edu = web.arg("mode") != "wifi";
    String user = web.arg("user"), ssid = web.arg("ssid"), pass = web.arg("pass"), topic = web.arg("topic"), splash = web.arg("splash"), theme = web.arg("theme");
    user.trim(); ssid.trim(); topic.trim(); splash.trim(); splash.toUpperCase();
    if (user.length() > 100 || ssid.length() > 32 || pass.length() > 100 || topic.length() > 64 || splash.length() > 10) {
      web.send(400, "text/plain", "An entry is too long."); return;
    }
    saveConfig(edu, user, ssid, pass, topic, splash, theme);
    web.send(200, "text/html", F("<meta charset=utf-8><meta name=viewport content='width=device-width'><body style='font-family:sans-serif;background:#111;color:#eee'><h2>Saved</h2>The clock restarts and connects now. If the login is wrong, this setup comes back after a few minutes."));
    saved = true;
  });
  web.onNotFound([&]() {            // captive-portal checks of phones and laptops
    web.sendHeader("Location", String("http://") + ip.toString() + "/", true);
    web.send(302, "text/plain", "");
  });
  web.begin();

  tft.fillScreen(TFT_BLACK);
  tft.setTextPadding(0);
  tft.setTextDatum(TL_DATUM);
  tft.setTextColor(TFT_YELLOW, TFT_BLACK);
  tft.drawString("SETUP", 6, 2, 4);
  tft.setTextColor(TFT_DARKGREY, TFT_BLACK);
  tft.drawString(why, 100, 8, 2);
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.drawString("1. On your phone join the WiFi", 6, 32, 2);
  tft.setTextColor(TFT_YELLOW, TFT_BLACK);
  tft.drawString(String(apName) + "   pw " + apPass, 6, 50, 4);
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.drawString("2. The setup page opens by itself.", 6, 82, 2);
  tft.drawString("   If not: browser -> " + ip.toString(), 6, 100, 2);

  unsigned long t0 = millis(), savedAt = 0;
  while (true) {
    dns.processNextRequest();
    web.handleClient();
    checkSerialConfig();
    if (saved && !savedAt) savedAt = millis();
    if (savedAt && millis() - savedAt > 1500) ESP.restart();
    if (WiFi.softAPgetStationNum() > 0) t0 = millis();
    if (configComplete() && millis() - t0 > PORTAL_TIMEOUT_MS) ESP.restart();
    delay(5);
  }
}

// ---------- crown ----------

#define GOLD_HI    0xFEA0   // 255, 215, 0
#define GOLD_LO    0xCBE0   // 200, 125, 0
#define GOLD_SHINE 0xFFB6   // 255, 244, 180

// Gold crown with five ball-tipped points. cx = centre, top = upper edge, w x h = size in pixels.
// Drawn into a sprite first, so the smooth edges blend correctly where lines cross.
void drawCrown(int cx, int top, int w, int h) {
  TFT_eSprite s = TFT_eSprite(&tft);
  int sw = w + 12, sh = h + 2;
  if (!s.createSprite(sw, sh)) return;
  s.fillSprite(TFT_BLACK);

  float ox = sw / 2.0f, oy = 1.0f;
  float r  = max(1.6f, w * 0.038f);       // ball radius
  float lw = max(1.6f, w * 0.024f);       // line width
  float hb = h * 0.24f;                   // band height
  float yb = oy + h - hb;                 // upper edge of the band
  float tx[5], ty[5], bx[5];
  for (int i = 0; i < 5; i++) {
    int k = i - 2;
    tx[i] = ox + w * 0.25f * k;
    ty[i] = oy + r + abs(k) * h * 0.035f;
    bx[i] = ox + w * 0.20f * k;
  }

  for (int i = 0; i < 4; i++) {           // swags between the points
    float x1 = (bx[i] + bx[i + 1]) / 2, y1 = yb + h * 0.12f;
    float px = tx[i], py = ty[i];
    for (int n = 1; n <= 10; n++) {
      float u = n / 10.0f, a = (1 - u) * (1 - u), b = 2 * u * (1 - u), c = u * u;
      float qx = a * tx[i] + b * x1 + c * tx[i + 1];
      float qy = a * ty[i] + b * y1 + c * ty[i + 1];
      s.drawWideLine(px, py, qx, qy, lw, GOLD_LO);
      px = qx; py = qy;
    }
  }
  for (int i = 0; i < 5; i++) s.drawWideLine(tx[i], ty[i], bx[i], yb, lw, GOLD_HI);   // stems

  int x0 = round(ox - w * 0.42f), bw = round(w * 0.84f);                               // band
  int by = round(yb), bh = round(oy + h) - by, bar = max(1, (int)round(hb * 0.24f));
  s.fillRect(x0, by, bw, bh, GOLD_LO);
  s.fillRect(x0, by, bw, bar, GOLD_HI);
  s.fillRect(x0, by + bh - bar, bw, bar, GOLD_HI);
  if (hb >= 9) {                                                                        // jewels
    for (int i = 0; i < 9; i++) {
      int jx = round(x0 + (i + 0.5f) * bw / 9.0f), jy = by + bh / 2;
      s.fillSmoothCircle(jx, jy, 2, GOLD_SHINE, GOLD_LO);
      s.drawPixel(jx, jy, TFT_BLACK);
    }
  }
  for (int i = 0; i < 5; i++) {                                                         // balls
    int x = round(tx[i]), y = round(ty[i]), rr = round(r);
    s.fillSmoothCircle(x, y, rr, GOLD_HI);
    if (rr >= 3) s.fillCircle(x - 1, y - 1, 1, GOLD_SHINE);
  }

  s.pushSprite(cx - sw / 2, top - 1);
  s.deleteSprite();
}

// Start screen: crown, the stored start-screen word in spaced serif letters, one status line.
void drawSplash(const char *status) {
  const Theme &th = THEMES[themeIdx];
  if (themeIdx != 0) {                       // themed: picture, the word in the middle, status below
    tft.fillScreen(th.bg);
    themeArt(tft, themeIdx);
    tft.setTextPadding(0);
    tft.setTextDatum(MC_DATUM);
    tft.setTextColor(th.time, th.bg);
    tft.drawString(cfg.splash, 120, 56, 4);
    tft.setTextColor(th.dim, th.bg);
    tft.drawString(status, 120, 124, 2);
    return;
  }
  tft.fillScreen(TFT_BLACK);
  drawCrown(120, 10, 104, 50);

  const char *txt = cfg.splash.c_str();
  const int gap = 5;
  char c[2] = {0, 0};
  tft.setTextPadding(0);
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
#ifdef LOAD_GFXFF
  tft.setFreeFont(&FreeSerif18pt7b);
#else
  tft.setTextFont(4);
#endif
  int n = strlen(txt), total = (n - 1) * gap;
  for (int i = 0; i < n; i++) { c[0] = txt[i]; total += tft.textWidth(c); }
  int x = 120 - total / 2;
  tft.setTextDatum(ML_DATUM);
  for (int i = 0; i < n; i++) {
    c[0] = txt[i];
    tft.drawString(c, x, 93);
    x += tft.textWidth(c) + gap;
  }

  tft.setTextFont(2);
  tft.setTextDatum(MC_DATUM);
  tft.setTextColor(TFT_DARKGREY, TFT_BLACK);
  tft.drawString(status, 120, 124, 2);
}

// ---------- screens ----------

void drawClock(bool full) {
  struct tm t;
  bool ok = getLocalTime(&t, 10);
  const Theme &th = THEMES[themeIdx];
  if (full || (ok && !hadTime)) {
    tft.fillScreen(th.bg);
    if (themeIdx == 0) drawCrown(120, 4, 44, 21); else themeArt(tft, themeIdx);
  }
  hadTime = ok;

  tft.setTextDatum(MC_DATUM);
  if (!ok) {
    tft.setTextColor(th.time, th.bg);
    tft.setTextPadding(140);                 // the text fields stay clear of the theme picture at the sides
    tft.drawString("waiting...", 120, 54, 4);
  } else {
    char hm[8];
    strftime(hm, sizeof(hm), "%H:%M", &t);
    tft.setTextColor(th.time, th.bg);
    tft.setTextPadding(tft.textWidth("88:88", 7));
    tft.drawString(hm, 120, 54, 7);

    char d[24];
    strftime(d, sizeof(d), "%a %d %b %Y", &t);
    tft.setTextColor(th.date, th.bg);
    tft.setTextPadding(240);
    tft.drawString(d, 120, 97, 4);
    lastMinute = t.tm_min;
  }

  bool wifiOk = (WiFi.status() == WL_CONNECTED);
  tft.setTextPadding(240);
  tft.setTextColor(wifiOk ? th.dim : (uint16_t)TFT_RED, th.bg);
  tft.drawString(wifiOk ? "online" : "NO WIFI", 120, 124, 2);
  lastWifiOk = wifiOk;
  tft.setTextPadding(0);
}

void drawAlert() {
  const Theme &th = THEMES[themeIdx];
  tft.fillScreen(th.bg);
  tft.setTextPadding(0);
  tft.setTextDatum(TL_DATUM);

  String t = curTitle.length() ? curTitle : String("Notification");
  while (t.length() > 1 && tft.textWidth(t, 4) > 224) t.remove(t.length() - 1);
  tft.setTextColor(th.title, th.bg);
  tft.drawString(t, 8, 8, 4);

  tft.setTextColor(th.time, th.bg);
  drawWrapped(curMsg, 8, 40, 224, 2, 18, 4);

  tft.setTextColor(th.dim, th.bg);
  tft.drawString("clears by itself", 8, 114, 2);
}

void blinkBorder() {
  blinkOn = !blinkOn;
  uint16_t col = blinkOn ? TFT_RED : TFT_YELLOW;
  tft.drawRect(0, 0, 240, 135, col);
  tft.drawRect(1, 1, 238, 133, col);
  tft.drawRect(2, 2, 236, 131, col);
}

// ---------- ntfy ----------

void pollNtfy() {
  if (WiFi.status() != WL_CONNECTED || !cfg.topic.length()) return;

  WiFiClientSecure client;
  client.setInsecure();          // no certificate check: see the notes from Claude
  HTTPClient http;
  http.setTimeout(8000);

  String since = lastId.length() ? lastId : String("2m");
  String url = String("https://ntfy.sh/") + cfg.topic + "/json?poll=1&since=" + since;
  if (!http.begin(client, url)) return;

  int code = http.GET();
  if (code == 200) {
    String body = http.getString();
    int start = 0;
    int len = (int)body.length();
    bool gotNew = false;
    while (start < len) {
      int nl = body.indexOf('\n', start);
      if (nl < 0) nl = len;
      String line = body.substring(start, nl);
      start = nl + 1;
      if (line.indexOf("\"event\":\"message\"") < 0) continue;

      String id = jsonStr(line, "id");
      if (id.length()) lastId = id;
      if (jsonInt(line, "priority", 3) < MIN_PRIORITY) continue;

      curTitle = toAscii(jsonStr(line, "title"));
      curMsg   = toAscii(jsonStr(line, "message"));
      gotNew = true;
    }
    if (gotNew) {
      haveAlert = true;
      alertActive = true;
      alertSince = millis();
      drawAlert();
    }
  } else {
    Serial.printf("ntfy poll failed, HTTP code %d\n", code);
  }
  http.end();
}

// ---------- Arduino ----------

void setup() {
  Serial.setRxBufferSize(1024);
  Serial.begin(115200);
  Serial.println("desk-clock fw 3 (send CFG1 line to store a login)");
  pinMode(BTN_LEFT, INPUT_PULLUP);
  pinMode(BTN_RIGHT, INPUT);      // GPIO35 has an external pull-up on the board

  tft.init();
  tft.setRotation(1);             // landscape, 240 x 135
  tft.fillScreen(TFT_BLACK);
  loadConfig();
  if (!configComplete()) runPortal("new clock");
  drawSplash(cfg.eduroam ? "connecting to eduroam..." : "connecting to WiFi...");

  WiFi.onEvent(onWiFiEvent);
  connectWiFi();
  lastWifiTry = millis();
  configTzTime(TZ_BERLIN, "de.pool.ntp.org", "time.google.com", "ptbtime1.ptb.de");

  for (int i = 0; i < 150; i++) {  // start screen for 3 s; left button in this time opens the setup page
    if (digitalRead(BTN_LEFT) == LOW) runPortal("button");
    checkSerialConfig();
    delay(20);
  }
  lastOnline = millis();
  drawClock(true);
}

void loop() {
  unsigned long now = millis();
  checkSerialConfig();

  if (WiFi.status() == WL_CONNECTED) lastOnline = now;
  if (authFails >= AUTH_FAILS_FOR_SETUP && now - lastOnline > OFFLINE_FOR_SETUP_MS) runPortal("login rejected");

  if (WiFi.status() != WL_CONNECTED && now - lastWifiTry > WIFI_RETRY_MS) {
    lastWifiTry = now;
    connectWiFi();
  }

  if (alertActive && digitalRead(BTN_RIGHT) == LOW) {
    alertActive = false;
    drawClock(true);
    delay(250);
  } else if (!alertActive && haveAlert && digitalRead(BTN_LEFT) == LOW) {
    alertActive = true;
    alertSince = millis();
    drawAlert();
    delay(250);
  }

  // the enclosure covers the buttons, so a notification clears by itself
  if (alertActive && ALERT_SHOW_MS > 0 && millis() - alertSince > ALERT_SHOW_MS) {
    alertActive = false;
    drawClock(true);
  }

  if (now - lastPoll > POLL_MS) {
    lastPoll = now;
    pollNtfy();
  }

  if (alertActive) {
    if (now - lastBlink > 500) {
      lastBlink = now;
      blinkBorder();
    }
  } else if (now - lastTick > 1000) {
    lastTick = now;
    struct tm t;
    bool ok = getLocalTime(&t, 10);
    bool wifiOk = (WiFi.status() == WL_CONNECTED);
    if (ok != hadTime || wifiOk != lastWifiOk || (ok && t.tm_min != lastMinute)) {
      drawClock(false);
    }
  }

  delay(20);
}
