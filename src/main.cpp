// PlantPal - standalone smart plant waterer
// M5Stack AtomS3R (C126) + Watering Unit (U101)
//
// Works fully without WiFi; WiFi only adds the web dashboard.
// Button: see handleButton() below and README.md

#include <M5Unified.h>
#include <Preferences.h>
#include "state.h"
#include "ui.h"
#include "net.h"
#include "remote.h"
#include "updater.h"

Settings settings;
Runtime  rt;
NetState net;

static Preferences prefs;
static float smoothRaw = 0;
static uint32_t lastSample = 0, lastHist = 0;

// Dry-run protection values live in settings (riseMinPct, riseCheckMin, noRiseLimit, retryHours...)
static uint32_t maxPumpMs() { return (uint32_t)settings.maxPumpSec * 1000UL; }
static uint32_t maxDayMs()  { return (uint32_t)settings.maxDaySec * 1000UL; }
uint32_t toMl(uint32_t ms) { return (uint64_t)ms * settings.flowMlMin / 60000ULL; }

// ---------------- settings ----------------
static void defaultSettings(Settings& s) {
  memset(&s, 0, sizeof(s));
  strcpy(s.name, "My Plant");
  s.autoWater = true; s.threshold = 35; s.doseMs = 3000; s.soakMin = 10; s.maxDoses = 6;
  s.brightness = 120; s.screenTimeout = 60;
  s.quiet = false; s.quietStart = 22; s.quietEnd = 7;
  strcpy(s.tz, "CET-1CEST,M3.5.0,M10.5.0/3");
  s.rawDry = DEFAULT_RAW_DRY; s.rawWet = DEFAULT_RAW_WET;
  s.riseMinPct = 5; s.riseCheckMin = 10; s.noRiseLimit = 2; s.retryHours = 6;
  s.maxPumpSec = 20; s.maxDaySec = 120; s.flowMlMin = 560;   // U101 pump: ~560 ml/min
  s.autoUpdate = true;
}

static void loadSettings() {
  defaultSettings(settings);
  prefs.begin("plant", true);
  size_t len = prefs.getBytesLength("cfg");
  if (len && len <= sizeof(Settings)) prefs.getBytes("cfg", &settings, len);  // older = shorter, new fields keep defaults
  // only settings saved by 1.0 (which ended at riseMinPct) need the calibration rescale
  bool upgraded = len && len <= offsetof(Settings, riseMinPct);
  if (prefs.getBytesLength("dayml") == sizeof(rt.dayMl)) prefs.getBytes("dayml", rt.dayMl, sizeof(rt.dayMl));
  rt.totalDoses  = prefs.getUInt("doses", 0);
  rt.totalPumpMs = prefs.getUInt("pumpms", 0);
  rt.totalMl     = prefs.getUInt("ml", 0);
  rt.failedDoses = prefs.getUInt("failed", 0);
  rt.tankWarning = prefs.getBool("tank", false);
  prefs.end();
  if (upgraded) {
    // 1.1: rescale so the old 51% (dry soil) is 0% and the old 81% (fully soaked) is 100%
    int d = settings.rawDry, w = settings.rawWet;
    settings.rawDry = d + (w - d) * 51 / 100;
    settings.rawWet = d + (w - d) * 81 / 100;
    Serial.printf("[cfg] upgraded settings, calibration %d/%d -> %d/%d\n", d, w, settings.rawDry, settings.rawWet);
    saveSettings();
  }
}

void resetSettingsToDefaults() {
  Settings keep = settings;
  defaultSettings(settings);
  strlcpy(settings.name, keep.name, sizeof(settings.name));
  strlcpy(settings.tz, keep.tz, sizeof(settings.tz));
  settings.rawDry = keep.rawDry; settings.rawWet = keep.rawWet;
  saveSettings();
  applySettings();
}

void saveSettings() {
  prefs.begin("plant", false);
  prefs.putBytes("cfg", &settings, sizeof(Settings));
  prefs.end();
}

void applySettings() {
  uiApplyBrightness();
  setenv("TZ", settings.tz, 1);
  tzset();
}

static void saveCounters() {
  prefs.begin("plant", false);
  prefs.putUInt("doses", rt.totalDoses);
  prefs.putUInt("pumpms", rt.totalPumpMs);
  prefs.putUInt("ml", rt.totalMl);
  prefs.putUInt("failed", rt.failedDoses);
  prefs.putBool("tank", rt.tankWarning);
  prefs.putBytes("dayml", rt.dayMl, sizeof(rt.dayMl));
  prefs.end();
}

void resetStats() {
  rt.totalDoses = rt.totalPumpMs = rt.totalMl = rt.failedDoses = 0;
  rt.pendingLog = -1; rt.pendingMl = 0;
  memset(rt.dayMl, 0, sizeof(rt.dayMl));
  rt.logCount = rt.logHead = 0;
  rt.dosesToday = rt.autoDosesToday = 0;
  saveCounters();
}

void factoryReset() {
  digitalWrite(PUMP_PIN, LOW);
  uiMessage("Factory reset", "restarting...", TFT_RED);
  prefs.begin("plant", false); prefs.clear(); prefs.end();
  prefs.begin("wifi", false);  prefs.clear(); prefs.end();
  prefs.begin("ts", false);    prefs.clear(); prefs.putBool("forget", true); prefs.end();
  delay(1500);
  ESP.restart();
}

void resetWifi() {
  digitalWrite(PUMP_PIN, LOW);
  uiMessage("WiFi setup", "restarting...", TFT_CYAN);
  prefs.begin("wifi", false); prefs.clear(); prefs.end();
  prefs.begin("plant", false); prefs.remove("webpass"); prefs.end();
  delay(1500);
  ESP.restart();
}

// ---------------- sensor ----------------
int readRaw() {
  long sum = 0;
  for (int i = 0; i < 16; i++) { sum += analogRead(SENSOR_PIN); delayMicroseconds(500); }
  return sum / 16;
}

// A plugged-in sensor drives the pin; a loose pin just follows the weak internal pull resistor.
static bool sensorPresent() {
  gpio_num_t g = (gpio_num_t)SENSOR_PIN;
  gpio_set_pull_mode(g, GPIO_PULLDOWN_ONLY); delay(3); int lo = analogRead(SENSOR_PIN);
  gpio_set_pull_mode(g, GPIO_PULLUP_ONLY);   delay(3); int hi = analogRead(SENSOR_PIN);
  gpio_set_pull_mode(g, GPIO_FLOATING);      delay(3);
  bool ok = hi - lo < 2500;
  static uint32_t lastLog = 0;
  if (millis() - lastLog > 10000) { lastLog = millis(); Serial.printf("[sensor] pull test lo=%d hi=%d -> %s\n", lo, hi, ok ? "connected" : "MISSING"); }
  return ok;
}

static int toPct(int raw) {
  if (settings.rawDry == settings.rawWet) return 0;
  return constrain(map(raw, settings.rawDry, settings.rawWet, 0, 100), 0, 100);
}

// ---------------- mood ----------------
Mood currentMood() {
  if (rt.pumping) return MOOD_WATERING;
  if (rt.tankWarning || !rt.sensorOk) return MOOD_WORRIED;
  if (rt.pct < settings.threshold) return MOOD_THIRSTY;
  if (rt.pct >= 92) return MOOD_SOAKED;
  if (rt.pct < settings.threshold + 10) return MOOD_OK;
  return MOOD_HAPPY;
}
const char* moodKey(Mood m) {
  static const char* k[] = {"happy", "ok", "thirsty", "soaked", "watering", "worried"};
  return k[m];
}
const char* moodText(Mood m) {
  static const char* t[] = {"I feel great!", "I'm fine", "I'm thirsty...", "Too much water!",
                            "Glug glug...", "Tank empty?"};
  if (m == MOOD_WORRIED && !rt.sensorOk) return "No sensor!";
  return t[m];
}

// ---------------- pump ----------------
// Statistics only count water that actually reached the soil (moisture went up).
static void settleDose(DoseResult r) {
  if (rt.pendingLog < 0) return;
  WaterEvent& e = rt.log[rt.pendingLog];
  e.result = r; e.pctAfter = rt.pct;
  if (r == DR_OK || r == DR_UNCHECKED) { rt.dayMl[0] += rt.pendingMl; rt.totalMl += rt.pendingMl; }
  if (r == DR_NORISE) rt.failedDoses++;
  rt.pendingLog = -1; rt.pendingMl = 0;
  saveCounters();
}

bool startPump(uint32_t ms, bool manual) {
  if (rt.pumping) return false;
  if (rt.dayPumpMs >= maxDayMs()) { uiToast("Daily limit"); return false; }
  ms = constrain(ms, 500UL, maxPumpMs());
  rt.pumping = true; rt.pumpManual = manual;
  rt.pumpStart = millis(); rt.pumpDur = ms;
  rt.pctBeforeDose = rt.pct;
  if (rt.riseCheckPending) settleDose(DR_UNCHECKED);   // a new dose before the check: give it the benefit of the doubt
  rt.riseCheckPending = false;
  rt.dosesToday++;
  WaterEvent& e = rt.log[rt.logHead];
  e.t = net.timeSynced ? (uint32_t)time(nullptr) : 0;
  e.upt = millis() / 1000; e.ms = ms; e.manual = manual; e.pctBefore = rt.pct;
  e.result = DR_CHECKING; e.pctAfter = rt.pct;
  rt.pendingLog = rt.logHead;
  rt.logHead = (rt.logHead + 1) % LOG_LEN;
  if (rt.logCount < LOG_LEN) rt.logCount++;
  digitalWrite(PUMP_PIN, HIGH);
  uiWake();
  return true;
}

void stopPump() {
  if (!rt.pumping) return;
  digitalWrite(PUMP_PIN, LOW);
  uint32_t ran = millis() - rt.pumpStart;
  rt.pumping = false;
  rt.lastDoseEnd = rt.lastWateredMs = millis();
  rt.totalDoses++; rt.totalPumpMs += ran; rt.dayPumpMs += ran;
  if (rt.pendingLog >= 0) rt.log[rt.pendingLog].ms = ran;
  rt.pendingMl = toMl(ran);
  // only judge doses that can matter: soil was not already wet, not a test run
  rt.riseCheckPending = rt.pctBeforeDose < 85 && ui.mode != UM_TEST;
  if (ui.mode == UM_TEST) settleDose(DR_TEST);
  else if (!rt.riseCheckPending) settleDose(DR_UNCHECKED);
  saveCounters();
}

void ackTank() {
  rt.tankWarning = false; rt.noRiseCount = 0;
  saveCounters();
}

// Dry-run protection: did the last dose raise moisture?
static void checkRise() {
  if (!rt.riseCheckPending || rt.pumping) return;
  // success as soon as moisture rises; failure if it hasn't risen when the window ends
  bool rose = rt.pct >= rt.pctBeforeDose + settings.riseMinPct;
  if (!rose && millis() - rt.lastDoseEnd < (uint32_t)settings.riseCheckMin * 60000UL) return;
  rt.riseCheckPending = false;
  settleDose(rose ? DR_OK : DR_NORISE);
  Serial.printf("[protect] moisture %d%% -> %d%%: %s\n", rt.pctBeforeDose, rt.pct, rose ? "rose, OK" : "NO RISE");
  if (rose) {
    rt.noRiseCount = 0;
    if (rt.tankWarning) {  // a retry worked: water is back
      rt.tankWarning = false;
      saveCounters();
      uiWake();
      uiToast("Water is back!", 4000);
    }
    return;
  }
  if (++rt.noRiseCount >= settings.noRiseLimit && !rt.tankWarning) {
    rt.tankWarning = true;
    rt.lockedAt = millis();
    saveCounters();
    uiWake();
    uiToast("Tank empty?", 4000);
  }
}

static bool inQuietHours() {
  if (!settings.quiet || !net.timeSynced) return false;
  struct tm t;
  if (!getLocalTime(&t, 0)) return false;
  int h = t.tm_hour, s = settings.quietStart, e = settings.quietEnd;
  return s <= e ? (h >= s && h < e) : (h >= s || h < e);
}

static void dayRollover() {
  bool reset = false;
  struct tm t;
  if (net.timeSynced && getLocalTime(&t, 0)) {
    if (rt.lastYday != t.tm_yday) { reset = rt.lastYday != -1; rt.lastYday = t.tm_yday; }
  } else if (millis() - rt.dayStartMs > 86400000UL) {
    rt.dayStartMs = millis(); reset = true;
  }
  if (reset) {
    rt.dosesToday = 0; rt.autoDosesToday = 0; rt.dayPumpMs = 0;
    memmove(rt.dayMl + 1, rt.dayMl, sizeof(uint32_t) * (DAYS_LEN - 1));
    rt.dayMl[0] = 0;
    saveCounters();
  }
}

static void autoWater() {
  if (!settings.autoWater || !rt.sensorOk || rt.pumping || rt.tankWarning || rt.riseCheckPending || ui.mode != UM_NORMAL) return;
  if (rt.lastDoseEnd && millis() - rt.lastDoseEnd < (uint32_t)settings.soakMin * 60000UL) return;
  if (inQuietHours() || rt.autoDosesToday >= settings.maxDoses) return;
  if (rt.pct < settings.threshold) {
    rt.autoDosesToday++;
    startPump(settings.doseMs, false);
  }
}

// While locked for "tank empty?", try one dose now and then. If the soil gets wetter, unlock.
static uint32_t retryBase() { return max(rt.lockedAt, rt.lastDoseEnd); }
static void retryWhileLocked() {
  if (!rt.tankWarning || !settings.retryHours || !settings.autoWater || !rt.sensorOk) return;
  if (rt.pumping || rt.riseCheckPending || ui.mode != UM_NORMAL || rt.pct >= settings.threshold) return;
  if (millis() - retryBase() < (uint32_t)settings.retryHours * 3600000UL || inQuietHours()) return;
  Serial.println("[protect] retry dose while locked");
  startPump(settings.doseMs, false);
}

static String fmtSecs(long s) {
  if (s < 60) return "<1m";
  if (s < 3600) return String((s + 59) / 60) + "m";
  return String(s / 3600) + "h " + String(s % 3600 / 60) + "m";
}

// What happens next, in a few words (device screen + web page)
String nextAction() {
  uint32_t now = millis();
  long since = rt.lastDoseEnd ? (long)((now - rt.lastDoseEnd) / 1000) : 1L << 30;
  if (rt.pumping) return "Watering now";
  if (!rt.sensorOk) return "Sensor missing";
  if (ui.mode == UM_TEST) return "Test mode";
  if (rt.tankWarning) {
    if (!settings.retryHours || !settings.autoWater) return "Refill tank";
    long left = (long)settings.retryHours * 3600 - (long)((now - retryBase()) / 1000);
    return left > 0 ? "Retry in " + fmtSecs(left) : "Retry when dry";
  }
  if (rt.riseCheckPending) return "Checking " + fmtSecs(max(0L, settings.riseCheckMin * 60L - since));
  if (!settings.autoWater) return "Auto is off";
  if (rt.dayPumpMs >= maxDayMs()) return "Daily limit hit";
  if (rt.autoDosesToday >= settings.maxDoses) return "Daily max done";
  if (rt.pct < settings.threshold && since < settings.soakMin * 60L) return "Next in " + fmtSecs(settings.soakMin * 60L - since);
  if (inQuietHours()) return "Quiet hours";
  if (rt.pct < settings.threshold) return "Watering soon";
  return "Waters below " + String(settings.threshold) + "%";
}

static void pushHistory(int pct) {
  rt.hist[rt.histHead] = pct;
  rt.histHead = (rt.histHead + 1) % HIST_LEN;
  if (rt.histCount < HIST_LEN) rt.histCount++;
}

// ---------------- on-device menu ----------------
UiState ui;
static const int THRESH_STEPS[] = {20, 25, 30, 35, 40, 45, 50, 60};
static const int DOSE_STEPS[]   = {2000, 3000, 5000, 8000, 12000};

String menuLabel(int i) {
  switch (i) {
    case 0: return "Water now " + String(settings.doseMs / 1000.0f, 1) + "s";
    case 1: return "Test pump+sensor";
    case 2: return String("Auto water: ") + (settings.autoWater ? "ON" : "OFF");
    case 3: return "Water below " + String(settings.threshold) + "%";
    case 4: return "Dose time " + String(settings.doseMs / 1000.0f, 1) + "s";
    case 5: return "WiFi setup";
    case 6: return "Clear page pass";
    case 7: return "Update firmware";
    default: return "< Back";
  }
}

template <size_t N> static int nextStep(const int (&a)[N], int cur) {
  for (size_t i = 0; i < N; i++) if (a[i] > cur) return a[i];
  return a[0];
}

static void menuSelect() {
  switch (ui.item) {
    case 0: ui.mode = UM_NORMAL; if (startPump(settings.doseMs, true)) uiToast("Watering!"); break;
    case 1: ui.mode = UM_TEST; ui.liveCount = 0; break;
    case 2: settings.autoWater = !settings.autoWater; saveSettings(); break;
    case 3: settings.threshold = nextStep(THRESH_STEPS, settings.threshold); saveSettings(); break;
    case 4: settings.doseMs = nextStep(DOSE_STEPS, settings.doseMs); saveSettings(); break;
    case 5: resetWifi(); break;
    case 6: netSetPassword(""); uiToast("Password off"); ui.mode = UM_NORMAL; break;
    case 7:
      ui.mode = UM_NORMAL;
      uiMessage("Update", "checking...", TFT_CYAN);
      if (!updCheck()) uiToast(upd.error.c_str(), 3000);
      else if (!upd.available) uiToast(("Up to date " FW_VERSION), 3000);
      else updInstall();
      break;
    default: ui.mode = UM_NORMAL; break;
  }
}

// ---------------- button ----------------
//  normal: click = next screen, 2x = water / stop / tank ok (in WiFi setup: use without WiFi)
//          hold 1s = menu, hold 3s = WiFi setup, hold 8s = factory reset
//  menu:   click = next item, 2x = select, hold 1s = close
//  test:   click = pump ON/OFF, 2x = exit
static void handleButton() {
  static uint32_t pressStart = 0;
  static bool swallow = false;
  auto& b = M5.BtnA;

  if (b.wasPressed()) {
    pressStart = millis();
    ui.lastInput = millis();
    if (uiIsAsleep()) swallow = true;
    uiWake();
  }
  if (b.isPressed() && ui.mode != UM_TEST) {
    uint32_t h = millis() - pressStart;
    uiSetHold(h >= 1000 ? h : 0);
  }
  if (b.wasReleased() && ui.mode != UM_TEST) {
    uint32_t h = millis() - pressStart;
    uiSetHold(0);
    if (h >= 8000) factoryReset();
    else if (h >= 3000) resetWifi();
    else if (h >= 1000) {
      ui.mode = ui.mode == UM_MENU ? UM_NORMAL : UM_MENU;
      ui.item = 0;
    }
    if (h >= 1000) swallow = false;
  }

  if (b.wasSingleClicked()) {
    if (swallow) { swallow = false; return; }
    if (ui.mode == UM_MENU) ui.item = (ui.item + 1) % MENU_COUNT;
    else if (ui.mode == UM_TEST) {
      if (rt.pumping) stopPump();
      else startPump(maxPumpMs(), true);
    } else uiNextScreen();
  }
  if (b.wasDoubleClicked()) {
    if (swallow) { swallow = false; return; }
    if (ui.mode == UM_MENU) menuSelect();
    else if (ui.mode == UM_TEST) { stopPump(); ui.mode = UM_NORMAL; }
    else if (net.portal && net.mode == NET_SETUP) { netSkipSetup(); uiToast("WiFi off"); }
    else if (rt.pumping) { stopPump(); uiToast("Stopped"); }
    else if (rt.tankWarning) { ackTank(); uiToast("Thanks! Tank OK"); }
    else if (startPump(settings.doseMs, true)) uiToast("Watering!");
  }

  // leave menu / test mode when idle
  uint32_t idle = millis() - ui.lastInput;
  if (ui.mode == UM_MENU && idle > 20000) ui.mode = UM_NORMAL;
  if (ui.mode == UM_TEST && idle > 60000 && !rt.pumping) ui.mode = UM_NORMAL;
}

// ---------------- main ----------------
void setup() {
  auto c = M5.config();
  M5.begin(c);
  Serial.begin(115200);

  pinMode(PUMP_PIN, OUTPUT);
  digitalWrite(PUMP_PIN, LOW);
  pinMode(SENSOR_PIN, ANALOG);
  analogRead(SENSOR_PIN);
  analogReadResolution(12);
  analogSetPinAttenuation(SENSOR_PIN, ADC_11db);

  loadSettings();
  uiBegin();
  applySettings();
  uiSplash();

  smoothRaw = rt.raw = readRaw();
  rt.pct = toPct(rt.raw);
  pushHistory(rt.pct);
  lastHist = rt.dayStartMs = millis();

  remoteBegin();
  netBegin();
  uiWake();
}

// USB serial commands (used to take the screenshots in the manual)
static void serialCommands() {
  static String buf;
  while (Serial.available()) {
    char c = Serial.read();
    if (c != 10) { if (c != 13 && buf.length() < 40) buf += c; continue; }
    String cmd = buf; buf = "";
    cmd.trim();
    int arg = cmd.indexOf(' ') > 0 ? cmd.substring(cmd.indexOf(' ') + 1).toInt() : 0;
    ui.lastInput = millis();
    if (cmd == "shot") uiScreenshot();
    else if (cmd.startsWith("screen")) { ui.mode = UM_NORMAL; uiDemoSetup(0); uiSetScreen(arg); }
    else if (cmd.startsWith("menu")) { ui.mode = UM_MENU; ui.item = arg; }
    else if (cmd == "test") { ui.mode = UM_TEST; }
    else if (cmd.startsWith("hold")) uiSetHold(arg);
    else if (cmd.startsWith("setup")) uiDemoSetup(arg);
    else if (cmd.startsWith("fake")) uiDemoPct(cmd.length() > 5 ? arg : -1);
    else if (cmd == "update") { if (updCheck() && upd.available) updInstall(); }
    else if (cmd == "normal") { ui.mode = UM_NORMAL; uiSetHold(0); uiDemoSetup(0); uiDemoPct(-1); }
    else Serial.println("commands: shot, screen N, menu N, test, hold MS, setup 1|2, normal");
  }
}

void loop() {
  M5.update();
  serialCommands();
  handleButton();
  uint32_t now = millis();

  if (rt.pumping && now - rt.pumpStart >= rt.pumpDur) stopPump();

  // test mode samples fast (also while pumping) so you see the sensor react live
  bool live = ui.mode == UM_TEST;
  if (now - lastSample >= (live ? 250u : 2000u)) {
    lastSample = now;
    if (!rt.pumping && !live) rt.sensorOk = sensorPresent();
    if (!rt.pumping || live) {
      smoothRaw = smoothRaw * 0.7f + readRaw() * 0.3f;
      rt.raw = (int)smoothRaw;
      rt.pct = toPct(rt.raw);
    }
    if (live) {
      ui.live[ui.liveHead] = rt.raw;
      ui.liveHead = (ui.liveHead + 1) % LIVE_LEN;
      if (ui.liveCount < LIVE_LEN) ui.liveCount++;
    }
    dayRollover();
    checkRise();
    autoWater();
    retryWhileLocked();
  }
  if (now - lastHist >= HIST_INTERVAL_MS) { lastHist = now; pushHistory(rt.pct); }

  netLoop();
  updLoop();
  uiLoop();
  delay(5);
}
