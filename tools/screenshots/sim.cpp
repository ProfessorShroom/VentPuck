// Copyright © Charlie Howard 2026 All rights reserved

#include <lvgl.h>
#include <vector>
#include <cstring>
#include "settings.h"
#include "obd.h"
#include "launch.h"
#include "sdlog.h"
#include "boot.h"

static uint32_t g_fakeMs = 0;
extern "C" uint32_t millis(void) { return g_fakeMs; }

Settings g_settings;
bool g_sdOk = false;
uint8_t* g_logoPng = nullptr;
size_t g_logoLen = 0;
LiveData g_live;
WantData g_want;
DtcStatus g_dtc;
EcuScanStatus g_ecuScan;
SdLog Log;
size_t SdLog::write(uint8_t) { return 1; }
size_t SdLog::write(const uint8_t*, size_t n) { return n; }

void settingsInit() {}
void settingsSave() {}
int wifiCount() { return 0; }
bool vehicleHasBoost() { return g_settings.vehicle != "genericna" && g_settings.vehicle != "bmwe8x"; }
void logInit() {}
void logApply() {}
void displayInit() {}
void displaySetBrightness(int) {}
void displaySetFlipped(bool) {}
void displayLoop() {}
void touchInit() {}
bool touchPressed() { return false; }
bool touchIdle() { return true; }
void powerOff() {}
void obdStop() {}
bool obdStopped() { return true; }
static PickState g_pickState = PICK_WAITING;
static FoundList g_found = {};
void obdPickSearch() { g_pickState = PICK_SEARCHING; }
void obdPickEnd() {}
PickState obdPickState() { return g_pickState; }
const FoundList& obdPickFound() { return g_found; }
void updaterRequestNow() {}
void wifiSetupRequest() {}
void updaterBoot() {}
const char* updaterReady() { return nullptr; }
static bool g_wifiActive = false;
bool updaterWifiActive() { return g_wifiActive; }
bool updaterWifiConnected() { return false; }
bool updaterStatus(char*, size_t) { return false; }
void obdStart() {}
void soundPlayWarning() {}
void launchReset(float) {}
void launchSample(float, uint32_t) {}
LaunchState launchState() { return LAUNCH_IDLE; }
float launchSeconds(uint32_t) { return 0.0f; }

#include "../../src/tempAlert.cpp"
#include "../../src/adapterPick.cpp"
#include "../../src/ui.cpp"

static std::vector<lv_color_t> g_fb(SCREEN * SCREEN);

static void flush(lv_disp_drv_t* drv, const lv_area_t* a, lv_color_t* px) {
  for (int y = a->y1; y <= a->y2; y++) {
    for (int x = a->x1; x <= a->x2; x++) g_fb[y * SCREEN + x] = *px++;
  }
  lv_disp_flush_ready(drv);
}

static void run(int ms) {
  for (int t = 0; t < ms; t += 5) {
    g_fakeMs += 5;
    lv_timer_handler();
  }
}

static bool savePpm(const char* path) {
  FILE* f = fopen(path, "wb");
  if (!f) return false;
  fprintf(f, "P6\n%d %d\n255\n", SCREEN, SCREEN);
  for (const lv_color_t& c : g_fb) {
    uint32_t v = lv_color_to32(c);
    unsigned char rgb[3] = {(unsigned char)(v >> 16), (unsigned char)(v >> 8), (unsigned char)v};
    fwrite(rgb, 1, 3, f);
  }
  return fclose(f) == 0;
}

int main(int argc, char** argv) {
  const char* outDir = argc > 1 ? argv[1] : ".";

  g_settings.startScreen = "home";
  g_settings.darkMode = argc > 2 && strcmp(argv[2], "dark") == 0;
  g_live.state = OBD_LIVE;
  g_live.oilC = 62;
  g_live.coolantC = 114;
  g_live.baroKpa = 101;
  g_live.mapKpa = 186;
  g_live.rpm = 850;
  g_live.iatC = 24;
  g_live.speedKph = 47 * 1.609344f;
  g_live.batteryV = 14.1f;
  g_live.loadPct = 64;
  g_live.throttlePct = 37;
  g_live.ambientC = 12;
  Preferences().putFloat("best060", 5.82f);

  lv_init();
  static lv_disp_draw_buf_t drawBuf;
  static std::vector<lv_color_t> buf(SCREEN * SCREEN);
  lv_disp_draw_buf_init(&drawBuf, buf.data(), nullptr, SCREEN * SCREEN);
  static lv_disp_drv_t drv;
  lv_disp_drv_init(&drv);
  drv.hor_res = SCREEN;
  drv.ver_res = SCREEN;
  drv.flush_cb = flush;
  drv.draw_buf = &drawBuf;
  drv.full_refresh = 1;
  lv_disp_drv_register(&drv);

  bootShow();
  bootStart();
  run(1000);
  char bootPath[512];
  snprintf(bootPath, sizeof bootPath, "%s/boot.ppm", outDir);
  if (!savePpm(bootPath)) {
    fprintf(stderr, "Couldn't write %s\n", bootPath);
    return 1;
  }
  printf("Saved %s\n", bootPath);
  while (bootRunning()) run(100);
  run(200);

  int saved = 0;
  for (int p = 0; p < PAGE_COUNT; p++) {
    if (!pageEnabled(p)) continue;
    showPage(p, false);
    lv_obj_invalidate(lv_scr_act());
    run(300);
    char path[512];
    snprintf(path, sizeof path, "%s/page%02d.ppm", outDir, p);
    if (!savePpm(path)) {
      fprintf(stderr, "Couldn't write %s\n", path);
      return 1;
    }
    printf("Saved %s\n", path);
    saved++;
  }

  showPage(FAULT_PAGE, false);
  g_dtc.state = DTCS_SCANNING;
  run(300);
  strcpy(g_dtc.codes[0], "P0301");
  strcpy(g_dtc.codes[1], "P0420");
  strcpy(g_dtc.pending[0], "P0171");
  g_dtc.count = 2;
  g_dtc.pendingCount = 1;
  g_dtc.pendingRead = g_dtc.statusRead = g_dtc.engineLight = true;
  g_dtc.reported = 2;
  g_dtc.state = DTCS_DONE;
  const char* faultShots[] = {"faultStored", "faultPending", "faultNone"};
  const char* faultWant[] = {"P0301  P0420  ", "P0171  ", ""};
  for (int i = 0; i < 3; i++) {
    if (i == 2) {
      g_dtc.count = g_dtc.pendingCount = g_dtc.reported = 0;
      g_dtc.engineLight = false;
    }
    run(i == 1 ? 4000 : 500);
    char faultPath[512];
    snprintf(faultPath, sizeof faultPath, "%s/%s.ppm", outDir, faultShots[i]);
    if (!savePpm(faultPath)) return 1;
    if (strcmp(lv_label_get_text(faultCodes), faultWant[i]) != 0) {
      fprintf(stderr, "%s shows \"%s\"\n", faultShots[i], lv_label_get_text(faultCodes));
      return 1;
    }
  }
  g_dtc.state = DTCS_IDLE;

  showPage(0, false);
  openMenu();
  lv_obj_invalidate(lv_scr_act());
  run(300);
  char menuPath[512];
  snprintf(menuPath, sizeof menuPath, "%s/menu.ppm", outDir);
  if (!savePpm(menuPath)) {
    fprintf(stderr, "Couldn't write %s\n", menuPath);
    return 1;
  }
  printf("Saved %s\n", menuPath);

  lv_area_t closeTop, closeScrolled;
  lv_obj_get_coords(menuBtn[0], &closeTop);
  lv_obj_scroll_to_y(menuObj, 600, LV_ANIM_OFF);
  run(300);
  lv_obj_get_coords(menuBtn[0], &closeScrolled);
  char scrolledPath[512];
  snprintf(scrolledPath, sizeof scrolledPath, "%s/menuScrolled.ppm", outDir);
  if (!savePpm(scrolledPath)) {
    fprintf(stderr, "Couldn't write %s\n", scrolledPath);
    return 1;
  }
  printf("Saved %s\n", scrolledPath);
  if (closeTop.y1 != closeScrolled.y1) {
    fprintf(stderr, "The menu's close button moved when scrolling\n");
    return 1;
  }
  lv_event_send(menuBtn[0], LV_EVENT_CLICKED, nullptr);
  if (menuOpen || !lv_obj_has_flag(menuObj, LV_OBJ_FLAG_HIDDEN)) {
    fprintf(stderr, "The menu's close button didn't work\n");
    return 1;
  }
  openMenu();
  run(300);

  g_wifiActive = true;
  openPicker();
  g_pickState = PICK_WAITING;
  run(300);
  char waitPath[512];
  snprintf(waitPath, sizeof waitPath, "%s/adaptersWaiting.ppm", outDir);
  if (!savePpm(waitPath)) return 1;
  lv_event_send(lv_obj_get_child(pickObj, 2), LV_EVENT_CLICKED, nullptr);
  run(300);
  snprintf(waitPath, sizeof waitPath, "%s/adaptersWaitingAuto.ppm", outDir);
  if (!savePpm(waitPath)) return 1;
  pickAutoPending = false;
  g_wifiActive = false;
  g_pickState = PICK_SEARCHING;
  run(300);
  foundAdd(g_found, {"OBDLink CX", "48:23:35:9b:8e:03", -69, true, true, true});
  foundAdd(g_found, {"OBDII", "11:22:33:44:55:66", -88, true, true, false});
  foundAdd(g_found, {"[TV] Samsung 7 Series (55)", "22:22:33:44:55:66", -60, false, true, false});
  g_pickState = PICK_DONE;
  run(300);
  char pickPath[512];
  snprintf(pickPath, sizeof pickPath, "%s/adapters.ppm", outDir);
  if (!savePpm(pickPath)) {
    fprintf(stderr, "Couldn't write %s\n", pickPath);
    return 1;
  }
  printf("Saved %s\n", pickPath);
  lv_event_send(lv_obj_get_child(pickObj, 2), LV_EVENT_CLICKED, nullptr);
  run(300);
  if (g_settings.adapterAddress != "48:23:35:9b:8e:03" || lv_obj_get_child_cnt(pickObj) != 0) {
    fprintf(stderr, "Choosing an adapter didn't work\n");
    return 1;
  }
  openPicker();
  pickAutoPending = true;
  run(300);
  if (!adapterAutomatic() || lv_obj_get_child_cnt(pickObj) != 0) {
    fprintf(stderr, "Choosing Automatic didn't work\n");
    return 1;
  }

  String realVehicle = g_settings.vehicle;
  if (!lv_obj_has_flag(menuBtn[27], LV_OBJ_FLAG_HIDDEN)) {
    fprintf(stderr, "The engine scan shows for a car that isn't a BMW\n");
    return 1;
  }
  g_settings.vehicle = "bmwe8x";
  updateMenuRows();
  if (lv_obj_has_flag(menuBtn[27], LV_OBJ_FLAG_HIDDEN) == isBetaBuild()) {
    fprintf(stderr, "The engine scan should only show in betas\n");
    return 1;
  }
  char ecuPath[512];
  openEcuScan();
  run(300);
  snprintf(ecuPath, sizeof ecuPath, "%s/ecuNoLog.ppm", outDir);
  if (!savePpm(ecuPath) || !lv_obj_has_flag(ecuStart, LV_OBJ_FLAG_HIDDEN)) return 1;
  g_sdOk = true;
  g_settings.sdLog = true;
  run(300);
  snprintf(ecuPath, sizeof ecuPath, "%s/ecuReady.ppm", outDir);
  if (!savePpm(ecuPath)) return 1;
  lv_event_send(ecuStart, LV_EVENT_CLICKED, nullptr);
  g_ecuScan.percent = 42;
  g_ecuScan.found = 7;
  run(300);
  snprintf(ecuPath, sizeof ecuPath, "%s/ecuRunning.ppm", outDir);
  if (!savePpm(ecuPath)) return 1;
  if (!g_ecuScan.start || !lv_obj_has_flag(ecuClose, LV_OBJ_FLAG_HIDDEN)) {
    fprintf(stderr, "Starting the engine scan didn't work\n");
    return 1;
  }
  lv_event_send(ecuStart, LV_EVENT_CLICKED, nullptr);
  g_ecuScan.state = ECUS_DONE;
  run(300);
  snprintf(ecuPath, sizeof ecuPath, "%s/ecuDone.ppm", outDir);
  if (!savePpm(ecuPath)) return 1;
  lv_event_send(ecuClose, LV_EVENT_CLICKED, nullptr);
  if (!g_ecuScan.stop || !lv_obj_has_flag(ecuObj, LV_OBJ_FLAG_HIDDEN)) {
    fprintf(stderr, "Stopping or closing the engine scan didn't work\n");
    return 1;
  }
  g_sdOk = false;
  g_settings.sdLog = false;
  g_settings.vehicle = realVehicle;
  updateMenuRows();
  closeMenu();

  g_live.coolantC = 118;
  run(3000);
  char warningPath[512];
  snprintf(warningPath, sizeof warningPath, "%s/warning.ppm", outDir);
  if (!savePpm(warningPath)) {
    fprintf(stderr, "Couldn't write %s\n", warningPath);
    return 1;
  }
  printf("Saved %s\n", warningPath);
  warningClick(nullptr);
  run(3000);
  if (!lv_obj_has_flag(warningObj, LV_OBJ_FLAG_HIDDEN)) {
    fprintf(stderr, "The warning didn't clear\n");
    return 1;
  }
  return saved == PAGE_COUNT ? 0 : 1;
}
