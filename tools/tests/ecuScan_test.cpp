// Copyright © Charlie Howard 2026 All rights reserved
#include <stdio.h>
#include <string.h>
#include "ecuScan.h"

static int failures = 0;

static void expectReply(const char* request, const char* reply, EcuReply want) {
  EcuReply got = ecuScanReply(request, reply);
  if (got != want) {
    printf("FAIL %s \"%s\": got %d, expected %d\n", request, reply, got, want);
    failures++;
  }
}

static void expectRequest(int block, int id, const char* want) {
  char got[16];
  ecuScanRequest(ECU_SCAN_BLOCKS[block], id, got, sizeof got);
  if (strcmp(got, want) != 0) {
    printf("FAIL request: got %s, expected %s\n", got, want);
    failures++;
  }
}

static void expectOil(const char* reply, bool want, float celsius) {
  float got = 0.0f;
  bool ok = ecuKwpOil(reply, got);
  if (ok != want || (ok && got != celsius)) {
    printf("FAIL oil \"%s\": got %d %.2f, expected %d %.2f\n", reply, ok, got, want, celsius);
    failures++;
  }
}

int main() {
  expectOil("61566E", true, 34.5f);
  expectOil("61566F", true, 35.25f);
  expectOil("BUS INIT: OK|6156BC", true, 93.0f);
  expectOil("615600", false, 0.0f);
  expectOil("6156FF", false, 0.0f);
  expectOil("6156", false, 0.0f);
  expectOil("61556A", false, 0.0f);
  expectOil("7F2112", false, 0.0f);
  expectOil("NO DATA", false, 0.0f);
  expectOil("61 [TIMEOUT]", false, 0.0f);

  expectReply("224402", "6244026E", ECU_VALUE);
  expectReply("224402", "612F10462 44026E", ECU_VALUE);
  expectReply("1A80", "BUS INIT: OK|5A8000112233", ECU_VALUE);
  expectReply("2105", "7F2131", ECU_REJECTED);
  expectReply("2105", "7F 21 12", ECU_REJECTED);
  expectReply("2105", "7F2111", ECU_NO_SERVICE);
  expectReply("1A80", "612F1037F1A11", ECU_NO_SERVICE);
  expectReply("2105", "NO DATA", ECU_NONE);
  expectReply("2105", "BUS INIT: ...ERROR", ECU_NONE);
  expectReply("2105", "61 [TIMEOUT]", ECU_NONE);
  expectReply("2105", "WRITE FAILED", ECU_NONE);
  expectReply("2105", "?", ECU_NONE);
  expectReply("2105", "", ECU_NONE);
  expectReply("2105", "6106AA", ECU_OTHER);

  expectRequest(0, 0x80, "1A80");
  expectRequest(1, 0x05, "2105");
  expectRequest(2, 0x4402, "224402");

  if (!ecuScanSkip(0x1A, 0x90) || !ecuScanSkip(0x1A, 0x86) || ecuScanSkip(0x21, 0x90) || ecuScanSkip(0x21, 0x86) || ecuScanSkip(0x1A, 0x80)) {
    printf("FAIL the wrong requests are skipped\n");
    failures++;
  }
  for (int i = 0; i < ECU_SCAN_BLOCK_COUNT; i++) {
    unsigned char s = ECU_SCAN_BLOCKS[i].service;
    if (s != 0x1A && s != 0x21 && s != 0x22) {
      printf("FAIL service %02X isn't a read\n", s);
      failures++;
    }
  }
  if (ecuScanTotal() != 32 + 256 + 256) {
    printf("FAIL total: got %d\n", ecuScanTotal());
    failures++;
  }

  if (failures) {
    printf("%d test(s) failed\n", failures);
    return 1;
  }
  printf("All engine scan tests passed\n");
  return 0;
}
