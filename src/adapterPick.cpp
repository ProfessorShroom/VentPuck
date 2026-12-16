// Copyright © Charlie Howard 2026 All rights reserved
#include "adapterPick.h"
#include <string.h>

void foundCleanName(const char* in, char* out, size_t n) {
  if (n == 0) return;
  size_t len = 0;
  for (; *in && len + 1 < n; in++) {
    unsigned char c = (unsigned char)*in;
    if (c < 0x20 || c > 0x7E) continue;
    if (c == ' ' && len == 0) continue;
    out[len++] = (char)c;
  }
  while (len > 0 && out[len - 1] == ' ') len--;
  out[len] = 0;
}

static bool before(const FoundAdapter& a, const FoundAdapter& b) {
  if (a.likely != b.likely) return a.likely;
  return a.rssi > b.rssi;
}

void foundAdd(FoundList& list, const FoundAdapter& a) {
  if (!a.name[0] && !(a.likely && a.fixedAddress)) return;
  int at = 0;
  while (at < list.count && !before(a, list.items[at])) at++;
  if (at >= FOUND_MAX) return;
  if (list.count < FOUND_MAX) list.count++;
  for (int i = list.count - 1; i > at; i--) list.items[i] = list.items[i - 1];
  list.items[at] = a;
}

const char* foundLabel(const FoundAdapter& a) { return a.name[0] ? a.name : a.address; }

const char* foundSignal(int rssi) {
  if (rssi >= -70) return "Strong signal";
  if (rssi >= -85) return "Good signal";
  return "Weak signal";
}
