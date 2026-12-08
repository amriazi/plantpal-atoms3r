#include <M5Unified.h>
#include <WiFi.h>
#include <Preferences.h>
#include "microlink.h"
#include "state.h"
#include "remote.h"
#include "ui.h"

RemoteState remote;
static microlink_t* ml = nullptr;
static String authKey;
static bool started = false;
static uint32_t lastPoll = 0;

static const char* NAMES[] = {"off", "waiting for WiFi", "connecting", "registering", "connected",
                              "reconnecting", "error", "key rejected", "needs login"};

const char* remoteStateName() {
  if (!remote.on) return "off";
  if (!started) return "waiting for WiFi";
  return remote.state >= 0 && remote.state <= ML_STATE_NEEDS_LOGIN ? NAMES[remote.state] : "?";
}
bool remoteConnected() { return started && remote.state == ML_STATE_CONNECTED; }

void remoteBegin() {
  Preferences p;
  p.begin("ts", false);
  remote.on = p.getBool("on", false);
  authKey = p.getString("key", "");
  bool forget = p.getBool("forget", false);
  if (forget) p.putBool("forget", false);
  p.end();
  remote.hasKey = authKey.length() > 0;
  if (forget) {
    microlink_factory_reset();   // new device identity on next login
    Serial.println("[ts] forgot Tailscale identity");
  }
  Serial.printf("[ts] remote access %s, auth key %s\n", remote.on ? "ON" : "off", remote.hasKey ? "set" : "none (login link)");
}

void remoteConfigure(bool on, const String* key, bool forget) {
  Preferences p;
  p.begin("ts", false);
  p.putBool("on", on);
  if (key) p.putString("key", *key);
  if (forget) { p.putBool("forget", true); p.remove("key"); }
  p.end();
  uiMessage("Remote access", "restarting...", TFT_CYAN);
  delay(800);
  ESP.restart();   // MicroLink is set up once per boot
}

void remoteLoop() {
  if (!remote.on) return;
  if (!started) {
    if (net.mode != NET_ONLINE || WiFi.status() != WL_CONNECTED) return;
    microlink_config_t cfg = {};
    cfg.auth_key = authKey.length() ? authKey.c_str() : nullptr;
    cfg.device_name = HOSTNAME;
    cfg.enable_derp = true;
    cfg.enable_stun = true;
    cfg.enable_disco = true;
    cfg.max_peers = CONFIG_ML_MAX_PEERS;
    Serial.printf("[ts] starting Tailscale (heap %u, psram %u)\n", ESP.getFreeHeap(), ESP.getFreePsram());
    ml = microlink_init(&cfg);
    if (!ml) { Serial.println("[ts] init failed"); remote.on = false; return; }
    if (microlink_start(ml) != ESP_OK) { Serial.println("[ts] start failed"); return; }
    started = true;
  }
  if (millis() - lastPoll < 1000) return;
  lastPoll = millis();
  int st = microlink_get_state(ml);
  if (st != remote.state) {
    remote.state = st;
    Serial.printf("[ts] state: %s\n", remoteStateName());
    if (st == ML_STATE_CONNECTED) uiToast("Tailscale OK", 3000);
  }
  uint32_t ip = microlink_get_vpn_ip(ml);
  if (ip) {
    char b[16]; microlink_ip_to_str(ip, b);
    if (remote.ip != b) { remote.ip = b; Serial.printf("[ts] tailnet IP %s\n", b); }
  }
  if (st == ML_STATE_NEEDS_LOGIN) {
    char url[MICROLINK_AUTH_URL_MAX];
    if (microlink_get_auth_url(ml, url, sizeof(url)) == ESP_OK && remote.authUrl != url) {
      remote.authUrl = url;
      Serial.printf("[ts] approve this device: %s\n", url);
      uiShowNetwork();
    }
  } else if (st == ML_STATE_CONNECTED) remote.authUrl = "";
}
