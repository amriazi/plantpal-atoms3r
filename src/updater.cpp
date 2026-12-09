#include <M5Unified.h>
#include <WiFi.h>
#include "esp_http_client.h"
#include "esp_https_ota.h"
#include "esp_crt_bundle.h"
#include "esp_ota_ops.h"
#include "state.h"
#include "ui.h"
#include "updater.h"

UpdateState upd;

// Arduino core: don't accept a new firmware automatically; updMarkHealthy() does it
// after it has run for a while. If it crashes before that, the old one comes back.
extern "C" bool verifyRollbackLater() { return true; }

void updMarkHealthy() {
  static bool done = false;
  if (done || millis() < 60000) return;
  done = true;
  const esp_partition_t* p = esp_ota_get_running_partition();
  esp_ota_img_states_t st;
  if (esp_ota_get_state_partition(p, &st) == ESP_OK && st == ESP_OTA_IMG_PENDING_VERIFY) {
    esp_ota_mark_app_valid_cancel_rollback();
    Serial.println("[ota] new firmware runs fine, keeping it");
  }
}

// "1.2.10" > "1.2.9"; "1.3.0" > "1.3.0-dev"
static int cmpVer(const String& a, const String& b) {
  int ia = 0, ib = 0;
  for (int k = 0; k < 3; k++) {
    long x = a.substring(ia).toInt(), y = b.substring(ib).toInt();
    if (x != y) return x < y ? -1 : 1;
    ia = a.indexOf('.', ia); ib = b.indexOf('.', ib);
    if (ia < 0 || ib < 0) break;
    ia++; ib++;
  }
  bool pa = a.indexOf('-') >= 0, pb = b.indexOf('-') >= 0;   // pre-release is older
  return pa == pb ? 0 : pa ? -1 : 1;
}

static String jsonStr(const String& j, const char* key) {
  int k = j.indexOf(String("\"") + key + "\"");
  if (k < 0) return "";
  int q1 = j.indexOf('"', j.indexOf(':', k) + 1), q2 = j.indexOf('"', q1 + 1);
  return q1 < 0 || q2 < 0 ? "" : j.substring(q1 + 1, q2);
}

bool updCheck() {
  upd.lastCheck = millis();
  if (WiFi.status() != WL_CONNECTED) { upd.error = "no WiFi"; return false; }
  esp_http_client_config_t c = {};
  c.url = UPDATE_BASE "latest.json";
  c.crt_bundle_attach = esp_crt_bundle_attach;
  c.timeout_ms = 10000;
  esp_http_client_handle_t h = esp_http_client_init(&c);
  String body;
  bool ok = false;
  if (esp_http_client_open(h, 0) == ESP_OK) {
    esp_http_client_fetch_headers(h);
    int status = esp_http_client_get_status_code(h);
    char buf[256]; int n;
    while (body.length() < 2048 && (n = esp_http_client_read(h, buf, sizeof(buf))) > 0) body.concat(buf, n);
    ok = status == 200;
    if (!ok) upd.error = "server said " + String(status);
  } else upd.error = "cannot reach update server";
  esp_http_client_cleanup(h);
  if (!ok) { Serial.printf("[ota] check failed: %s\n", upd.error.c_str()); return false; }
  String v = jsonStr(body, "version");
  if (!v.length()) { upd.error = "bad latest.json"; return false; }
  upd.latest = v;
  upd.notes = jsonStr(body, "notes");
  upd.available = cmpVer(v, FW_VERSION) > 0;
  upd.error = "";
  Serial.printf("[ota] this %s, latest %s -> %s\n", FW_VERSION, v.c_str(), upd.available ? "UPDATE AVAILABLE" : "up to date");
  return true;
}

static void progress(int pct, const char* msg) {
  M5.Display.setBrightness(settings.brightness);
  M5.Display.fillScreen(0x0841);
  M5.Display.setTextDatum(middle_center);
  M5.Display.setFont(&fonts::Font2);
  M5.Display.setTextColor(TFT_WHITE);
  M5.Display.drawString("Updating", 64, 30);
  M5.Display.setTextColor(0x8C71);
  M5.Display.drawString(msg, 64, 52);
  M5.Display.drawRect(14, 70, 100, 12, 0x8C71);
  if (pct > 0) M5.Display.fillRect(16, 72, 96 * pct / 100, 8, 0x3EF2);
  M5.Display.setTextColor(TFT_WHITE);
  M5.Display.drawString(String(max(pct, 0)) + "%", 64, 98);
  M5.Display.setFont(&fonts::Font0);
  M5.Display.setTextColor(0x8C71);
  M5.Display.drawString("don't unplug", 64, 118);
}

void updInstall() {
  if (upd.busy) return;
  upd.busy = true;
  stopPump();
  Serial.printf("[ota] installing %s\n", upd.latest.c_str());
  progress(0, upd.latest.length() ? ("to " + upd.latest).c_str() : "");
  esp_http_client_config_t c = {};
  c.url = UPDATE_BASE "firmware.bin";
  c.crt_bundle_attach = esp_crt_bundle_attach;
  c.timeout_ms = 15000;
  c.keep_alive_enable = true;
  esp_https_ota_config_t oc = {};
  oc.http_config = &c;
  esp_https_ota_handle_t h = nullptr;
  esp_err_t err = esp_https_ota_begin(&oc, &h);
  int lastPct = -1;
  while (err == ESP_OK) {
    err = esp_https_ota_perform(h);
    if (err != ESP_ERR_HTTPS_OTA_IN_PROGRESS) break;
    int size = esp_https_ota_get_image_size(h), got = esp_https_ota_get_image_len_read(h);
    int pct = size > 0 ? (int)(100LL * got / size) : 0;
    if (pct != lastPct) { lastPct = pct; progress(pct, ("to " + upd.latest).c_str()); }
    err = ESP_OK;
  }
  if (err == ESP_OK && h && esp_https_ota_is_complete_data_received(h)) err = esp_https_ota_finish(h);
  else if (h) { esp_https_ota_abort(h); if (err == ESP_OK) err = ESP_FAIL; }
  if (err == ESP_OK) {
    Serial.println("[ota] done, restarting");
    progress(100, "done! restarting");
    delay(1500);
    ESP.restart();
  }
  upd.error = String("update failed: ") + esp_err_to_name(err);
  Serial.printf("[ota] %s\n", upd.error.c_str());
  uiMessage("Update failed", "still on old version", TFT_RED);
  delay(2500);
  upd.busy = false;
}

void updLoop() {
  updMarkHealthy();
  if (net.mode != NET_ONLINE || upd.busy) return;
  // first check 2 min after going online, then once a day
  static uint32_t onlineSince = 0;
  if (!onlineSince) onlineSince = millis();
  bool due = upd.lastCheck == 0 ? millis() - onlineSince > 120000 : millis() - upd.lastCheck > 86400000UL;
  if (!due) return;
  if (updCheck() && upd.available && settings.autoUpdate && !rt.pumping && ui.mode == UM_NORMAL) updInstall();
}
