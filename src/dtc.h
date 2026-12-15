// Copyright © Charlie Howard 2026 All rights reserved
#pragma once

const int DTC_MAX = 32;

struct DtcList {
  int count;
  char codes[DTC_MAX][6];
};

enum DtcClearCheck { DTC_CLEAR_OK, DTC_CLEAR_MOVING, DTC_CLEAR_NO_SPEED };

DtcClearCheck dtcClearCheck(bool speedRead, float kph);

void dtcParse(const char* reply, DtcList* out);
