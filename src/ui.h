#pragma once
#include <Arduino.h>

void uiBegin();
void uiSplash();
void uiLoop();
void uiNextScreen();
void uiShowNetwork();
void uiSetHold(uint32_t ms);
void uiToast(const char* text, uint32_t ms = 1800);
void uiMessage(const char* title, const char* sub, uint16_t color);
bool uiIsAsleep();
void uiWake();
void uiApplyBrightness();
