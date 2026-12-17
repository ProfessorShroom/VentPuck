// Copyright © Charlie Howard 2026 All rights reserved
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <string>
#include "dtc.h"

static int failures = 0;

static void expectCodes(const char* reply, const char* want) {
  DtcList list;
  dtcParse(reply, &list);
  std::string got;
  for (int i = 0; i < list.count; i++) {
    if (i) got += " ";
    got += list.codes[i];
  }
  if (got != want) {
    printf("FAIL codes \"%s\": got \"%s\", expected \"%s\"\n", reply, got.c_str(), want);
    failures++;
  }
}

static void expectPending(const char* stored, const char* pending, const char* want) {
  DtcList known, list;
  dtcParse(stored, &known);
  dtcParse(pending, &list, DTC_PENDING);
  dtcRemove(&list, known);
  std::string got;
  for (int i = 0; i < list.count; i++) {
    if (i) got += " ";
    got += list.codes[i];
  }
  if (got != want) {
    printf("FAIL pending \"%s\": got \"%s\", expected \"%s\"\n", pending, got.c_str(), want);
    failures++;
  }
}

static void expectStatus(const char* reply, bool wantOk, bool wantLight, int wantCount) {
  bool light;
  int count;
  bool ok = dtcStatusParse(reply, &light, &count);
  if (ok != wantOk || light != wantLight || count != wantCount) {
    printf("FAIL status \"%s\": got %d %d %d\n", reply, ok, light, count);
    failures++;
  }
}

static void expectClear(bool read, float kph, DtcClearCheck want) {
  DtcClearCheck got = dtcClearCheck(read, kph);
  if (got != want) {
    printf("FAIL clear read=%d kph=%.1f: got %d, expected %d\n", read, kph, got, want);
    failures++;
  }
}

static std::string manyCodes(int count) {
  char part[16];
  snprintf(part, sizeof part, "43%02X", count);
  std::string hex = part;
  for (int i = 1; i <= count; i++) {
    snprintf(part, sizeof part, "01%02X", i);
    hex += part;
  }
  snprintf(part, sizeof part, "%03X", (int)hex.size() / 2);
  std::string reply = part;
  size_t at = 0;
  for (int line = 0; at < hex.size(); line++) {
    size_t n = line == 0 ? 12 : 14;
    snprintf(part, sizeof part, "|%X:", line % 16);
    reply += part + hex.substr(at, n);
    at += n;
  }
  return reply;
}

int main() {
  expectCodes("4300", "");
  expectCodes("NO DATA", "");
  expectCodes("43010301", "P0301");
  expectCodes("430203010420", "P0301 P0420");
  expectCodes("43010301|43010301", "P0301");
  expectCodes("008|0:430303010420|1:C1000000000000", "P0301 P0420 U0100");

  expectCodes("43000000000000", "");
  expectCodes("43013300000000", "P0133");
  expectCodes("43004403010000", "P0044 P0301");
  expectCodes("43013301710300|43042000000000", "P0133 P0171 P0300 P0420");

  expectPending("4300", "4700", "");
  expectPending("4300", "47010301", "P0301");
  expectPending("43010301", "470203010420", "P0420");
  expectPending("4300", "43010301", "");
  expectPending("43000000000000", "47013300000000", "P0133");
  expectPending("4300", "008|0:470303010420|1:C1000000000000", "P0301 P0420 U0100");
  expectCodes("47010301", "");

  expectStatus("410100076500", true, false, 0);
  expectStatus("410182076500", true, true, 2);
  expectStatus("410103076500|410181000000", true, true, 4);
  expectStatus("410100410183", true, false, 0);
  expectStatus("NO DATA", false, false, 0);
  expectStatus("4101", false, false, 0);

  for (int count : {9, 14, 31}) {
    DtcList list;
    dtcParse(manyCodes(count).c_str(), &list);
    if (list.count != count) {
      printf("FAIL %d codes: got %d\n", count, list.count);
      failures++;
    }
  }

  expectClear(true, 0.0f, DTC_CLEAR_OK);
  expectClear(true, 3.0f, DTC_CLEAR_OK);
  expectClear(true, 4.0f, DTC_CLEAR_MOVING);
  expectClear(true, 110.0f, DTC_CLEAR_MOVING);
  expectClear(false, 0.0f, DTC_CLEAR_NO_SPEED);
  expectClear(true, NAN, DTC_CLEAR_NO_SPEED);

  if (failures) {
    printf("%d test(s) failed\n", failures);
    return 1;
  }
  printf("All fault code tests passed\n");
  return 0;
}
