#pragma once
#include <Arduino.h>
#include <time.h>

#define FW_VERSION "1.3.0"
#define HOSTNAME   "plantpal"

// U101 on AtomS3R Grove port (swap if pump/sensor don't respond)
constexpr int SENSOR_PIN = 1;
constexpr int PUMP_PIN   = 2;

constexpr int      HIST_LEN         = 144;                // 24 h of history
constexpr uint32_t HIST_INTERVAL_MS = 10UL * 60 * 1000;   // one point every 10 min
constexpr int      LOG_LEN          = 20;

struct Settings {
  char name[24];
  bool autoWater;
  int  threshold;      // % - water below this
  int  doseMs;         // pump time per dose
  int  soakMin;        // wait after a dose before checking again
  int  maxDoses;       // max automatic doses per day
  int  brightness;     // 10..255
  int  screenTimeout;  // seconds, 0 = never
  bool quiet;          // no auto watering during quiet hours
  int  quietStart, quietEnd;
  char tz[48];         // POSIX TZ string
  int  rawDry, rawWet; // sensor calibration
  // added in 1.1 (appended so older saved settings still load)
  int  riseMinPct;     // a dose must raise moisture at least this much
  int  riseCheckMin;   // check the rise this long after a dose
  int  noRiseLimit;    // doses in a row without rise -> lock pump
  int  retryHours;     // while locked: try one dose every N hours (0 = never)
  int  maxPumpSec;     // longest single pump run
  int  maxDaySec;      // total pump time per day
  int  flowMlMin;      // pump flow, ml per minute
  // added in 1.3
  bool autoUpdate;     // install new firmware from GitHub automatically
};
constexpr int DEFAULT_RAW_DRY = 2084, DEFAULT_RAW_WET = 1604;
constexpr int DAYS_LEN = 14;

enum Mood { MOOD_HAPPY, MOOD_OK, MOOD_THIRSTY, MOOD_SOAKED, MOOD_WATERING, MOOD_WORRIED };

// result: 0 = checking, 1 = soil got wetter (counted), 2 = no rise (not counted),
//         3 = test run (not counted), 4 = not checked, soil already wet (counted)
enum DoseResult : uint8_t { DR_CHECKING, DR_OK, DR_NORISE, DR_TEST, DR_UNCHECKED };
struct WaterEvent { uint32_t t; uint32_t upt; uint16_t ms; uint8_t manual; uint8_t pctBefore; uint8_t result; uint8_t pctAfter; };

struct Runtime {
  int raw = 0, pct = 0;
  bool pumping = false, pumpManual = false;
  uint32_t pumpStart = 0, pumpDur = 0, lastDoseEnd = 0, lastWateredMs = 0;
  int dosesToday = 0, autoDosesToday = 0, lastYday = -1;
  uint32_t dayStartMs = 0;
  uint32_t totalDoses = 0, totalPumpMs = 0;
  bool tankWarning = false, riseCheckPending = false, sensorOk = true;
  int noRiseCount = 0, pctBeforeDose = 0;
  uint8_t hist[HIST_LEN]; int histCount = 0, histHead = 0;
  WaterEvent log[LOG_LEN]; int logCount = 0, logHead = 0;
  uint32_t dayPumpMs = 0, lockedAt = 0;
  uint32_t totalMl = 0, failedDoses = 0;   // counted (effective) water, doses with no rise
  uint32_t pendingMl = 0; int pendingLog = -1;
  uint32_t dayMl[DAYS_LEN] = {0};   // [0] = today
};

enum NetMode { NET_OFFLINE, NET_SETUP, NET_CONNECTING, NET_ONLINE };

struct NetState {
  NetMode mode = NET_OFFLINE;
  bool portal = false;        // setup hotspot active
  int portalClients = 0;
  bool timeSynced = false;
  int rssi = 0;
  String ip, apName, ssid;
  String connectMsg = "idle"; // idle | connecting | ok | fail
};

// On-device menu / test mode
enum UiMode { UM_NORMAL, UM_MENU, UM_TEST };
constexpr int MENU_COUNT = 9;
constexpr int LIVE_LEN = 100;   // live sensor samples for test mode (~25 s)
struct UiState {
  UiMode mode = UM_NORMAL;
  int item = 0;
  uint32_t lastInput = 0;
  int16_t live[LIVE_LEN]; int liveCount = 0, liveHead = 0;
};
extern UiState ui;
String menuLabel(int i);

extern Settings settings;
extern Runtime  rt;
extern NetState net;

void saveSettings();
void applySettings();
void factoryReset();
void resetWifi();
bool startPump(uint32_t ms, bool manual);
void stopPump();
void ackTank();
String nextAction();
uint32_t toMl(uint32_t ms);
void resetSettingsToDefaults();
void resetStats();
int  readRaw();
Mood currentMood();
const char* moodKey(Mood m);
const char* moodText(Mood m);
