// Copyright © Charlie Howard 2026 All rights reserved
#pragma once
#include <Arduino.h>
#include <Client.h>

class SdLog : public Print {
 public:
  size_t write(uint8_t c) override;
  size_t write(const uint8_t* data, size_t n) override;
};

extern SdLog Log;

void logInit();
void logApply();
size_t logFileSize();
size_t logCopyTo(Client& out, size_t total, void (*progress)(size_t done, size_t total));
