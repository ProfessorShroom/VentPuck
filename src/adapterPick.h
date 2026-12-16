// Copyright © Charlie Howard 2026 All rights reserved
#pragma once
#include <stddef.h>
#include <stdint.h>

constexpr int FOUND_MAX = 10;

struct FoundAdapter {
  char name[32];
  char address[18];
  int rssi;
  bool likely;
  bool fixedAddress;
  bool current;
};

struct FoundList {
  FoundAdapter items[FOUND_MAX];
  int count;
};

void foundCleanName(const char* in, char* out, size_t n);
void foundAdd(FoundList& list, const FoundAdapter& a);
const char* foundLabel(const FoundAdapter& a);
const char* foundSignal(int rssi);
