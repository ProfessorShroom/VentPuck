// Copyright © Charlie Howard 2026 All rights reserved
#include <stdio.h>
#include <string.h>
#include "adapterPick.h"

static int failures = 0;

static void check(const char* what, bool ok) {
  if (ok) return;
  printf("FAIL %s\n", what);
  failures++;
}

static FoundAdapter make(const char* name, int rssi, bool likely, bool fixedAddress = true) {
  FoundAdapter a = {};
  snprintf(a.name, sizeof a.name, "%s", name);
  snprintf(a.address, sizeof a.address, "48:23:35:9b:8e:03");
  a.rssi = rssi;
  a.likely = likely;
  a.fixedAddress = fixedAddress;
  return a;
}

static void cleaned(const char* in, const char* want) {
  char out[32];
  foundCleanName(in, out, sizeof out);
  if (strcmp(out, want) == 0) return;
  printf("FAIL name: got '%s', expected '%s'\n", out, want);
  failures++;
}

int main() {
  cleaned("OBDLink CX", "OBDLink CX");
  cleaned("  OBDII  ", "OBDII");
  cleaned("OBD\nupdate=true", "OBDupdate=true");
  cleaned("\x01\x02", "");
  cleaned("abcdefghijklmnopqrstuvwxyz0123456789", "abcdefghijklmnopqrstuvwxyz01234");

  FoundList list = {};
  foundAdd(list, make("TV", -40, false));
  foundAdd(list, make("OBDII", -90, true));
  foundAdd(list, make("OBDLink CX", -60, true));
  foundAdd(list, make("", -30, false));
  foundAdd(list, make("", -95, true));
  foundAdd(list, make("", -20, true, false));
  check("count", list.count == 4);
  check("strongest OBD first", strcmp(list.items[0].name, "OBDLink CX") == 0);
  check("weaker OBD second", strcmp(list.items[1].name, "OBDII") == 0);
  check("no name shows the address", strcmp(foundLabel(list.items[2]), "48:23:35:9b:8e:03") == 0);
  check("others last", strcmp(list.items[3].name, "TV") == 0);

  for (int i = 0; i < 20; i++) foundAdd(list, make("Lamp", -50 - i, false));
  check("full", list.count == FOUND_MAX);
  foundAdd(list, make("VLINK", -99, true));
  check("still full", list.count == FOUND_MAX);
  check("OBD kept when full", strcmp(list.items[3].name, "VLINK") == 0);

  if (failures) return 1;
  printf("All adapter list tests passed\n");
  return 0;
}
