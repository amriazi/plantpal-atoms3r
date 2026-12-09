#pragma once
#include <Arduino.h>
// Firmware updates from the project's GitHub Pages site (HTTPS, certificate checked)
#define UPDATE_BASE "https://amriazi.github.io/plantpal-atoms3r/"
struct UpdateState {
  String latest;          // newest version on the site ("" = not checked yet)
  String notes;
  bool available = false; // latest is newer than this firmware
  String error;           // last check/install error
  uint32_t lastCheck = 0; // millis
  bool busy = false;
};
extern UpdateState upd;
bool updCheck();          // fetch latest.json; true on success
void updInstall();        // download + flash + restart (blocks; shows progress)
void updLoop();           // automatic daily check / install
void updMarkHealthy();    // keep the new firmware (cancel rollback) once it runs fine
