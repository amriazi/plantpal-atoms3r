#pragma once
#include <Arduino.h>
// Remote access over Tailscale (MicroLink runs on the device itself)
struct RemoteState {
  bool on = false;          // user enabled it
  bool hasKey = false;      // an auth key is saved
  int state = 0;            // microlink_state_t
  String ip;                // tailnet IP (100.x.y.z) once connected
  String authUrl;           // login link when the device still has to be approved
};
extern RemoteState remote;
void remoteBegin();
void remoteLoop();           // call often; starts Tailscale once home WiFi is up
void remoteConfigure(bool on, const String* key, bool forget);  // saves, then restarts
const char* remoteStateName();
bool remoteConnected();
