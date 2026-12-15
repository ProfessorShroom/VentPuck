// Copyright © Charlie Howard 2026 All rights reserved
#include <math.h>
#include <stdio.h>
#include "tempAlert.h"

static int failures = 0;
static TempAlert alert;
static uint32_t now = 0;

static void expect(const char* what, float celsius, int limit, uint32_t forMs, bool want) {
  bool got = false;
  for (uint32_t t = 0; t <= forMs; t += 100) {
    now += 100;
    got = tempAlertUpdate(alert, celsius, limit, now);
  }
  if (got != want) {
    printf("FAIL %s: got %d, expected %d\n", what, got, want);
    failures++;
  }
}

int main() {
  expect("normal", 95, 130, 5000, false);
  expect("no reading", NAN, 130, 5000, false);
  expect("one bad reading", 140, 130, 1000, false);
  expect("back to normal", 95, 130, 5000, false);
  expect("at the limit", 130, 130, 3000, true);
  expect("just under the limit", 128, 130, 5000, true);
  expect("cooled down", 125, 130, 0, false);

  expect("over again", 131, 130, 3000, true);
  tempAlertClear(alert, 131);
  expect("cleared", 131, 130, 60000, false);
  expect("cleared, a bit hotter", 135, 130, 60000, false);
  expect("cleared, dips under the limit and back", 128, 130, 5000, false);
  expect("cleared, over again", 131, 130, 60000, false);
  expect("cleared, lost reading", NAN, 130, 5000, false);
  expect("cleared, reading back", 131, 130, 60000, false);
  expect("cleared, 5 degrees hotter", 136, 130, 3000, true);
  tempAlertClear(alert, 136);
  expect("cleared, cooled down", 120, 130, 1000, false);
  expect("cleared, cooled, over again", 130, 130, 3000, true);

  expect("turned off", 150, 0, 5000, false);
  now = 0xFFFFFFFF - 500;
  expect("clock wraps", 140, 130, 3000, true);

  if (failures) {
    printf("%d test(s) failed\n", failures);
    return 1;
  }
  printf("All temperature warning tests passed\n");
  return 0;
}
