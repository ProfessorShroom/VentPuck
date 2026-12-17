// Copyright © Charlie Howard 2026 All rights reserved
#include "ecuScan.h"
#include <ctype.h>
#include <stdio.h>
#include <string.h>

const EcuScanBlock ECU_SCAN_BLOCKS[] = {
    {"identification", 0x1A, 1, 0x80, 0x9F},
    {"local values", 0x21, 1, 0x00, 0xFF},
    {"common values", 0x22, 2, 0x4400, 0x44FF},
};
const int ECU_SCAN_BLOCK_COUNT = sizeof ECU_SCAN_BLOCKS / sizeof ECU_SCAN_BLOCKS[0];

static const int VIN_ID = 0x90;
static const int VIN_PARTS_ID = 0x86;

int ecuScanTotal() {
  int total = 0;
  for (const EcuScanBlock& b : ECU_SCAN_BLOCKS) total += b.last - b.first + 1;
  return total;
}

bool ecuScanSkip(unsigned char service, int id) { return service == 0x1A && (id == VIN_ID || id == VIN_PARTS_ID); }

void ecuScanRequest(const EcuScanBlock& block, int id, char* out, size_t n) {
  snprintf(out, n, "%02X%0*X", block.service, block.idBytes * 2, id);
}

EcuReply ecuScanReply(const char* request, const char* reply) {
  static const char* const FAILED[] = {"NODATA", "UNABLE", "ERROR", "TIMEOUT", "FAILED", "STOPPED", "?"};
  char text[512];
  size_t len = 0;
  for (const char* p = reply; *p && len < sizeof text - 1; p++) {
    if (*p != ' ') text[len++] = (char)toupper((unsigned char)*p);
  }
  text[len] = 0;

  unsigned service = 0;
  if (sscanf(request, "%2x", &service) != 1) return ECU_NONE;
  char want[16];
  snprintf(want, sizeof want, "%02X%s", service + 0x40, request + 2);
  if (strstr(text, want)) return ECU_VALUE;
  snprintf(want, sizeof want, "7F%02X", service);
  const char* refused = strstr(text, want);
  if (refused) return strncmp(refused + 4, "11", 2) == 0 ? ECU_NO_SERVICE : ECU_REJECTED;
  if (!len) return ECU_NONE;
  for (const char* word : FAILED) {
    if (strstr(text, word)) return ECU_NONE;
  }
  return ECU_OTHER;
}

bool ecuKwpOil(const char* reply, float& celsius) {
  const char* at = strstr(reply, "6156");
  unsigned raw = 0;
  if (!at || !isxdigit((unsigned char)at[4]) || !isxdigit((unsigned char)at[5])) return false;
  if (sscanf(at + 4, "%2x", &raw) != 1 || raw == 0x00 || raw == 0xFF) return false;
  celsius = raw * 0.75f - 48.0f;
  return true;
}
