// Copyright © Charlie Howard 2026 All rights reserved
#include <stdio.h>
#include <string>
#include "wifiKeep.h"

static int failures = 0;

static void expect(const char* what, const std::string* ssid, const std::string* onCard, const std::string* want) {
  const std::string savedSsid[3] = {"Home", "Phone", ""};
  const std::string savedPassword[3] = {"homepass", "phonepass", ""};
  std::string password[3];
  bool given[3];
  for (int i = 0; i < 3; i++) {
    password[i] = onCard[i];
    given[i] = !onCard[i].empty();
  }
  wifiKeepPasswords(savedSsid, savedPassword, ssid, password, given, 3);
  for (int i = 0; i < 3; i++) {
    if (password[i] == want[i]) continue;
    printf("FAIL %s, slot %d: got \"%s\", expected \"%s\"\n", what, i, password[i].c_str(), want[i].c_str());
    failures++;
  }
}

int main() {
  const std::string none[3] = {"", "", ""};
  const std::string same[3] = {"Home", "Phone", ""};
  const std::string sameWant[3] = {"homepass", "phonepass", ""};
  expect("nothing on the card", same, none, sameWant);

  const std::string newPassword[3] = {"changed1", "", ""};
  const std::string newPasswordWant[3] = {"changed1", "phonepass", ""};
  expect("new password on the card", same, newPassword, newPasswordWant);

  const std::string swapped[3] = {"Phone", "", "Home"};
  const std::string swappedWant[3] = {"phonepass", "", "homepass"};
  expect("networks moved", swapped, none, swappedWant);

  const std::string renamed[3] = {"Cafe", "Phone", ""};
  const std::string renamedWant[3] = {"", "phonepass", ""};
  expect("new network with no password", renamed, none, renamedWant);

  const std::string added[3] = {"Home", "Phone", "Work"};
  const std::string addedCard[3] = {"", "", "workpass"};
  const std::string addedWant[3] = {"homepass", "phonepass", "workpass"};
  expect("network added", added, addedCard, addedWant);

  const std::string removed[3] = {"", "Phone", ""};
  const std::string removedWant[3] = {"", "phonepass", ""};
  expect("network removed", removed, none, removedWant);

  if (failures) {
    printf("%d test(s) failed\n", failures);
    return 1;
  }
  printf("All Wi-Fi password tests passed\n");
  return 0;
}
