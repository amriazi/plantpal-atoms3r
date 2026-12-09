#include <M5Unified.h>
#include "state.h"
#include "ui.h"
#include "remote.h"

static M5Canvas cv(&M5.Display);

enum Screen { SCR_FACE, SCR_DETAILS, SCR_GRAPH, SCR_NET, SCR_SETUP };
static const Screen NORMAL_SCREENS[] = {SCR_FACE, SCR_DETAILS, SCR_GRAPH, SCR_NET};
static const Screen SETUP_SCREENS[]  = {SCR_SETUP, SCR_FACE};

static int screenIdx = 0;
static int demoSetup = 0;
static int demoPct = -1;    // screenshots: display-only moisture   // screenshots: pretend WiFi setup step
static uint32_t lastActivity = 0, lastFrame = 0, toastUntil = 0, holdMs = 0;
static String toastText;
static bool asleep = false;

static constexpr uint16_t C(uint8_t r, uint8_t g, uint8_t b) {
  return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3);
}
static const uint16_t cBG      = C(12, 16, 26);
static const uint16_t cGREEN   = C(61, 220, 151);
static const uint16_t cLEAF    = C(47, 191, 113);
static const uint16_t cYELLOW  = C(255, 214, 80);
static const uint16_t cDARK    = C(40, 40, 40);
static const uint16_t cBLUE    = C(79, 179, 255);
static const uint16_t cORANGE  = C(255, 179, 71);
static const uint16_t cRED     = C(255, 95, 109);
static const uint16_t cMUTED   = C(138, 155, 176);
static const uint16_t cPOT     = C(194, 96, 58);
static const uint16_t cPOTRIM  = C(217, 119, 79);

static Screen curScreen() {
  if (demoSetup) return SCR_SETUP;
  if (net.portal && net.mode != NET_ONLINE) return SETUP_SCREENS[screenIdx % 2];
  return NORMAL_SCREENS[screenIdx % 4];
}

void uiNextScreen()  { screenIdx++; }
void uiSetScreen(int i) { screenIdx = i; uiWake(); }
void uiDemoPct(int p) { demoPct = p; uiWake(); }
void uiDemoSetup(int step) { demoSetup = step; uiWake(); }
void uiScreenshot() {
  Serial.println("SHOT 128 128");
  char line[128 * 4 + 1];
  for (int y = 0; y < 128; y++) {
    for (int x = 0; x < 128; x++) snprintf(line + x * 4, 5, "%04X", (unsigned)cv.readPixel(x, y));
    Serial.println(line);
  }
  Serial.println("SHOT END");
}
void uiShowNetwork() { screenIdx = 3; uiWake(); }
void uiSetHold(uint32_t ms) { holdMs = ms; }
void uiToast(const char* t, uint32_t ms) { toastText = t; toastUntil = millis() + ms; }
bool uiIsAsleep() { return asleep; }
void uiApplyBrightness() { if (!asleep) M5.Display.setBrightness(settings.brightness); }

void uiWake() {
  lastActivity = millis();
  if (asleep) { asleep = false; M5.Display.setBrightness(settings.brightness); }
}

void uiBegin() {
  M5.Display.setRotation(0);
  cv.setColorDepth(16);
  cv.createSprite(128, 128);
  cv.setTextDatum(middle_center);
}

static uint16_t moodColor(Mood m) {
  switch (m) {
    case MOOD_THIRSTY: return cORANGE;
    case MOOD_WORRIED: return cRED;
    case MOOD_SOAKED:
    case MOOD_WATERING: return cBLUE;
    default: return cGREEN;
  }
}

// arc helper that handles angles past 360
static void ring(int x, int y, int r0, int r1, float a0, float a1, uint16_t col) {
  if (a1 <= a0) return;
  if (a1 > 360) {
    if (a0 < 360) cv.fillArc(x, y, r0, r1, a0, 360, col);
    cv.fillArc(x, y, r0, r1, a0 < 360 ? 0 : a0 - 360, a1 - 360, col);
  } else {
    cv.fillArc(x, y, r0, r1, a0, a1, col);
  }
}

static void drawDrop(int x, int y, int s, uint16_t col) {
  cv.fillTriangle(x, y - s * 2, x - s, y, x + s, y, col);
  cv.fillCircle(x, y, s, col);
}

static void wifiIcon(int x, int y, uint16_t col) {
  cv.fillCircle(x, y, 1, col);
  cv.drawArc(x, y, 5, 4, 225, 315, col);
  cv.drawArc(x, y, 9, 8, 225, 315, col);
}

// ---------------- screens ----------------
static void drawFace(uint32_t t) {
  Mood m = currentMood();
  uint16_t bg;
  switch (m) {
    case MOOD_HAPPY:    bg = C(18, 36, 60); break;
    case MOOD_THIRSTY:  bg = C(52, 30, 16); break;
    case MOOD_WORRIED:  bg = C(56, 18, 24); break;
    case MOOD_WATERING:
    case MOOD_SOAKED:   bg = C(12, 32, 64); break;
    default:            bg = C(20, 30, 44); break;
  }
  cv.fillScreen(bg);

  float sway = (m == MOOD_HAPPY || m == MOOD_WATERING) ? sinf(t / 500.0f) * 3 : 0;
  float wilt = m == MOOD_THIRSTY ? 1.0f : (m == MOOD_WORRIED ? 0.6f : 0);
  const int potTop = 96;
  int hx = 64 + sway + wilt * 16;
  int hy = 50 + wilt * 12;

  // rain while watering
  if (m == MOOD_WATERING) {
    for (int i = 0; i < 7; i++) {
      int x = 10 + i * 18;
      int y = (t / 6 + i * 37) % 110;
      drawDrop(x, y, 2, cBLUE);
    }
  }

  // stem (quadratic bezier)
  float p1x = 64 + sway * 0.5f + wilt * 22, p1y = hy + 18 - wilt * 6;
  for (int i = 0; i <= 24; i++) {
    float u = i / 24.0f, a = (1 - u) * (1 - u), b = 2 * u * (1 - u), c = u * u;
    cv.fillCircle(a * 64 + b * p1x + c * hx, a * potTop + b * p1y + c * hy, 2, cGREEN);
  }
  uint16_t leaf = wilt > 0.8f ? C(140, 150, 60) : cLEAF;
  cv.fillEllipse(54, 84 + wilt * 4, 9, 3 + (wilt > 0 ? 0 : 1), leaf);
  cv.fillEllipse(75 + wilt * 4, 78 + wilt * 6, 9, 3 + (wilt > 0 ? 0 : 1), leaf);

  // petals
  uint16_t petal;
  switch (m) {
    case MOOD_HAPPY:    petal = C(255, 126, 182); break;
    case MOOD_OK:       petal = C(255, 169, 77);  break;
    case MOOD_SOAKED:   petal = C(126, 200, 255); break;
    case MOOD_WATERING: petal = C(255, 126, 182); break;
    default:            petal = C(201, 162, 122); break;
  }
  float spin = m == MOOD_WATERING ? t / 800.0f : 0;
  for (int i = 0; i < 8; i++) {
    float a = i * PI / 4 + spin;
    cv.fillCircle(hx + cosf(a) * 15, hy + sinf(a) * 15, 8, petal);
  }
  cv.fillCircle(hx, hy, 12, cYELLOW);

  // face
  bool blink = (t % 4000) < 140;
  auto dotEyes = [&]() {
    if (blink) { cv.drawFastHLine(hx - 7, hy - 3, 4, cDARK); cv.drawFastHLine(hx + 3, hy - 3, 4, cDARK); }
    else { cv.fillCircle(hx - 5, hy - 3, 2, cDARK); cv.fillCircle(hx + 5, hy - 3, 2, cDARK); }
  };
  auto happyEyes = [&]() {
    cv.drawArc(hx - 5, hy - 1, 3, 2, 200, 340, cDARK);
    cv.drawArc(hx + 5, hy - 1, 3, 2, 200, 340, cDARK);
  };
  switch (m) {
    case MOOD_HAPPY:
      happyEyes();
      cv.fillArc(hx, hy + 1, 7, 5, 20, 160, cDARK);
      cv.fillCircle(hx - 9, hy + 3, 2, C(255, 154, 162));
      cv.fillCircle(hx + 9, hy + 3, 2, C(255, 154, 162));
      break;
    case MOOD_OK:
      dotEyes();
      cv.drawArc(hx, hy + 1, 5, 4, 40, 140, cDARK);
      break;
    case MOOD_THIRSTY:
      dotEyes();
      cv.drawLine(hx - 8, hy - 8, hx - 3, hy - 6, cDARK);
      cv.drawLine(hx + 8, hy - 8, hx + 3, hy - 6, cDARK);
      cv.fillArc(hx, hy + 9, 6, 4, 220, 320, cDARK);
      drawDrop(hx + 17, hy - 12 + (t / 120) % 6, 2, cBLUE);  // sweat
      break;
    case MOOD_SOAKED:
      for (int s : {-1, 1}) {
        int ex = hx + s * 5;
        cv.drawLine(ex - 2, hy - 5, ex + 2, hy - 1, cDARK);
        cv.drawLine(ex - 2, hy - 1, ex + 2, hy - 5, cDARK);
      }
      for (int i = -6; i < 6; i += 4) cv.drawArc(hx + i + 2, hy + 6, 2, 2, i % 8 ? 0 : 180, i % 8 ? 180 : 360, cDARK);
      cv.fillEllipse(64, 126, 46, 3, cBLUE);
      break;
    case MOOD_WATERING:
      happyEyes();
      cv.fillCircle(hx, hy + 5, 3, cDARK);
      break;
    case MOOD_WORRIED:
      dotEyes();
      cv.drawLine(hx - 8, hy - 6, hx - 3, hy - 8, cDARK);
      cv.drawLine(hx + 8, hy - 6, hx + 3, hy - 8, cDARK);
      cv.drawFastHLine(hx - 4, hy + 6, 8, cDARK);
      if ((t / 500) % 2) {
        cv.fillCircle(112, 30, 9, cRED);
        cv.setFont(&fonts::FreeSansBold9pt7b);
        cv.setTextColor(TFT_WHITE);
        cv.drawString("!", 112, 31);
      }
      break;
  }

  // pot
  cv.fillTriangle(42, potTop + 6, 86, potTop + 6, 48, 127, cPOT);
  cv.fillTriangle(86, potTop + 6, 80, 127, 48, 127, cPOT);
  cv.fillRoundRect(36, potTop, 56, 8, 2, cPOTRIM);
  cv.setFont(&fonts::FreeSansBold9pt7b);
  cv.setTextColor(TFT_WHITE);
  cv.drawString(String(rt.pct) + "%", 64, 115);

  // top line
  cv.setFont(&fonts::Font2);
  cv.setTextColor(TFT_WHITE);
  cv.drawString(m == MOOD_WORRIED ? "Tank empty?" : settings.name, 64, 9);
  if (net.mode == NET_ONLINE) wifiIcon(121, 12, cMUTED);
}

static String agoStr(uint32_t s) {
  if (s < 60) return String(s) + "s ago";
  if (s < 3600) return String(s / 60) + " min ago";
  if (s < 86400) return String(s / 3600) + "h " + String(s % 3600 / 60) + "m ago";
  return String(s / 86400) + " days ago";
}

static void drawDetails() {
  Mood m = currentMood();
  uint16_t col = moodColor(m);
  cv.fillScreen(cBG);
  ring(64, 46, 40, 33, 135, 405, C(40, 48, 64));
  ring(64, 46, 40, 33, 135, 135 + 270.0f * rt.pct / 100, col);
  float ta = (135 + 270.0f * settings.threshold / 100) * DEG_TO_RAD;
  cv.drawLine(64 + cosf(ta) * 30, 46 + sinf(ta) * 30, 64 + cosf(ta) * 43, 46 + sinf(ta) * 43, cRED);

  cv.setFont(&fonts::FreeSansBold12pt7b);
  cv.setTextColor(TFT_WHITE);
  cv.drawString(String(rt.pct) + "%", 64, 44);
  cv.setFont(&fonts::Font0);
  cv.setTextColor(cMUTED);
  cv.drawString(moodText(m), 64, 64);

  cv.setFont(&fonts::Font2);
  cv.setTextColor(TFT_WHITE);
  // next step (watering / check / retry), then last watering
  cv.setTextColor(rt.tankWarning || !rt.sensorOk ? cRED : settings.autoWater ? cGREEN : cORANGE);
  cv.drawString(nextAction(), 64, 92);
  cv.setTextColor(cMUTED);
  if (rt.tankWarning) {
    cv.drawString("Refill + 2x click", 64, 112);
  } else {
    String ml = String(rt.dayMl[0]) + "ml";
    uint32_t ag = (millis() - rt.lastWateredMs) / 1000;   // compact: fits 128 px
    String a = ag < 60 ? String("now") : ag < 3600 ? String(ag / 60) + "m ago" : ag < 86400 ? String(ag / 3600) + "h ago" : String(ag / 86400) + "d ago";
    cv.drawString(rt.lastWateredMs ? a + " | " + ml : "Today " + ml, 64, 112);
  }
}

static void drawGraph() {
  cv.fillScreen(cBG);
  cv.setFont(&fonts::Font2);
  cv.setTextColor(TFT_WHITE);
  cv.drawString("Last 24 hours", 64, 9);
  const int x0 = 4, x1 = 124, y0 = 22, y1 = 106;
  cv.drawRect(x0, y0, x1 - x0, y1 - y0, C(40, 48, 64));
  int ty = y1 - (y1 - y0) * settings.threshold / 100;
  for (int x = x0; x < x1; x += 6) cv.drawFastHLine(x, ty, 3, cRED);

  if (rt.histCount < 2) {
    cv.setFont(&fonts::Font0);
    cv.setTextColor(cMUTED);
    cv.drawString("collecting data...", 64, 64);
  } else {
    int n = rt.histCount, mn = 100, mx = 0, px = 0, py = 0;
    int start = (rt.histHead - n + HIST_LEN) % HIST_LEN;
    for (int i = 0; i < n; i++) {
      int v = rt.hist[(start + i) % HIST_LEN];
      mn = min(mn, v); mx = max(mx, v);
      int x = x0 + 1 + (x1 - x0 - 2) * i / (n - 1);
      int y = y1 - 1 - (y1 - y0 - 2) * v / 100;
      cv.drawFastVLine(x, y, y1 - y - 1, C(20, 70, 60));
      if (i) cv.drawLine(px, py, x, y, cGREEN);
      px = x; py = y;
    }
    cv.setFont(&fonts::Font0);
    cv.setTextColor(cMUTED);
    cv.drawString(String("min ") + mn + "%  max " + mx + "%", 64, 118);
  }
}

static void drawNet() {
  if (net.mode == NET_ONLINE && remote.authUrl.length()) {   // approve on Tailscale
    cv.fillScreen(TFT_WHITE);
    cv.qrcode(remote.authUrl.c_str(), 14, 2, 100, 3);
    cv.setFont(&fonts::Font0);
    cv.setTextColor(TFT_BLACK);
    cv.drawString("Scan: add to Tailscale", 64, 112);
  } else if (net.mode == NET_ONLINE) {
    cv.fillScreen(TFT_WHITE);
    String url = "http://" + net.ip + "/";
    cv.qrcode(url.c_str(), 18, 2, 92, 1);
    cv.setFont(&fonts::Font0);
    cv.setTextColor(TFT_BLACK);
    cv.drawString(net.ip, 64, 104);
    if (remoteConnected()) { cv.setTextColor(C(30, 110, 230)); cv.drawString("TS " + remote.ip, 64, 118); }
    else cv.drawString(HOSTNAME ".local", 64, 118);
  } else {
    cv.fillScreen(cBG);
    cv.setFont(&fonts::Font2);
    cv.setTextColor(TFT_WHITE);
    if (net.mode == NET_CONNECTING) {
      cv.drawString("Connecting...", 64, 50);
      cv.setTextColor(cMUTED);
      cv.drawString(net.ssid, 64, 72);
    } else {
      bool none = net.ssid.length() == 0;
      cv.drawString(none ? "WiFi is off" : "WiFi offline", 64, 40);
      cv.setFont(&fonts::Font0);
      cv.setTextColor(cMUTED);
      if (!none) cv.drawString("retrying: " + net.ssid, 64, 60);
      cv.drawString("Menu > WiFi setup", 64, 78);
      cv.setTextColor(cGREEN);
      cv.drawString("watering works anyway", 64, 100);
    }
  }
}

// header band used by setup / menu / test screens
static void band(uint16_t col, const char* small, const char* title) {
  cv.fillRect(0, 0, 128, 30, col);
  cv.setTextColor(TFT_BLACK);
  cv.setFont(&fonts::Font0);
  cv.drawString(small, 64, 7);
  cv.setFont(&fonts::Font2);
  cv.drawString(title, 64, 20);
}

static void footer(const char* text, uint16_t fg, uint16_t bg) {
  cv.fillRect(0, 116, 128, 12, bg);
  cv.setFont(&fonts::Font0);
  cv.setTextColor(fg);
  cv.drawString(text, 64, 122);
}

static void drawSetupReal(uint32_t t);
static void drawSetup(uint32_t t) {
  if (!demoSetup) { drawSetupReal(t); return; }
  NetState keep = net;   // show a pretend setup for screenshots
  net.mode = NET_SETUP; net.apName = "PlantPal-AEB0"; net.portalClients = demoSetup == 2; net.connectMsg = "idle";
  drawSetupReal(t);
  net = keep;
}
static void drawSetupReal(uint32_t t) {
  if (net.mode == NET_CONNECTING) {
    cv.fillScreen(cBG);
    for (int i = 0; i < 8; i++) {
      float a = i * PI / 4 + t / 300.0f;
      cv.fillCircle(64 + cosf(a) * 16, 46 + sinf(a) * 16, 1 + i / 3, cGREEN);
    }
    cv.setFont(&fonts::Font2);
    cv.setTextColor(TFT_WHITE);
    cv.drawString("Connecting to", 64, 86);
    cv.setTextColor(cGREEN);
    cv.drawString(net.ssid, 64, 106);
    return;
  }
  bool failed = net.connectMsg == "fail" || net.connectMsg == "badpass" || net.connectMsg == "notfound";
  bool step2 = net.portalClients > 0;
  cv.fillScreen(TFT_WHITE);
  if (failed)     band(cRED, net.connectMsg == "notfound" ? "Not found / 5GHz?" : "Wrong WiFi password?", "Try again");
  else if (step2) band(cGREEN, "STEP 2 of 2", "Scan to open");
  else            band(cGREEN, "STEP 1 of 2", "Scan to join");
  if (step2) {
    cv.qrcode("http://4.3.2.1/", 25, 33, 78, 1);
    footer("or open 4.3.2.1", TFT_BLACK, TFT_WHITE);
  } else {
    String qr = "WIFI:T:nopass;S:" + net.apName + ";;";
    cv.qrcode(qr.c_str(), 25, 33, 78, 1);
    // alternate the footer between hotspot name and the skip hint
    if ((t / 2500) % 2) footer("2x click: no WiFi", TFT_WHITE, C(60, 60, 60));
    else footer(net.apName.c_str(), TFT_BLACK, TFT_WHITE);
  }
}

static void drawMenu() {
  cv.fillScreen(cBG);
  band(cGREEN, "click: next  2x: OK", "Menu");
  const int rows = 4, rowH = 21;
  int first = constrain(ui.item - 1, 0, MENU_COUNT - rows);
  cv.setFont(&fonts::Font2);
  for (int r = 0; r < rows; r++) {
    int i = first + r, y = 33 + r * rowH;
    bool sel = i == ui.item;
    if (sel) cv.fillRoundRect(3, y, 122, rowH - 2, 5, C(40, 70, 60));
    cv.setTextColor(sel ? TFT_WHITE : cMUTED);
    cv.setTextDatum(middle_left);
    cv.drawString(menuLabel(i), 9, y + rowH / 2 - 1);
    cv.setTextDatum(middle_center);
  }
  // scroll dots
  for (int i = 0; i < MENU_COUNT; i++)
    cv.fillCircle(64 - (MENU_COUNT - 1) * 4 + i * 8, 122, 2, i == ui.item ? cGREEN : C(60, 70, 85));
}

static void drawTest(uint32_t t) {
  cv.fillScreen(cBG);
  uint16_t col = rt.pumping ? cBLUE : cMUTED;
  // pump state pill
  cv.fillRoundRect(4, 3, 120, 22, 11, rt.pumping ? cBLUE : C(50, 58, 72));
  cv.setFont(&fonts::Font2);
  cv.setTextColor(TFT_WHITE);
  if (rt.pumping) {
    uint32_t s = (millis() - rt.pumpStart) / 1000;
    cv.drawString("PUMP ON  " + String(s) + "s", 64, 14);
  } else cv.drawString("PUMP OFF", 64, 14);

  // big values
  cv.setFont(&fonts::FreeSansBold12pt7b);
  cv.setTextColor(TFT_WHITE);
  cv.drawString(String(rt.pct) + "%", 44, 42);
  cv.setFont(&fonts::Font0);
  cv.setTextColor(cMUTED);
  cv.drawString("raw", 106, 36);
  cv.setTextColor(TFT_WHITE);
  cv.drawString(String(rt.raw), 106, 47);

  // live graph of raw values (auto-scaled), wetter = higher
  const int x0 = 4, x1 = 124, y0 = 58, y1 = 112;
  cv.drawRect(x0, y0, x1 - x0, y1 - y0, C(40, 48, 64));
  if (ui.liveCount > 1) {
    int n = ui.liveCount, start = (ui.liveHead - n + LIVE_LEN) % LIVE_LEN;
    int mn = 4095, mx = 0;
    for (int i = 0; i < n; i++) { int v = ui.live[(start + i) % LIVE_LEN]; mn = min(mn, v); mx = max(mx, v); }
    if (mx - mn < 40) { int c = (mx + mn) / 2; mn = c - 20; mx = c + 20; }
    int px = 0, py = 0;
    for (int i = 0; i < n; i++) {
      int v = ui.live[(start + i) % LIVE_LEN];
      int x = x0 + 1 + (x1 - x0 - 2) * (LIVE_LEN - n + i) / (LIVE_LEN - 1);
      int y = y0 + 1 + (y1 - y0 - 2) * (v - mn) / (mx - mn);   // low raw = wet = top
      if (i) cv.drawLine(px, py, x, y, rt.pumping ? cBLUE : cGREEN);
      px = x; py = y;
    }
    cv.fillCircle(px, py, 2, TFT_WHITE);
  } else {
    cv.setTextColor(cMUTED);
    cv.drawString("reading sensor...", 64, 85);
  }
  footer("click: pump  2x: exit", cMUTED, cBG);
  (void)col; (void)t;
}

static void drawHold() {
  if (!holdMs) return;
  uint16_t col; const char *l1, *l2; float prog;
  if (holdMs < 3000)      { col = cGREEN; l1 = "Release: Menu";  l2 = "hold: WiFi setup"; prog = (holdMs - 1000) / 2000.0f; }
  else if (holdMs < 8000) { col = cBLUE;  l1 = "Release: WiFi";  l2 = "hold: reset all";  prog = (holdMs - 3000) / 5000.0f; }
  else                    { col = cRED;   l1 = "FACTORY RESET";  l2 = "release now";      prog = 1; }
  cv.fillRoundRect(2, 2, 124, 58, 10, C(0, 0, 0));
  cv.drawRoundRect(2, 2, 124, 58, 10, col);
  cv.setFont(&fonts::Font2);
  cv.setTextColor(col);
  cv.drawString(l1, 64, 30);
  cv.setFont(&fonts::Font0);
  cv.setTextColor(cMUTED);
  cv.drawString(l2, 64, 48);
  cv.drawRect(12, 8, 104, 10, cMUTED);
  cv.fillRect(14, 10, 100 * prog, 6, col);
}

static void drawToast() {
  if (millis() > toastUntil) return;
  cv.setFont(&fonts::Font2);
  int w = cv.textWidth(toastText) + 16;
  cv.fillRoundRect(64 - w / 2, 100, w, 22, 11, C(0, 0, 0));
  cv.drawRoundRect(64 - w / 2, 100, w, 22, 11, cGREEN);
  cv.setTextColor(TFT_WHITE);
  cv.drawString(toastText, 64, 111);
}

void uiLoop() {
  uint32_t now = millis();
  bool forceAwake = (net.portal && net.mode != NET_ONLINE) || holdMs || rt.pumping || ui.mode != UM_NORMAL;
  if (forceAwake) lastActivity = now;
  if (!asleep && settings.screenTimeout > 0 && now - lastActivity > (uint32_t)settings.screenTimeout * 1000) {
    asleep = true;
    M5.Display.setBrightness(0);
  }
  if (asleep || now - lastFrame < 50) return;
  lastFrame = now;

  Runtime* keep = nullptr;
  if (demoPct >= 0) {   // display-only: swap in pretend values for this frame
    keep = new Runtime(rt);
    rt.tankWarning = false; rt.sensorOk = true; rt.riseCheckPending = false;
    if (demoPct == 200) { rt.pumping = true; rt.pumpStart = now; rt.pumpDur = 3000; }
    else { rt.pumping = false; rt.pct = demoPct; }
  }
  switch (curScreen()) {
    case SCR_FACE:    drawFace(now); break;
    case SCR_DETAILS: drawDetails(); break;
    case SCR_GRAPH:   drawGraph(); break;
    case SCR_NET:     drawNet(); break;
    case SCR_SETUP:   drawSetup(now); break;
  }
  if (ui.mode == UM_MENU) drawMenu();
  else if (ui.mode == UM_TEST) drawTest(now);
  drawToast();
  drawHold();
  if (keep) { rt = *keep; delete keep; }
  cv.pushSprite(0, 0);
}

void uiMessage(const char* title, const char* sub, uint16_t color) {
  M5.Display.setBrightness(settings.brightness);
  cv.fillScreen(cBG);
  cv.setFont(&fonts::FreeSansBold9pt7b);
  cv.setTextColor(color);
  cv.drawString(title, 64, 54);
  cv.setFont(&fonts::Font2);
  cv.setTextColor(cMUTED);
  cv.drawString(sub, 64, 80);
  cv.pushSprite(0, 0);
}

void uiSplash() {
  for (int f = 0; f <= 45; f++) {
    cv.fillScreen(cBG);
    cv.fillEllipse(64, 104, 34, 6, C(110, 70, 40));
    int h = min(f, 24) * 2;
    cv.fillRect(63, 100 - h, 3, h, cGREEN);
    if (f > 12) cv.fillEllipse(56, 86, min(f - 12, 9), 3, cLEAF);
    if (f > 18) cv.fillEllipse(73, 78, min(f - 18, 9), 3, cLEAF);
    if (f > 24) {
      int r = min(f - 24, 8);
      for (int i = 0; i < 8; i++) cv.fillCircle(64 + cosf(i * PI / 4) * r * 1.6f, 50 + sinf(i * PI / 4) * r * 1.6f, r, C(255, 126, 182));
      cv.fillCircle(64, 50, r + 2, cYELLOW);
    }
    if (f > 32) {
      cv.setFont(&fonts::FreeSansBold9pt7b);
      cv.setTextColor(cGREEN);
      cv.drawString("PlantPal", 64, 14);
      cv.setFont(&fonts::Font0);
      cv.setTextColor(cMUTED);
      cv.drawString("v" FW_VERSION, 64, 120);
    }
    cv.pushSprite(0, 0);
    delay(35);
  }
  delay(600);
}
