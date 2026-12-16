// Copyright © Charlie Howard 2026 All rights reserved

#include <Arduino.h>
#include "display.h"
#include "touch.h"
#include "settings.h"
#include "boot.h"
#include "ui.h"
#include "sound.h"
#include "obd.h"
#include "power.h"
#include "updater.h"
#include "wifiSetup.h"
#include "version.h"
#include "sdlog.h"
#include "rollback.h"

#ifndef BOARD_HAS_PSRAM
#error "BOARD_HAS_PSRAM is missing from build_flags in platformio.ini"
#endif

void setup() {
  powerInit();
  Serial.setTxBufferSize(2048);
  Serial.begin(115200);
  Serial.setTxTimeoutMs(0);
  logInit();
  rollbackBoot();
  delay(1500);
  Log.printf("\nVentPuck %s starting (AMOLED 1.75)\n", FW_VERSION);
  Log.printf("Chip: %s, PSRAM %u bytes, free heap %u\n", ESP.getChipModel(), (unsigned)ESP.getPsramSize(),
                (unsigned)ESP.getFreeHeap());

  displayInit();
  touchInit();
  settingsInit();
  displaySetFlipped(g_settings.flipScreen);
  logApply();

  bootShow();

  for (int i = 0; i < 3; i++) {
    displayLoop();
    delay(20);
  }
  displaySetBrightness(g_settings.brightness);
  bootStart();
  if (g_settings.bootSound) soundPlayBoot(bootRunning() ? 1450 : 0);

  bool radioNeeded = wifiSetupBootPending() || updaterBootPending();
  if (!radioNeeded) obdStart();

  uint32_t waitStart = millis();
  while (bootRunning() && millis() - waitStart < 4000) {
    displayLoop();
    delay(5);
  }

  wifiSetupBoot();
  updaterBoot();

  if (radioNeeded) obdStart();
  updaterStartBackground();
}

void loop() {
  static uint32_t lastBeat = 0;
  if (millis() - lastBeat > 5000) {
    lastBeat = millis();
    Log.printf("alive %lus, free heap %u, free PSRAM %u\n", millis() / 1000, (unsigned)ESP.getFreeHeap(),
                  (unsigned)ESP.getFreePsram());
  }
  rollbackLoop();
  displayLoop();
  delay(uiSliding() ? 1 : 5);
}
