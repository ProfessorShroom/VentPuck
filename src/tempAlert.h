// Copyright © Charlie Howard 2026 All rights reserved
#pragma once
#include <stdint.h>

const float TEMP_ALERT_RESET_C = 5.0f;
const uint32_t TEMP_ALERT_HOLD_MS = 2000;

struct TempAlert {
  bool showing = false;
  bool cleared = false;
  float clearedAt = 0.0f;
  bool timing = false;
  uint32_t overSince = 0;
};

bool tempAlertUpdate(TempAlert& alert, float celsius, int limit, uint32_t now);
void tempAlertClear(TempAlert& alert, float celsius);
