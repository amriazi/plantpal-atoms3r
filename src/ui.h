#pragma once
#include <Arduino.h>

void uiBegin();
void uiSplash();
void uiLoop();
void uiNextScreen();
void uiSetScreen(int i);
void uiScreenshot();       // dumps the screen over USB serial (for the manual)
void uiDemoSetup(int step);
void uiDemoPct(int pct);    // -1 = off; 0..100 = show this moisture; 200 = show watering (display only) // 0 = off, 1/2 = show WiFi setup step (screenshots)
void uiShowNetwork();
void uiSetHold(uint32_t ms);
void uiToast(const char* text, uint32_t ms = 1800);
void uiMessage(const char* title, const char* sub, uint16_t color);
bool uiIsAsleep();
void uiWake();
void uiApplyBrightness();
