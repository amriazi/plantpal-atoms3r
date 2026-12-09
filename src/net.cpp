#include <WiFi.h>
#include <WebServer.h>
#include <DNSServer.h>
#include <ESPmDNS.h>
#include <Update.h>
#include <Preferences.h>
#include "state.h"
#include "ui.h"
#include "net.h"
#include "web_page.h"
#include "remote.h"
#include "updater.h"

static WebServer server(80);
static DNSServer dns;
static String staSsid, staPass;
static bool apActive = false, portalConnect = false, mdnsStarted = false;
static uint32_t connectStart = 0, apStopAt = 0, lastRetry = 0;
static String scanJson = "{\"nets\":[]}";
static String webPass;            // web page password (user "admin"), empty = no password
static bool uploadOK = false;
static volatile int lastReason = 0;   // why the home WiFi connection failed
static bool fromTailnet() {   // 100.64.0.0/10 = Tailscale addresses
  IPAddress r = server.client().remoteIP();
  return r[0] == 100 && (r[1] & 0xC0) == 64;
}
static bool authed() {
  if (fromTailnet() && !webPass.length()) {   // never open over the internet without a password
    server.send(403, "text/html", "<meta name=viewport content='width=device-width'><h2>PlantPal</h2>"
      "<p>Remote access needs a page password. Set one in Settings while on your home WiFi.</p>");
    return false;
  }
  if (!webPass.length() || (apActive && net.mode != NET_ONLINE)) return true;  // setup is open
  if (server.authenticate("admin", webPass.c_str())) return true;
  server.requestAuthentication(BASIC_AUTH, "PlantPal", "Password required");
  return false;
}
#define G(...) []() { if (authed()) (__VA_ARGS__)(); }
void netSetPassword(const String& p) {
  webPass = p;
  Preferences pr; pr.begin("plant", false); pr.putString("webpass", p); pr.end();
}

static String esc(const String& s) {
  String o; o.reserve(s.length() + 4);
  for (char c : s) {
    if (c == '"' || c == '\\') { o += '\\'; o += c; }
    else if ((uint8_t)c < 0x20) o += ' ';
    else o += c;
  }
  return o;
}

static void doScan() {
  int n = WiFi.scanNetworks(false, false);
  String j = "{\"nets\":[", seen = "\n";
  bool first = true;
  for (int i = 0; i < n; i++) {
    String s = WiFi.SSID(i);
    Serial.printf("[wifi]   %-24s ch%-2d %4ddBm auth=%d\n", s.c_str(), WiFi.channel(i), WiFi.RSSI(i), WiFi.encryptionType(i));
    if (!s.length() || seen.indexOf("\n" + s + "\n") >= 0) continue;
    seen += s + "\n";
    if (!first) j += ',';
    first = false;
    j += "{\"ssid\":\"" + esc(s) + "\",\"rssi\":" + String(WiFi.RSSI(i)) +
         ",\"lock\":" + String(WiFi.encryptionType(i) != WIFI_AUTH_OPEN ? "true" : "false") + "}";
  }
  j += "]}";
  WiFi.scanDelete();
  scanJson = j;
  Serial.printf("[wifi] scan found %d networks\n", n);
}

static void startPortal() {
  WiFi.mode(WIFI_STA);
  doScan();                       // scan BEFORE the hotspot starts
  WiFi.mode(WIFI_AP_STA);
  WiFi.setSleep(false);
  WiFi.softAPConfig(IPAddress(4, 3, 2, 1), IPAddress(4, 3, 2, 1), IPAddress(255, 255, 255, 0));
  WiFi.softAP(net.apName.c_str(), nullptr, 6);
  dns.setErrorReplyCode(DNSReplyCode::NoError);
  dns.start(53, "*", WiFi.softAPIP());
  apActive = net.portal = true;
  net.mode = NET_SETUP;
  net.ip = WiFi.softAPIP().toString();
  Serial.printf("[wifi] setup hotspot %s at %s\n", net.apName.c_str(), net.ip.c_str());
}

static void stopPortal() {
  dns.stop();
  WiFi.softAPdisconnect(true);
  WiFi.mode(WIFI_STA);
  apActive = net.portal = false;
}

static void onConnected() {
  bool fromPortal = portalConnect;
  net.mode = NET_ONLINE;
  net.ip = WiFi.localIP().toString();
  if (!mdnsStarted && MDNS.begin(HOSTNAME)) {
    MDNS.addService("http", "tcp", 80);
    mdnsStarted = true;
  }
  configTzTime(settings.tz, "pool.ntp.org", "time.google.com");
  if (fromPortal) {
    portalConnect = false;
    Preferences p; p.begin("wifi", false);
    p.putString("ssid", staSsid); p.putString("pass", staPass);
    p.end();
    net.connectMsg = "ok";
    apStopAt = millis() + 6000;  // let the phone read the result, then close hotspot so it returns to home WiFi
    uiShowNetwork();
    uiToast("Connected!", 3000);
  }
}

// ---------------- HTTP handlers ----------------
static void sendJson(const String& j) { server.send(200, "application/json", j); }

static void handleRoot() {
  Serial.printf("[http] / (host %s)\n", server.hostHeader().c_str());
  if (apActive && net.mode != NET_ONLINE) server.send_P(200, "text/html", SETUP_HTML);
  else server.send_P(200, "text/html", DASH_HTML);
}

static void handleStatus() {
  Mood m = currentMood();
  uint32_t now = millis();
  char tbuf[24] = "";
  struct tm t;
  if (net.timeSynced && getLocalTime(&t, 0)) strftime(tbuf, sizeof(tbuf), "%a %H:%M", &t);
  long soakLeft = 0;
  if (rt.lastDoseEnd) soakLeft = ((long)settings.soakMin * 60000L - (long)(now - rt.lastDoseEnd)) / 1000;

  String j = "{";
  j += "\"name\":\"" + esc(settings.name) + "\"";
  j += ",\"pct\":" + String(rt.pct) + ",\"raw\":" + String(rt.raw);
  j += ",\"mood\":\"" + String(moodKey(m)) + "\",\"moodText\":\"" + moodText(m) + "\"";
  j += ",\"pumping\":" + String(rt.pumping ? "true" : "false");
  j += ",\"pumpLeft\":" + String(rt.pumping ? (long)rt.pumpDur - (long)(now - rt.pumpStart) : 0);
  j += ",\"auto\":" + String(settings.autoWater ? "true" : "false");
  j += ",\"threshold\":" + String(settings.threshold);
  j += ",\"doseMs\":" + String(settings.doseMs);
  j += ",\"soakMin\":" + String(settings.soakMin);
  j += ",\"maxDoses\":" + String(settings.maxDoses);
  j += ",\"brightness\":" + String(settings.brightness);
  j += ",\"screenTimeout\":" + String(settings.screenTimeout);
  j += ",\"quiet\":" + String(settings.quiet ? "true" : "false");
  j += ",\"quietStart\":" + String(settings.quietStart) + ",\"quietEnd\":" + String(settings.quietEnd);
  j += ",\"tz\":\"" + esc(settings.tz) + "\"";
  j += ",\"rawDry\":" + String(settings.rawDry) + ",\"rawWet\":" + String(settings.rawWet);
  j += ",\"dosesToday\":" + String(rt.dosesToday) + ",\"autoDosesToday\":" + String(rt.autoDosesToday);
  j += ",\"totalDoses\":" + String(rt.totalDoses) + ",\"totalPumpMs\":" + String(rt.totalPumpMs);
  j += ",\"tank\":" + String(rt.tankWarning ? "true" : "false");
  j += ",\"sensor\":" + String(rt.sensorOk ? "true" : "false");
  j += ",\"noRise\":" + String(rt.noRiseCount);
  j += ",\"riseMinPct\":" + String(settings.riseMinPct) + ",\"riseCheckMin\":" + String(settings.riseCheckMin);
  j += ",\"noRiseLimit\":" + String(settings.noRiseLimit) + ",\"retryHours\":" + String(settings.retryHours);
  j += ",\"maxPumpSec\":" + String(settings.maxPumpSec) + ",\"maxDaySec\":" + String(settings.maxDaySec);
  j += ",\"flowMlMin\":" + String(settings.flowMlMin);
  j += ",\"dayPumpMs\":" + String(rt.dayPumpMs) + ",\"todayMl\":" + String(rt.dayMl[0]);
  j += ",\"totalMl\":" + String(rt.totalMl) + ",\"failedDoses\":" + String(rt.failedDoses);
  j += ",\"next\":\"" + esc(nextAction()) + "\"";
  j += ",\"autoUpdate\":" + String(settings.autoUpdate ? "true" : "false");
  j += ",\"fwLatest\":\"" + esc(upd.latest) + "\",\"fwAvail\":" + String(upd.available ? "true" : "false");
  j += ",\"fwErr\":\"" + esc(upd.error) + "\",\"fwNotes\":\"" + esc(upd.notes) + "\"";
  j += ",\"tsOn\":" + String(remote.on ? "true" : "false") + ",\"tsKey\":" + String(remote.hasKey ? "true" : "false");
  j += ",\"tsState\":\"" + String(remoteStateName()) + "\",\"tsIp\":\"" + remote.ip + "\",\"tsUrl\":\"" + esc(remote.authUrl) + "\"";
  j += ",\"lastAgo\":" + String(rt.lastWateredMs ? (long)((now - rt.lastWateredMs) / 1000) : -1L);
  j += ",\"soakLeft\":" + String(max(soakLeft, 0L));
  j += ",\"uptime\":" + String(now / 1000);
  j += ",\"rssi\":" + String(WiFi.RSSI());
  j += ",\"ssid\":\"" + esc(net.ssid) + "\",\"ip\":\"" + net.ip + "\"";
  j += ",\"time\":\"" + String(tbuf) + "\",\"fw\":\"" FW_VERSION "\",\"pw\":" + String(webPass.length() ? "true" : "false") + "}";
  sendJson(j);
}

static void handleHistory() {
  String j = "{\"interval\":" + String(HIST_INTERVAL_MS / 1000) + ",\"data\":[";
  int start = (rt.histHead - rt.histCount + HIST_LEN) % HIST_LEN;
  for (int i = 0; i < rt.histCount; i++) {
    if (i) j += ',';
    j += rt.hist[(start + i) % HIST_LEN];
  }
  j += "],\"log\":[";
  for (int i = 0; i < rt.logCount; i++) {  // newest first
    const WaterEvent& e = rt.log[(rt.logHead - 1 - i + LOG_LEN) % LOG_LEN];
    if (i) j += ',';
    j += "{\"t\":" + String(e.t) + ",\"upt\":" + String(e.upt) + ",\"ms\":" + String(e.ms) +
         ",\"manual\":" + String(e.manual) + ",\"before\":" + String(e.pctBefore) +
         ",\"after\":" + String(e.pctAfter) + ",\"res\":" + String(e.result) + "}";
  }
  j += "],\"days\":[";
  for (int i = 0; i < DAYS_LEN; i++) { if (i) j += ','; j += rt.dayMl[i]; }   // [0] = today
  j += "],\"flow\":" + String(settings.flowMlMin);
  j += ",\"uptime\":" + String(millis() / 1000) + "}";
  sendJson(j);
}

static int argInt(const char* k, int def, int lo, int hi) {
  return server.hasArg(k) ? constrain(server.arg(k).toInt(), lo, hi) : def;
}

static void handleSettings() {
  if (server.hasArg("name")) {
    String n = server.arg("name"); n.trim();
    if (n.length()) strlcpy(settings.name, n.c_str(), sizeof(settings.name));
  }
  if (server.hasArg("auto"))  settings.autoWater = server.arg("auto") == "1";
  if (server.hasArg("quiet")) settings.quiet = server.arg("quiet") == "1";
  if (server.hasArg("autoUpdate")) settings.autoUpdate = server.arg("autoUpdate") == "1";
  settings.threshold     = argInt("threshold", settings.threshold, 5, 90);
  settings.doseMs        = argInt("doseMs", settings.doseMs, 500, 60000);
  settings.soakMin       = argInt("soakMin", settings.soakMin, 1, 240);
  settings.maxDoses      = argInt("maxDoses", settings.maxDoses, 1, 24);
  settings.brightness    = argInt("brightness", settings.brightness, 10, 255);
  settings.screenTimeout = argInt("screenTimeout", settings.screenTimeout, 0, 3600);
  settings.quietStart    = argInt("quietStart", settings.quietStart, 0, 23);
  settings.quietEnd      = argInt("quietEnd", settings.quietEnd, 0, 23);
  settings.riseMinPct    = argInt("riseMinPct", settings.riseMinPct, 1, 50);
  settings.riseCheckMin  = argInt("riseCheckMin", settings.riseCheckMin, 1, 120);
  settings.noRiseLimit   = argInt("noRiseLimit", settings.noRiseLimit, 1, 10);
  settings.retryHours    = argInt("retryHours", settings.retryHours, 0, 72);
  settings.maxPumpSec    = argInt("maxPumpSec", settings.maxPumpSec, 1, 60);
  settings.maxDaySec     = argInt("maxDaySec", settings.maxDaySec, 5, 1800);
  settings.flowMlMin     = argInt("flowMlMin", settings.flowMlMin, 50, 5000);
  if (server.hasArg("tz") && server.arg("tz").length())
    strlcpy(settings.tz, server.arg("tz").c_str(), sizeof(settings.tz));
  if (server.hasArg("webpass")) netSetPassword(server.arg("webpass"));
  saveSettings();
  applySettings();
  uiToast("Settings saved");
  sendJson("{\"ok\":true}");
}

static void handleWater() {
  uint32_t ms = server.hasArg("ms") ? server.arg("ms").toInt() : settings.doseMs;
  bool ok = startPump(ms, true);
  if (ok) uiToast("Watering!");
  sendJson(ok ? "{\"ok\":true}" : "{\"ok\":false}");
}

static void handleCalibrate() {
  String w = server.arg("which");
  int r = readRaw();
  if (w == "dry") settings.rawDry = r;
  else if (w == "wet") settings.rawWet = r;
  else if (w == "default") { settings.rawDry = DEFAULT_RAW_DRY; settings.rawWet = DEFAULT_RAW_WET; }
  saveSettings();
  uiToast("Calibrated");
  sendJson("{\"ok\":true,\"raw\":" + String(r) + "}");
}

static void handleScan() {
  if (server.hasArg("refresh")) doScan();   // explicit rescan only (hotspot may blink)
  sendJson(scanJson);
}

static void handleConnect() {
  staSsid = server.arg("ssid");
  staPass = server.arg("pass");

  if (!staSsid.length()) { sendJson("{\"ok\":false}"); return; }
  net.ssid = staSsid;
  net.connectMsg = "connecting";
  lastReason = 0;
  net.mode = NET_CONNECTING;
  portalConnect = true;
  connectStart = millis();
  sendJson("{\"ok\":true}");
  delay(100);
  WiFi.setMinSecurity(WIFI_AUTH_WPA_PSK);   // also accept older WPA routers
  WiFi.begin(staSsid.c_str(), staPass.c_str());
}

static void handleConnStatus() {
  sendJson("{\"state\":\"" + net.connectMsg + "\",\"ip\":\"" +
           (net.mode == NET_ONLINE ? net.ip : String("")) + "\",\"host\":\"" HOSTNAME ".local\"}");
}

static void handleNotFound() {
  Serial.printf("[http] %s (host %s)\n", server.uri().c_str(), server.hostHeader().c_str());
  if (apActive) {  // captive portal: send every unknown request to the setup page
    server.sendHeader("Location", "http://4.3.2.1/", true);
    server.send(302, "text/plain", "");
  } else {
    server.send(404, "text/plain", "Not found");
  }
}

static void setupRoutes() {
  server.on("/", HTTP_GET, G(handleRoot));
  server.on("/api/status", HTTP_GET, G(handleStatus));
  server.on("/api/history", HTTP_GET, G(handleHistory));
  server.on("/api/settings", HTTP_POST, G(handleSettings));
  server.on("/api/water", HTTP_POST, G(handleWater));
  server.on("/api/pump", HTTP_POST, []() {
    if (!authed()) return;   // manual ON (auto-off after 20 s for safety)
    sendJson(startPump(settings.maxPumpSec * 1000UL, true) ? "{\"ok\":true}" : "{\"ok\":false}");
  });
  server.on("/api/test", HTTP_POST, []() {
    if (!authed()) return;   // live test mode on/off (also shown on device)
    bool on = server.arg("on") == "1";
    if (!on) stopPump();
    ui.mode = on ? UM_TEST : UM_NORMAL;
    ui.lastInput = millis();
    if (on) { ui.liveCount = 0; uiWake(); }
    sendJson("{\"ok\":true}");
  });
  server.on("/api/stop", HTTP_POST, G([]() { stopPump(); sendJson("{\"ok\":true}"); }));
  server.on("/api/ack", HTTP_POST, G([]() { ackTank(); uiToast("Tank OK"); sendJson("{\"ok\":true}"); }));
  server.on("/api/calibrate", HTTP_POST, G(handleCalibrate));
  server.on("/api/resetsettings", HTTP_POST, G([]() { resetSettingsToDefaults(); uiToast("Defaults"); sendJson("{\"ok\":true}"); }));
  server.on("/api/remote", HTTP_POST, G([]() {
    sendJson("{\"ok\":true}");
    delay(300);
    String key = server.arg("key"); key.trim();
    remoteConfigure(server.arg("on") == "1", key.length() ? &key : nullptr, server.arg("forget") == "1");
  }));
  server.on("/api/fwcheck", HTTP_POST, G([]() {
    bool ok = updCheck();
    sendJson(String("{\"ok\":") + (ok ? "true" : "false") + ",\"latest\":\"" + esc(upd.latest) + "\",\"avail\":" +
             (upd.available ? "true" : "false") + ",\"err\":\"" + esc(upd.error) + "\"}");
  }));
  server.on("/api/fwinstall", HTTP_POST, G([]() {
    if (!upd.available) { sendJson("{\"ok\":false}"); return; }
    sendJson("{\"ok\":true}");
    delay(300);
    updInstall();
  }));
  server.on("/api/resetstats", HTTP_POST, G([]() { resetStats(); uiToast("Stats cleared"); sendJson("{\"ok\":true}"); }));
  server.on("/api/scan", HTTP_GET, handleScan);
  server.on("/api/connect", HTTP_POST, handleConnect);
  server.on("/api/connstatus", HTTP_GET, handleConnStatus);
  server.on("/api/wifireset", HTTP_POST, G([]() { sendJson("{\"ok\":true}"); delay(300); resetWifi(); }));
  server.on("/api/factory", HTTP_POST, G([]() { sendJson("{\"ok\":true}"); delay(300); factoryReset(); }));
  server.on("/update", HTTP_POST,
    []() {
      if (!authed()) return;
      bool ok = !Update.hasError();
      server.send(200, "text/plain", ok ? "OK" : "FAIL");
      if (ok) { uiMessage("Updated!", "restarting...", 0x07E0); delay(800); ESP.restart(); }
    },
    []() {
      HTTPUpload& up = server.upload();
      if (up.status == UPLOAD_FILE_START) uploadOK = !webPass.length() || server.authenticate("admin", webPass.c_str());
      if (!uploadOK) return;
      if (up.status == UPLOAD_FILE_START) {
        stopPump();
        uiMessage("Updating...", "do not unplug", 0xFFE0);
        Update.begin(UPDATE_SIZE_UNKNOWN);
      } else if (up.status == UPLOAD_FILE_WRITE) {
        Update.write(up.buf, up.currentSize);
      } else if (up.status == UPLOAD_FILE_END) {
        Update.end(true);
      }
    });
  server.onNotFound(handleNotFound);
}

// ---------------- public ----------------
void netBegin() {
  WiFi.persistent(false);
  WiFi.setHostname(HOSTNAME);
  WiFi.mode(WIFI_STA);
  uint8_t mac[6];
  WiFi.macAddress(mac);
  char ap[24];
  uint64_t chip = ESP.getEfuseMac();  // factory MAC, always valid
  snprintf(ap, sizeof(ap), "PlantPal-%02X%02X", (uint8_t)(chip >> 32), (uint8_t)(chip >> 40));
  net.apName = ap;

  Preferences p;
  p.begin("wifi", true);
  staSsid = p.getString("ssid", "");
  staPass = p.getString("pass", "");
  bool offline = p.getBool("offline", false);
  { Preferences pr; pr.begin("plant", true); webPass = pr.getString("webpass", ""); pr.end(); }
  Serial.printf("[wifi] boot: saved wifi=%s, no-wifi mode=%d, password=%d\n", staSsid.length() ? staSsid.c_str() : "(none)", offline, webPass.length() > 0);
  p.end();

  WiFi.onEvent([](WiFiEvent_t e, WiFiEventInfo_t) {
    if (e == ARDUINO_EVENT_WIFI_AP_STACONNECTED) Serial.println("[wifi] phone joined hotspot");
    if (e == ARDUINO_EVENT_WIFI_AP_STAIPASSIGNED) Serial.println("[wifi] phone got IP address");
    if (e == ARDUINO_EVENT_WIFI_AP_STADISCONNECTED) Serial.println("[wifi] phone left hotspot");
  });
  WiFi.onEvent([](WiFiEvent_t e, WiFiEventInfo_t info) {
    lastReason = info.wifi_sta_disconnected.reason;
    Serial.printf("[wifi] home WiFi disconnected, reason %d\n", lastReason);
  }, ARDUINO_EVENT_WIFI_STA_DISCONNECTED);
  WiFi.onEvent([](WiFiEvent_t, WiFiEventInfo_t i) { Serial.printf("[wifi] joined home WiFi (channel %d), waiting for IP...\n", i.wifi_sta_connected.channel); }, ARDUINO_EVENT_WIFI_STA_CONNECTED);
  WiFi.onEvent([](WiFiEvent_t, WiFiEventInfo_t) { Serial.printf("[wifi] got IP %s\n", WiFi.localIP().toString().c_str()); }, ARDUINO_EVENT_WIFI_STA_GOT_IP);

  setupRoutes();
  if (staSsid.length()) {
    net.ssid = staSsid;
    net.mode = NET_CONNECTING;
    WiFi.setAutoReconnect(true);
    WiFi.begin(staSsid.c_str(), staPass.c_str());
    connectStart = lastRetry = millis();
  } else if (offline) {
    WiFi.mode(WIFI_OFF);          // user chose to use it without WiFi
    net.mode = NET_OFFLINE;
  } else {
    startPortal();
  }
  server.begin();
}

void netLoop() {
  uint32_t now = millis();
  static uint32_t lastBeat = 0;
  if (now - lastBeat > 5000) {
    lastBeat = now;
    Serial.printf("[net] mode=%d ap=%d apIP=%s clients=%d heap=%u\n", net.mode, apActive,
                  WiFi.softAPIP().toString().c_str(), WiFi.softAPgetStationNum(), ESP.getFreeHeap());
  }
  if (apActive) {
    dns.processNextRequest();
    net.portalClients = WiFi.softAPgetStationNum();
  }
  server.handleClient();
  remoteLoop();

  bool up = WiFi.status() == WL_CONNECTED;
  switch (net.mode) {
    case NET_CONNECTING:
      if (up) onConnected();
      else if (millis() - connectStart > 40000) {   // millis(): connectStart may be set after "now"
        if (portalConnect) {  // wrong password / out of range
          portalConnect = false;
          // 2,15,202,204 = wrong password; 201 = network not found (or 5 GHz only)
          bool notFound = lastReason == 201;
          bool badPass = lastReason == 2 || lastReason == 15 || lastReason == 202 || lastReason == 204;
          net.connectMsg = notFound ? "notfound" : badPass ? "badpass" : "fail";
          Serial.printf("[wifi] connect to %s failed (%s, reason %d)\n", staSsid.c_str(), net.connectMsg.c_str(), lastReason);
          net.mode = NET_SETUP;
          WiFi.disconnect(false);
        } else {
          net.mode = NET_OFFLINE;  // keep working standalone, retry in background
          lastRetry = now;
        }
      }
      break;
    case NET_ONLINE:
      if (!up) { net.mode = NET_OFFLINE; lastRetry = now; }
      else net.rssi = WiFi.RSSI();
      if (!net.timeSynced && time(nullptr) > 1700000000) net.timeSynced = true;
      break;
    case NET_OFFLINE:
      if (up) onConnected();
      else if (staSsid.length() && now - lastRetry > 30000) {
        lastRetry = now;
        WiFi.disconnect(false);
        WiFi.begin(staSsid.c_str(), staPass.c_str());
      }
      break;
    case NET_SETUP:
      if (up && staSsid.length()) { portalConnect = true; onConnected(); }  // connected late: still a success
      break;
  }

  if (apStopAt && now > apStopAt) { apStopAt = 0; stopPortal(); }
}

void netSkipSetup() {
  Preferences p;
  p.begin("wifi", false);
  p.putBool("offline", true);
  p.end();
  stopPortal();
  WiFi.mode(WIFI_OFF);
  net.mode = NET_OFFLINE;
  net.ssid = "";
}
