#pragma once
#include <Arduino.h>

bool cameraActive();
uint32_t cameraStart(uint32_t now);
bool cameraFrame(uint32_t session, const char* hex, size_t length, uint32_t now);
bool cameraStop(uint32_t session);
bool cameraExpired(uint32_t now);
void cameraClear();
void cameraRender();
