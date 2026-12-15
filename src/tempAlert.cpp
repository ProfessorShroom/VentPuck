// Copyright © Charlie Howard 2026 All rights reserved
#include "tempAlert.h"
#include <math.h>

bool tempAlertUpdate(TempAlert& alert, float celsius, int limit, uint32_t now) {
  if (limit <= 0 || celsius <= limit - TEMP_ALERT_RESET_C) {
    alert = TempAlert();
    return false;
  }
  if (isnan(celsius)) {
    alert.showing = false;
    alert.timing = false;
    return false;
  }
  if (celsius < limit || (alert.cleared && celsius < alert.clearedAt + TEMP_ALERT_RESET_C)) {
    alert.timing = false;
    return alert.showing;
  }
  if (alert.showing) return true;
  if (!alert.timing) {
    alert.timing = true;
    alert.overSince = now;
  }
  if (now - alert.overSince >= TEMP_ALERT_HOLD_MS) {
    alert.showing = true;
    alert.cleared = false;
    alert.timing = false;
  }
  return alert.showing;
}

void tempAlertClear(TempAlert& alert, float celsius) {
  alert.showing = false;
  alert.cleared = true;
  alert.timing = false;
  alert.clearedAt = celsius;
}
