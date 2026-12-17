// Copyright © Charlie Howard 2026 All rights reserved
#pragma once

template <class Text>
void wifiKeepPasswords(const Text* savedSsid, const Text* savedPassword, const Text* ssid, Text* password, const bool* given, int slots) {
  for (int i = 0; i < slots; i++) {
    if (ssid[i] == "") {
      password[i] = "";
      continue;
    }
    if (given[i]) continue;
    password[i] = "";
    for (int j = 0; j < slots; j++) {
      if (savedSsid[j] == ssid[i]) {
        password[i] = savedPassword[j];
        break;
      }
    }
  }
}
