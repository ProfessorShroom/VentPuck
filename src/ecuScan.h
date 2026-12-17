// Copyright © Charlie Howard 2026 All rights reserved
#pragma once
#include <stddef.h>

struct EcuScanBlock {
  const char* name;
  unsigned char service;
  int idBytes;
  int first;
  int last;
};

extern const EcuScanBlock ECU_SCAN_BLOCKS[];
extern const int ECU_SCAN_BLOCK_COUNT;

enum EcuReply { ECU_NONE, ECU_VALUE, ECU_REJECTED, ECU_NO_SERVICE, ECU_OTHER };

int ecuScanTotal();
bool ecuScanSkip(unsigned char service, int id);
void ecuScanRequest(const EcuScanBlock& block, int id, char* out, size_t n);
EcuReply ecuScanReply(const char* request, const char* reply);
bool ecuKwpOil(const char* reply, float& celsius);
