// Copyright © Charlie Howard 2026 All rights reserved
#pragma once

const int DTC_MAX = 32;

struct DtcList {
  int count;
  char codes[DTC_MAX][6];
};

enum DtcClearCheck { DTC_CLEAR_OK, DTC_CLEAR_MOVING, DTC_CLEAR_NO_SPEED };

DtcClearCheck dtcClearCheck(bool speedRead, float kph);

const int DTC_STORED = 0x43;
const int DTC_PENDING = 0x47;

void dtcParse(const char* reply, DtcList* out, int service = DTC_STORED);
void dtcRemove(DtcList* list, const DtcList& known);
bool dtcStatusParse(const char* reply, bool* light, int* count);
