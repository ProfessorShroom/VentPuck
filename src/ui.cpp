// Copyright © Charlie Howard 2026 All rights reserved
#include "ui.h"
#include <Arduino.h>
#include <Preferences.h>
#include <math.h>
#include "esp_heap_caps.h"
#include "settings.h"
#include "obd.h"
#include "boot.h"
#include "display.h"
#include "touch.h"
#include "icons.h"
#include "launch.h"
#include "power.h"
#include "updater.h"
#include "wifiSetup.h"
#include "version.h"
#include "sdlog.h"
#include "sound.h"
#include "tempAlert.h"

LV_FONT_DECLARE(font_digits);

static const int SCREEN = 466;
static const int METRIC_COUNT = 9;
static const int PAGE_COUNT = 10;
static const int BOOST_PAGE = 1;
static const int TEMPS_PAGE = 2;
static const int LOAD_PAGE = 7;
static const int RUN_PAGE = 8;
static const int FAULT_PAGE = 9;
static const int HOME_SLOTS = 4;
static const int MENU_ROWS = 28;
static const int MENU_ORDER[MENU_ROWS] = {0, 1, 26, 2, 3, 4, 23, 24, 5, 19, 20, 6, 7, 8, 9, 10, 11, 17, 12, 13, 25, 22, 14, 15, 18, 27, 21, 16};

struct MetricDef {
  const char* key;
  const char* label;
  const lv_img_dsc_t* icon;
};

static const MetricDef METRICS[METRIC_COUNT] = {
    {"boost", "Boost", &iconBoost},   {"oil", "Oil", &iconOil},       {"coolant", "Coolant", &iconCoolant},
    {"rpm", "RPM", &iconRpm},         {"speed", "Speed", &iconSpeed}, {"voltage", "Voltage", &iconVoltage},
    {"iat", "Intake Air", &iconIat},  {"load", "Load", &iconLoad},    {"throttle", "Throttle", &iconThrottle}};

static int pageMetric(int p) {
  switch (p) {
    case 1: return 0;
    case 3: return 6;
    case 4: return 3;
    case 5: return 4;
    case 6: return 5;
    default: return -1;
  }
}

static const char* START_OPTIONS[] = {"last", "home", "boost", "temps", "rpm", "speed", "voltage", "iat", "load", "zerosixty", "faults"};
static const int START_OPTION_COUNT = 11;
static const int BRIGHTNESS_STEPS[] = {10, 20, 30, 40, 50, 60, 70, 80, 90, 100};

static lv_color_t* gradBuf = nullptr;
static lv_obj_t* gradCanvas = nullptr;
static lv_obj_t* statusLbl;
static lv_obj_t* topIcon;
static lv_obj_t* topLbl;
static lv_obj_t* readyBadge;
struct LinkIcon {
  lv_obj_t* box;
  lv_obj_t* cross;
  int shown;
};
static LinkIcon btLink = {nullptr, nullptr, -1};
static LinkIcon wifiLink = {nullptr, nullptr, -1};
static const lv_point_t CROSS_POINTS[] = {{2, 2}, {18, 18}};
static const uint32_t CROSS_COLOUR = 0xFF5A5A;
static const uint32_t FROST_COLOUR = 0x7FD8FF;
static const float FROST_C = 3.0f;
static const uint32_t TEMP_COLD_COLOUR = 0x5AA0FF;
static const uint32_t TEMP_HOT_COLOUR = 0xFF5A5A;
// lower and upper limits
static const float OIL_COLD_C = 70.0f, OIL_HOT_C = 120.0f;
static const float COOLANT_COLD_C = 70.0f, COOLANT_HOT_C = 110.0f;
static const int OIL_WARNING_STEPS[] = {0, 100, 105, 110, 115, 120, 125, 130, 135, 140, 145, 150};
static const int COOLANT_WARNING_STEPS[] = {0, 100, 105, 110, 115, 120, 125, 130};
static const uint32_t WARNING_BEEP_MS = 10000;
static const uint32_t WARNING_TAP_MS = 500;
static TempAlert oilAlert;
static TempAlert coolantAlert;
static lv_obj_t* warningObj;
static lv_obj_t* warningIcon;
static lv_obj_t* warningTitle;
static lv_obj_t* warningValue;
static lv_obj_t* warningLimit;
static int warningShown = -1;
static uint32_t warningAt = 0;
static uint32_t warningBeepAt = 0;
static const uint32_t AMBIENT_WAIT_MS = 5000;
static bool voltFallback = false;
static uint32_t ambientSeenAt = 0;
static lv_obj_t* pageObj[PAGE_COUNT];
static lv_obj_t* dotObj[PAGE_COUNT];
static lv_obj_t* homeIcon[HOME_SLOTS];
static lv_obj_t* homeLabel[HOME_SLOTS];
static lv_obj_t* homeValue[HOME_SLOTS];
static lv_obj_t* pageTitle[METRIC_COUNT];
static lv_obj_t* pageValue[METRIC_COUNT];
static lv_obj_t* tempsValue[2];
static lv_obj_t* loadValue[2];
static lv_obj_t* tempsUnit[2];
static lv_obj_t* stripOilIcon;
static lv_obj_t* stripOilVal;
static lv_obj_t* stripCoolIcon;
static lv_obj_t* stripCoolVal;
static lv_obj_t* menuObj;
static lv_obj_t* menuBar;
static lv_obj_t* pickObj = nullptr;
static lv_obj_t* ecuObj = nullptr;
static lv_obj_t* ecuText = nullptr;
static lv_obj_t* ecuStart = nullptr;
static lv_obj_t* ecuClose = nullptr;
static lv_obj_t* runTitle;
static lv_obj_t* runValue;
static lv_obj_t* runStatus;
static lv_obj_t* runBest;
static lv_obj_t* faultStatus;
static lv_obj_t* faultIcon;
static lv_obj_t* betaModal = nullptr;
static lv_obj_t* animNew = nullptr;
static lv_obj_t* animOld = nullptr;
static int animDir = 0;
static const int SLIDE_MS = 240;
static lv_obj_t* faultCodes;
static lv_obj_t* faultLight;
static lv_obj_t* clearBar;
static lv_obj_t* clearBtn;
static lv_timer_t* runTimer = nullptr;
static lv_timer_t* faultTimer = nullptr;
static uint32_t lastStamp = 0;
static float bestSeconds = 0.0f;
static bool clearHolding = false;
static uint32_t clearStart = 0;
static lv_obj_t* menuLabel[MENU_ROWS];
static lv_obj_t* menuBtn[MENU_ROWS];
static lv_timer_t* pageSaveTimer = nullptr;
static lv_timer_t* settingsSaveTimer = nullptr;
static int curPage = 0;
static bool menuOpen = false;
static bool menuArmed = false;
static lv_timer_t* armTimer = nullptr;
static uint32_t releasedAt = 0;
static String vehicleAtOpen;

static const lv_color_t LAVENDER = LV_COLOR_MAKE(0xD9, 0xB8, 0xFF);

static const uint32_t BMW_ORANGE = 0xFF4500;
static const uint32_t BMW_RED = 0xFF1E1E;

enum ThemeStyle : uint8_t {
  TS_ACCENT,
  TS_BMW,
  TS_BMW_MODERN
};

struct ThemeDef {
  const char* key;
  const char* label;
  uint32_t base;
  ThemeStyle style;
};

static const ThemeDef THEMES[] = {{"purple", "Purple", 0x8A5CFF, TS_ACCENT}, {"blue", "Blue", 0x3C8CFF, TS_ACCENT},
                                  {"cyan", "Cyan", 0x1CC8D8, TS_ACCENT},     {"green", "Green", 0x3CD070, TS_ACCENT},
                                  {"yellow", "Yellow", 0xF2C230, TS_ACCENT}, {"orange", "Orange", 0xFF8A2A, TS_ACCENT},
                                  {"red", "Red", 0xFF4A4A, TS_ACCENT},       {"pink", "Pink", 0xFF5CA8, TS_ACCENT},
                                  {"white", "White", 0xDDDDDD, TS_ACCENT},   {"bmw", "BMW", BMW_ORANGE, TS_BMW},
                                  {"bmwmodern", "BMW Modern", BMW_ORANGE, TS_BMW_MODERN},
                                  {"bmwsport", "BMW Sport", BMW_RED, TS_BMW_MODERN}};
static const int THEME_COUNT = sizeof THEMES / sizeof THEMES[0];

static lv_style_t stText;
static lv_style_t stValue;
static lv_style_t stIcon;
static lv_style_t stFill;
static lv_style_t stBtnMain;
static lv_style_t stBtnDark;
static lv_style_t stBtnPressed;

static int themeIndex() {
  for (int i = 0; i < THEME_COUNT; i++) {
    if (g_settings.theme == THEMES[i].key) return i;
  }
  return 0;
}

static uint32_t mixHex(uint32_t a, uint32_t b, int pct) {
  uint32_t out = 0;
  for (int shift = 16; shift >= 0; shift -= 8) {
    int ca = (a >> shift) & 0xFF;
    int cb = (b >> shift) & 0xFF;
    out |= (uint32_t)(ca + (cb - ca) * pct / 100) << shift;
  }
  return out;
}

static void initThemeStyles() {
  lv_style_init(&stText);
  lv_style_init(&stValue);
  lv_style_init(&stIcon);
  lv_style_init(&stFill);
  lv_style_init(&stBtnMain);
  lv_style_init(&stBtnDark);
  lv_style_init(&stBtnPressed);
}

ThemeColours uiTheme() {
  ThemeColours t = {g_settings.colour1, g_settings.colour2, 0x0D0620, 0xD9B8FF, 0xEAD9FF, 0x5A1FE0, 0x2A0A78, 0x8A5CFF, 0xFFFFFF};
  int idx = themeIndex();
  bool dark = g_settings.darkMode;
  if (idx != 0) {
    uint32_t base = THEMES[idx].base;
    t.bgOuter = mixHex(base, 0x000000, 81);
    t.bgCentre = mixHex(base, 0x000000, 58);
    t.menuBg = mixHex(base, 0x000000, 92);
    t.text = mixHex(base, 0xFFFFFF, dark ? 35 : 55);
    t.icon = mixHex(base, 0xFFFFFF, dark ? 65 : 75);
    t.btnMain = mixHex(base, 0x000000, dark ? 55 : 35);
    t.btnDark = mixHex(base, 0x000000, dark ? 75 : 70);
    t.btnPressed = base;
  }
  if (THEMES[idx].style != TS_ACCENT) {
    t.text = t.icon = THEMES[idx].base;
    if (THEMES[idx].style == TS_BMW) t.value = THEMES[idx].base;
  }
  if (dark) t.bgOuter = t.bgCentre = t.menuBg = 0x000000;
  return t;
}

static void applyThemeStyles() {
  ThemeColours t = uiTheme();
  lv_style_set_text_color(&stText, lv_color_hex(t.text));
  lv_style_set_text_color(&stValue, lv_color_hex(t.value));
  lv_style_set_img_recolor(&stIcon, lv_color_hex(t.icon));
  lv_style_set_bg_color(&stFill, lv_color_hex(t.text));
  lv_style_set_bg_color(&stBtnMain, lv_color_hex(t.btnMain));
  lv_style_set_bg_color(&stBtnDark, lv_color_hex(t.btnDark));
  lv_style_set_bg_color(&stBtnPressed, lv_color_hex(t.btnPressed));
  lv_obj_report_style_change(nullptr);
}

static void styleButton(lv_obj_t* b, bool main) {
  lv_obj_add_style(b, main ? &stBtnMain : &stBtnDark, 0);
  lv_obj_add_style(b, &stBtnPressed, LV_STATE_PRESSED);
}

static int metricIndex(const String& key) {
  for (int i = 0; i < METRIC_COUNT; i++) {
    if (key == METRICS[i].key) return i;
  }
  return 0;
}

static bool pageEnabled(int p) { return p != BOOST_PAGE || vehicleHasBoost(); }

static void fixHomeSlots() {
  if (vehicleHasBoost()) return;
  for (int i = 0; i < HOME_SLOTS; i++) {
    if (g_settings.homeItems[i] != "boost") continue;
    for (int m = 1; m < METRIC_COUNT; m++) {
      bool used = false;
      for (int j = 0; j < HOME_SLOTS; j++) used |= g_settings.homeItems[j] == METRICS[m].key;
      if (!used) {
        g_settings.homeItems[i] = METRICS[m].key;
        break;
      }
    }
  }
}

static void setText(lv_obj_t* l, const char* t) {
  if (strcmp(lv_label_get_text(l), t) != 0) lv_label_set_text(l, t);
}

static void upperCopy(char* dst, size_t n, const char* src) {
  size_t i = 0;
  for (; src[i] && i + 1 < n; i++) dst[i] = toupper((unsigned char)src[i]);
  dst[i] = 0;
}

static void tempText(float c, char* out, size_t n) {
  if (isnan(c)) {
    snprintf(out, n, "--");
    return;
  }
  bool f = g_settings.tempUnit == "F";
  snprintf(out, n, "%.0f", f ? c * 9.0f / 5.0f + 32.0f : c);
}

static void tempColour(lv_obj_t* l, int m) {
  int want = 0;
  if (m == 1 || m == 2) {
    float c = m == 1 ? g_live.oilC : g_live.coolantC;
    float cold = m == 1 ? OIL_COLD_C : COOLANT_COLD_C;
    float hot = m == 1 ? OIL_HOT_C : COOLANT_HOT_C;
    if (!isnan(c)) want = c < cold ? 1 : (c > hot ? 2 : 0);
  }
  if ((int)(intptr_t)lv_obj_get_user_data(l) == want) return;
  lv_obj_set_user_data(l, (void*)(intptr_t)want);
  if (want == 0) lv_obj_remove_local_style_prop(l, LV_STYLE_TEXT_COLOR, 0);
  else lv_obj_set_style_text_color(l, lv_color_hex(want == 1 ? TEMP_COLD_COLOUR : TEMP_HOT_COLOUR), 0);
}

static void metricText(int m, char* val, size_t vn, char* unit, size_t un) {
  snprintf(val, vn, "--");
  unit[0] = 0;
  bool f = g_settings.tempUnit == "F";
  switch (m) {
    case 0: {
      float map = g_live.mapKpa;
      float baro = g_live.baroKpa;
      if (isnan(baro)) baro = 101.3f;
      float kpa = map - baro;
      if (fabsf(kpa) < 0.5f) kpa = 0.0f;
      if (g_settings.boostUnit == "psi") {
        snprintf(unit, un, "psi");
        if (!isnan(map)) snprintf(val, vn, "%.1f", kpa * 0.145038f);
      } else if (g_settings.boostUnit == "kpa") {
        snprintf(unit, un, "kPa");
        if (!isnan(map)) snprintf(val, vn, "%.0f", kpa);
      } else {
        snprintf(unit, un, "bar");
        if (!isnan(map)) snprintf(val, vn, "%.2f", kpa / 100.0f);
      }
      break;
    }
    case 1:
    case 2: {
      float t = m == 1 ? g_live.oilC : g_live.coolantC;
      tempText(t, val, vn);
      snprintf(unit, un, f ? "°F" : "°C");
      break;
    }
    case 3: {
      float r = g_live.rpm;
      if (!isnan(r)) snprintf(val, vn, "%.0f", r);
      snprintf(unit, un, "rpm");
      break;
    }
    case 4: {
      float kph = g_live.speedKph;
      bool mph = g_settings.speedUnit == "mph";
      if (!isnan(kph)) snprintf(val, vn, "%.0f", mph ? kph * 0.621371f : kph);
      snprintf(unit, un, mph ? "mph" : "km/h");
      break;
    }
    case 5: {
      float v = g_live.batteryV;
      if (!isnan(v)) snprintf(val, vn, "%.1f", v);
      snprintf(unit, un, "V");
      break;
    }
    case 6:
      tempText(g_live.iatC, val, vn);
      snprintf(unit, un, f ? "°F" : "°C");
      break;
    default: {
      float p = m == 7 ? g_live.loadPct : g_live.throttlePct;
      if (!isnan(p)) snprintf(val, vn, "%.0f", p);
      snprintf(unit, un, "%%");
      break;
    }
  }
}

static float runTargetKph() { return g_settings.speedUnit == "mph" ? 96.5606f : 100.0f; }

static const char* bestKey() { return g_settings.speedUnit == "mph" ? "best060" : "best0100"; }

static void loadBest() {
  Preferences p;
  bestSeconds = 0.0f;
  if (p.begin("ventpuck", true)) {
    bestSeconds = p.getFloat(bestKey(), 0.0f);
    p.end();
  }
}

static void updateRunLabels() {
  setText(runTitle, g_settings.speedUnit == "mph" ? "0-60  MPH" : "0-100  KM/H");
  char buf[32];
  snprintf(buf, sizeof buf, "%.2f", launchSeconds(millis()));
  setText(runValue, buf);
  const char* status = "Waiting for speed...";
  switch (launchState()) {
    case LAUNCH_IDLE: break;
    case LAUNCH_ARMED: status = "Ready - go!"; break;
    case LAUNCH_RUNNING: status = "Go!"; break;
    case LAUNCH_DONE: status = "Tap to reset"; break;
  }
  setText(runStatus, status);
  if (bestSeconds > 0.0f) snprintf(buf, sizeof buf, "BEST  %.2f s", bestSeconds);
  else snprintf(buf, sizeof buf, "BEST  --");
  setText(runBest, buf);
}

static void runCb(lv_timer_t*) {
  uint32_t stamp = g_live.speedStamp;
  float kph = g_live.speedKph;
  if (stamp != lastStamp && !isnan(kph)) {
    lastStamp = stamp;
    LaunchState before = launchState();
    launchSample(kph, stamp);
    if (before != LAUNCH_DONE && launchState() == LAUNCH_DONE) {
      float t = launchSeconds(0);
      if (bestSeconds <= 0.0f || t < bestSeconds) {
        bestSeconds = t;
        Preferences p;
        if (p.begin("ventpuck", false)) {
          p.putFloat(bestKey(), t);
          p.end();
        }
      }
    }
  }
  updateRunLabels();
}

static void updateFaultLabels() {
  const uint32_t CODES_PER_PAGE = 9;
  const uint32_t CODES_PAGE_MS = 4000;
  static uint32_t shownFrom = 0;
  DtcState state = g_dtc.state;
  if (state == DTCS_SCANNING) shownFrom = lv_tick_get();
  bool scanned = state == DTCS_DONE || state == DTCS_MOVING || state == DTCS_NO_SPEED;
  int stored = scanned ? (int)g_dtc.count : 0;
  int waiting = scanned ? (int)g_dtc.pendingCount : 0;
  bool showCodes = stored + waiting > 0;
  int storedPages = (stored + (int)CODES_PER_PAGE - 1) / (int)CODES_PER_PAGE;
  int pages = storedPages + (waiting + (int)CODES_PER_PAGE - 1) / (int)CODES_PER_PAGE;
  int page = pages ? (int)(lv_tick_elaps(shownFrom) / CODES_PAGE_MS % pages) : 0;
  bool showPending = showCodes && page >= storedPages;
  int count = showPending ? waiting : stored;
  int first = (showPending ? page - storedPages : page) * (int)CODES_PER_PAGE;
  int last = first + (int)CODES_PER_PAGE < count ? first + (int)CODES_PER_PAGE : count;
  const char* kind = showPending ? "Pending" : "Fault";
  char found[40];
  if (count > (int)CODES_PER_PAGE) snprintf(found, sizeof found, "%s codes %d-%d of %d", kind, first + 1, last, count);
  else snprintf(found, sizeof found, "%s codes found", kind);
  const char* none = g_dtc.statusRead && g_dtc.reported > 0 ? "Car reports codes, none read"
                     : g_dtc.pendingRead                    ? "No fault codes"
                                                            : "None stored, pending not read";
  const char* status = "Press Scan";
  switch (state) {
    case DTCS_IDLE: break;
    case DTCS_SCANNING: status = "Working..."; break;
    case DTCS_DONE: status = showCodes ? found : none; break;
    case DTCS_ERROR: status = "No reply from the car"; break;
    case DTCS_CLEARED: status = "Cleared. Scan to check"; break;
    case DTCS_MOVING: status = "Stop the car first"; break;
    case DTCS_NO_SPEED: status = "Can't read speed, not cleared"; break;
    case DTCS_OFFLINE: status = "Not connected to the car"; break;
  }
  setText(faultStatus, status);
  if (showCodes) lv_obj_set_style_img_recolor(faultIcon, lv_color_hex(0xFF5A5A), 0);
  else lv_obj_remove_local_style_prop(faultIcon, LV_STYLE_IMG_RECOLOR, 0);
  char buf[96] = "";
  if (showCodes) {
    for (int i = first; i < last; i++) {
      strcat(buf, showPending ? g_dtc.pending[i] : g_dtc.codes[i]);
      strcat(buf, (i - first) % 3 == 2 ? "\n" : "  ");
    }
  }
  lv_obj_set_style_text_color(faultCodes, lv_color_hex(showPending ? 0xFFB45A : 0xFFFFFF), 0);
  setText(faultCodes, buf);
  char light[48] = "";
  if (scanned && !g_dtc.statusRead) snprintf(light, sizeof light, "Engine light not read");
  else if (scanned) snprintf(light, sizeof light, "Engine light %s, car reports %d", g_dtc.engineLight ? "on" : "off", (int)g_dtc.reported);
  setText(faultLight, light);
  if (buf[0]) lv_obj_add_flag(faultIcon, LV_OBJ_FLAG_HIDDEN);
  else if (lv_obj_has_flag(faultIcon, LV_OBJ_FLAG_HIDDEN)) lv_obj_clear_flag(faultIcon, LV_OBJ_FLAG_HIDDEN);
}

static void requestDtc(DtcCommand command) {
  if (g_dtc.state == DTCS_SCANNING) return;
  if (g_live.state != OBD_LIVE) {
    g_dtc.state = DTCS_OFFLINE;
    return;
  }
  g_dtc.state = DTCS_SCANNING;
  g_dtc.command = command;
}

static void faultCb(lv_timer_t*) {
  if (!clearHolding) return;
  uint32_t held = lv_tick_elaps(clearStart);
  int pct = held >= 1500 ? 100 : (int)(held * 100 / 1500);
  lv_bar_set_value(clearBar, pct, LV_ANIM_OFF);
  if (held < 1500) return;
  clearHolding = false;
  lv_bar_set_value(clearBar, 0, LV_ANIM_OFF);
  requestDtc(DTC_CLEAR);
}

static void scanEvent(lv_event_t*) { requestDtc(DTC_SCAN); }

static void clearEvent(lv_event_t* e) {
  lv_event_code_t code = lv_event_get_code(e);
  if (code == LV_EVENT_PRESSED) {
    clearHolding = true;
    clearStart = lv_tick_get();
  } else if (code == LV_EVENT_RELEASED || code == LV_EVENT_PRESS_LOST) {
    clearHolding = false;
    lv_bar_set_value(clearBar, 0, LV_ANIM_OFF);
  }
}

static bool topVoltageAllowed() {
  if (pageMetric(curPage) == M_VOLTAGE || curPage == RUN_PAGE) return false;
  if (curPage == 0) {
    for (int i = 0; i < HOME_SLOTS; i++) {
      if (metricIndex(g_settings.homeItems[i]) == M_VOLTAGE) return false;
    }
  }
  return true;
}

static void updateWant() {
  uint32_t mainMask = 0;
  uint32_t secMask = 0;
  if (curPage == 0) {
    for (int i = 0; i < HOME_SLOTS; i++) mainMask |= 1u << metricIndex(g_settings.homeItems[i]);
  } else if (curPage == TEMPS_PAGE) {
    mainMask = (1u << M_OIL) | (1u << M_COOLANT);
  } else if (curPage == LOAD_PAGE) {
    mainMask = (1u << M_LOAD) | (1u << M_THROTTLE);
    secMask = (1u << M_OIL) | (1u << M_COOLANT);
  } else if (pageMetric(curPage) >= 0) {
    mainMask = 1u << pageMetric(curPage);
    secMask = (1u << M_OIL) | (1u << M_COOLANT);
  } else if (curPage == RUN_PAGE) {
    mainMask = 1u << M_SPEED;
  }
  if (g_settings.oilWarning) secMask |= 1u << M_OIL;
  if (g_settings.coolantWarning) secMask |= 1u << M_COOLANT;
  if (g_settings.topReading) {
    secMask |= 1u << WANT_AMBIENT;
    if (voltFallback && topVoltageAllowed()) secMask |= 1u << M_VOLTAGE;
  }
  g_want.secondary = secMask;
  g_want.main = mainMask;
}

static void pageEntered(int p) {
  if (p == RUN_PAGE) {
    loadBest();
    launchReset(runTargetKph());
    lastStamp = g_live.speedStamp;
    lv_timer_resume(runTimer);
  } else {
    lv_timer_pause(runTimer);
  }
  if (p == FAULT_PAGE) {
    lv_timer_resume(faultTimer);
  } else {
    lv_timer_pause(faultTimer);
    clearHolding = false;
    lv_bar_set_value(clearBar, 0, LV_ANIM_OFF);
  }
}

static void updateStrip() {
  char t[12];
  char buf[16];
  tempText(g_live.oilC, t, sizeof t);
  snprintf(buf, sizeof buf, "%s°", t);
  setText(stripOilVal, buf);
  tempColour(stripOilVal, 1);
  tempText(g_live.coolantC, t, sizeof t);
  snprintf(buf, sizeof buf, "%s°", t);
  setText(stripCoolVal, buf);
  tempColour(stripCoolVal, 2);
}

static void showTop(const lv_img_dsc_t* icon, const char* text, bool frost) {
  if (lv_img_get_src(topIcon) != icon) lv_img_set_src(topIcon, icon);
  setText(topLbl, text);
  static bool frostShown = false;
  if (frost != frostShown) {
    frostShown = frost;
    if (frost) {
      lv_obj_set_style_text_color(topLbl, lv_color_hex(FROST_COLOUR), 0);
      lv_obj_set_style_img_recolor(topIcon, lv_color_hex(FROST_COLOUR), 0);
    } else {
      lv_obj_remove_local_style_prop(topLbl, LV_STYLE_TEXT_COLOR, 0);
      lv_obj_remove_local_style_prop(topIcon, LV_STYLE_IMG_RECOLOR, 0);
    }
  }
  if (lv_obj_has_flag(topIcon, LV_OBJ_FLAG_HIDDEN)) lv_obj_clear_flag(topIcon, LV_OBJ_FLAG_HIDDEN);
  if (lv_obj_has_flag(topLbl, LV_OBJ_FLAG_HIDDEN)) lv_obj_clear_flag(topLbl, LV_OBJ_FLAG_HIDDEN);
}

static void setLink(LinkIcon& link, bool up) {
  if (link.shown == (int)up) return;
  link.shown = up;
  lv_obj_set_style_opa(lv_obj_get_child(link.box, 0), up ? LV_OPA_COVER : LV_OPA_50, 0);
  if (up) lv_obj_add_flag(link.cross, LV_OBJ_FLAG_HIDDEN);
  else lv_obj_clear_flag(link.cross, LV_OBJ_FLAG_HIDDEN);
}

static void refreshTop() {
  setLink(btLink, g_live.state == OBD_CONNECTED || g_live.state == OBD_LIVE);
  bool wifiUp = updaterWifiConnected();
  setLink(wifiLink, wifiUp);
  bool showWifi = wifiUp || updaterWifiActive();
  if (showWifi == lv_obj_has_flag(wifiLink.box, LV_OBJ_FLAG_HIDDEN)) {
    if (showWifi) lv_obj_clear_flag(wifiLink.box, LV_OBJ_FLAG_HIDDEN);
    else lv_obj_add_flag(wifiLink.box, LV_OBJ_FLAG_HIDDEN);
  }
  if (updaterReady() && lv_obj_has_flag(readyBadge, LV_OBJ_FLAG_HIDDEN)) {
    lv_obj_clear_flag(readyBadge, LV_OBJ_FLAG_HIDDEN);
    Log.printf("Update: %s is waiting, restart to run it\n", updaterReady());
  }
  float ambient = g_live.ambientC;
  float volts = g_live.batteryV;
  bool live = g_live.state == OBD_LIVE;
  if (!live || !g_settings.topReading || !isnan(ambient)) ambientSeenAt = lv_tick_get();
  bool fallback = live && lv_tick_elaps(ambientSeenAt) > AMBIENT_WAIT_MS;
  if (fallback != voltFallback) {
    voltFallback = fallback;
    updateWant();
  }
  char val[12];
  char buf[24];
  if (live && g_settings.topReading && !isnan(ambient)) {
    tempText(ambient, val, sizeof val);
    snprintf(buf, sizeof buf, "%s°%s", val, g_settings.tempUnit.c_str());
    showTop(ambient <= FROST_C ? &iconFrost : &iconOutside, buf, ambient <= FROST_C);
  } else if (voltFallback && topVoltageAllowed() && !isnan(volts)) {
    snprintf(buf, sizeof buf, "%.1f V", volts);
    showTop(&iconBattery, buf, false);
  } else {
    lv_obj_add_flag(topIcon, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(topLbl, LV_OBJ_FLAG_HIDDEN);
  }
}

static void refreshValues() {
  const char* status = "";
  switch (g_live.state) {
    case OBD_STARTING: status = "Starting..."; break;
    case OBD_SEARCHING: status = "Looking for adapter..."; break;
    case OBD_CONNECTED: status = "Connected"; break;
    case OBD_LIVE: status = ""; break;
  }
  char updateText[48];
  if (updaterStatus(updateText, sizeof updateText)) status = updateText;
  setText(statusLbl, status);
  refreshTop();
  if (curPage == RUN_PAGE) {
    updateRunLabels();
    return;
  }
  if (curPage == FAULT_PAGE) {
    updateFaultLabels();
    return;
  }

  char val[16];
  char unit[8];
  char buf[40];
  if (curPage == 0) {
    for (int i = 0; i < HOME_SLOTS; i++) {
      int m = metricIndex(g_settings.homeItems[i]);
      metricText(m, val, sizeof val, unit, sizeof unit);
      snprintf(buf, sizeof buf, "%s %s", val, unit);
      setText(homeValue[i], buf);
      tempColour(homeValue[i], m);
    }
    return;
  }
  if (curPage == TEMPS_PAGE) {
    for (int i = 0; i < 2; i++) {
      metricText(1 + i, val, sizeof val, unit, sizeof unit);
      setText(tempsValue[i], val);
      tempColour(tempsValue[i], 1 + i);
      setText(tempsUnit[i], unit);
    }
    return;
  }
  if (curPage == LOAD_PAGE) {
    for (int i = 0; i < 2; i++) {
      metricText(7 + i, val, sizeof val, unit, sizeof unit);
      setText(loadValue[i], val);
    }
    updateStrip();
    return;
  }
  int m = pageMetric(curPage);
  metricText(m, val, sizeof val, unit, sizeof unit);
  char up[16];
  char upUnit[8];
  upperCopy(up, sizeof up, METRICS[m].label);
  upperCopy(upUnit, sizeof upUnit, unit);
  if (m == 3 || m == 5) snprintf(buf, sizeof buf, "%s", up);
  else snprintf(buf, sizeof buf, "%s  %s", up, upUnit);
  setText(pageTitle[m], buf);
  setText(pageValue[m], val);

  updateStrip();
}

static void limitText(int limit, char* out, size_t n) {
  char t[12];
  tempText(limit, t, sizeof t);
  snprintf(out, n, "%s°%s", t, g_settings.tempUnit.c_str());
}

static void warningClick(lv_event_t*) {
  if (warningShown < 0 || lv_tick_elaps(warningAt) < WARNING_TAP_MS) return;
  bool oil = warningShown == M_OIL;
  Log.printf("Warning: %s cleared\n", oil ? "oil" : "coolant");
  tempAlertClear(oil ? oilAlert : coolantAlert, oil ? g_live.oilC : g_live.coolantC);
  warningShown = -1;
  lv_obj_add_flag(warningObj, LV_OBJ_FLAG_HIDDEN);
}

static void updateWarning() {
  bool live = g_live.state == OBD_LIVE;
  uint32_t now = lv_tick_get();
  bool coolant = tempAlertUpdate(coolantAlert, live ? g_live.coolantC : NAN, g_settings.coolantWarning, now);
  bool oil = tempAlertUpdate(oilAlert, live ? g_live.oilC : NAN, g_settings.oilWarning, now);
  int want = coolant ? M_COOLANT : oil ? M_OIL : -1;
  if (bootRunning() || menuOpen) want = -1;
  if (want != warningShown) {
    warningShown = want;
    if (want < 0) {
      lv_obj_add_flag(warningObj, LV_OBJ_FLAG_HIDDEN);
    } else {
      Log.printf("Warning: %s at %.0f C\n", want == M_OIL ? "oil" : "coolant", (float)(want == M_OIL ? g_live.oilC : g_live.coolantC));
      lv_img_set_src(warningIcon, METRICS[want].icon);
      setText(warningTitle, want == M_OIL ? "OIL TOO HOT" : "COOLANT TOO HOT");
      lv_obj_clear_flag(warningObj, LV_OBJ_FLAG_HIDDEN);
      warningAt = now;
      warningBeepAt = now - WARNING_BEEP_MS;
    }
  }
  if (want < 0) return;
  char buf[40];
  char limit[16];
  tempText(want == M_OIL ? g_live.oilC : g_live.coolantC, buf, sizeof buf);
  setText(warningValue, buf);
  limitText(want == M_OIL ? g_settings.oilWarning : g_settings.coolantWarning, limit, sizeof limit);
  snprintf(buf, sizeof buf, "Limit %s", limit);
  setText(warningLimit, buf);
  if (now - warningBeepAt >= WARNING_BEEP_MS) {
    warningBeepAt = now;
    soundPlayWarning();
  }
}

static void refreshCb(lv_timer_t*) {
  refreshValues();
  updateWarning();
}

static void savePageCb(lv_timer_t*) {
  pageSaveTimer = nullptr;
  Preferences p;
  if (p.begin("ventpuck", false)) {
    p.putInt("lastPage", curPage);
    p.end();
  }
}

static void schedulePageSave() {
  if (pageSaveTimer) {
    lv_timer_reset(pageSaveTimer);
    return;
  }
  pageSaveTimer = lv_timer_create(savePageCb, 3000, nullptr);
  lv_timer_set_repeat_count(pageSaveTimer, 1);
}

static void saveSettingsCb(lv_timer_t*) {
  settingsSaveTimer = nullptr;
  settingsSave();
}

static void settingsSaveSoon() {
  if (settingsSaveTimer) {
    lv_timer_reset(settingsSaveTimer);
    return;
  }
  settingsSaveTimer = lv_timer_create(saveSettingsCb, 1500, nullptr);
  lv_timer_set_repeat_count(settingsSaveTimer, 1);
}

static void slideExec(void*, int32_t v) {
  if (animNew) lv_obj_set_x(animNew, animDir * (SCREEN - v));
  if (animOld) lv_obj_set_x(animOld, -animDir * v);
}

static void slideSettle() {
  if (animOld) {
    lv_obj_add_flag(animOld, LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_x(animOld, 0);
  }
  if (animNew) lv_obj_set_x(animNew, 0);
  animOld = nullptr;
  animNew = nullptr;
}

static void slideFinish() {
  lv_anim_del(&animDir, slideExec);
  slideSettle();
}

static void slideDone(lv_anim_t*) { slideSettle(); }

bool uiSliding() { return animNew != nullptr; }

static void showPage(int p, bool save, int dir = 0) {
  if (p < 0) p = PAGE_COUNT - 1;
  if (p >= PAGE_COUNT) p = 0;
  if (!pageEnabled(p)) {
    p += dir < 0 ? -1 : 1;
    if (p < 0) p = PAGE_COUNT - 1;
    if (p >= PAGE_COUNT) p = 0;
  }
  if (animNew) slideFinish();
  int prev = curPage;
  curPage = p;
  bool slide = dir != 0 && prev != p && prev >= 0 && prev < PAGE_COUNT;
  for (int i = 0; i < PAGE_COUNT; i++) {
    bool keep = i == p || (slide && i == prev);
    if (keep) lv_obj_clear_flag(pageObj[i], LV_OBJ_FLAG_HIDDEN);
    else lv_obj_add_flag(pageObj[i], LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_style_bg_opa(dotObj[i], i == p ? LV_OPA_COVER : LV_OPA_30, 0);
  }
  lv_obj_t* strip[] = {stripOilIcon, stripOilVal, stripCoolIcon, stripCoolVal};
  for (lv_obj_t* o : strip) {
    if (pageMetric(p) < 0 && p != LOAD_PAGE) lv_obj_add_flag(o, LV_OBJ_FLAG_HIDDEN);
    else lv_obj_clear_flag(o, LV_OBJ_FLAG_HIDDEN);
  }
  updateWant();
  pageEntered(p);
  refreshValues();
  if (slide) {
    animNew = pageObj[p];
    animOld = pageObj[prev];
    animDir = dir;
    slideExec(nullptr, 0);
    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, &animDir);
    lv_anim_set_exec_cb(&a, slideExec);
    lv_anim_set_values(&a, 0, SCREEN);
    lv_anim_set_time(&a, SLIDE_MS);
    lv_anim_set_path_cb(&a, lv_anim_path_ease_out);
    lv_anim_set_ready_cb(&a, slideDone);
    lv_anim_start(&a);
  }
  if (save) schedulePageSave();
}

static void applyHomeSlots() {
  for (int i = 0; i < HOME_SLOTS; i++) {
    int m = metricIndex(g_settings.homeItems[i]);
    lv_img_set_src(homeIcon[i], METRICS[m].icon);
    lv_label_set_text(homeLabel[i], METRICS[m].label);
  }
}

static void capitalise(char* s) {
  if (s[0]) s[0] = toupper((unsigned char)s[0]);
}

static const char* vehicleLabel() {
  if (g_settings.vehicle == "genericna") return "Generic NA";
  if (g_settings.vehicle == "meganers3") return "Megane 3 RS";
  if (g_settings.vehicle == "clio4rs") return "Clio 4 RS";
  if (g_settings.vehicle == "megane4rs") return "Megane 4 RS";
  if (g_settings.vehicle == "bmwe8x") return "BMW E8x";
  if (g_settings.vehicle == "bmwe8xturbo") return "BMW E8x 135i/1M";
  return "Generic Boost";
}

static bool adapterAutomatic() {
  return !g_settings.adapterAddress.length() && (!g_settings.adapterName.length() || g_settings.adapterName.equalsIgnoreCase("OBDLink"));
}

static void menuText(int id, char* out, size_t n) {
  char tmp[24];
  switch (id) {
    case 0:
      snprintf(out, n, LV_SYMBOL_CLOSE);
      break;
    case 1:
      snprintf(tmp, sizeof tmp, "%s", vehicleLabel());
      snprintf(out, n, "Car: %s", tmp);
      break;
    case 26:
      if (adapterAutomatic()) snprintf(tmp, sizeof tmp, "Automatic");
      else snprintf(tmp, sizeof tmp, "%s", g_settings.adapterName.length() ? g_settings.adapterName.c_str() : g_settings.adapterAddress.c_str());
      snprintf(out, n, "Adapter: %s", tmp);
      break;
    case 2:
      snprintf(out, n, "Speed: %s", g_settings.speedUnit == "mph" ? "mph" : "km/h");
      break;
    case 3:
      snprintf(out, n, "Boost: %s", g_settings.boostUnit == "kpa" ? "kPa" : g_settings.boostUnit.c_str());
      break;
    case 4:
      snprintf(out, n, "Temperature: °%s", g_settings.tempUnit.c_str());
      break;
    case 23:
    case 24: {
      int limit = id == 23 ? g_settings.oilWarning : g_settings.coolantWarning;
      if (limit) limitText(limit, tmp, sizeof tmp);
      else snprintf(tmp, sizeof tmp, "Off");
      snprintf(out, n, "%s warning: %s", id == 23 ? "Oil" : "Coolant", tmp);
      break;
    }
    case 5:
      snprintf(out, n, "Brightness: %d%%", g_settings.brightness);
      break;
    case 6:
      if (g_settings.startScreen == "last") snprintf(tmp, sizeof tmp, "Last used");
      else if (g_settings.startScreen == "zerosixty") snprintf(tmp, sizeof tmp, "0-60");
      else if (g_settings.startScreen == "faults") snprintf(tmp, sizeof tmp, "Fault codes");
      else if (g_settings.startScreen == "temps" || g_settings.startScreen == "oil" || g_settings.startScreen == "coolant") snprintf(tmp, sizeof tmp, "Oil & coolant");
      else if (g_settings.startScreen == "load" || g_settings.startScreen == "throttle") snprintf(tmp, sizeof tmp, "Load & throttle");
      else if (g_settings.startScreen == "iat") snprintf(tmp, sizeof tmp, "Intake air");
      else snprintf(tmp, sizeof tmp, "%s", g_settings.startScreen.c_str());
      capitalise(tmp);
      snprintf(out, n, "Start: %s", tmp);
      break;
    case 11:
      snprintf(out, n, "Boot animation: %s", g_settings.bootAnimation ? "On" : "Off");
      break;
    case 17:
      snprintf(out, n, "Boot sound: %s", g_settings.bootSound ? "On" : "Off");
      break;
    case 12:
      snprintf(out, n, "Dark mode: %s", g_settings.darkMode ? "On" : "Off");
      break;
    case 13:
      snprintf(out, n, "Theme: %s", THEMES[themeIndex()].label);
      break;
    case 25:
      snprintf(out, n, "Wi-Fi setup");
      break;
    case 22:
      snprintf(out, n, "Auto update: %s", g_settings.update ? "On" : "Off");
      break;
    case 14:
      snprintf(out, n, "Updates: %s", g_settings.updateChannel == "beta" ? "Beta" : "Release");
      break;
    case 15:
      if (updaterReady()) snprintf(out, n, "Restart into %s", updaterReady());
      else snprintf(out, n, "Check for updates now");
      break;
    case 16:
      snprintf(out, n, "Version %s", FW_VERSION);
      break;
    case 19:
      snprintf(out, n, "Flip screen: %s", g_settings.flipScreen ? "On" : "Off");
      break;
    case 21:
      snprintf(out, n, "Shut down");
      break;
    case 20:
      snprintf(out, n, "Top reading: %s", g_settings.topReading ? "On" : "Off");
      break;
    case 27:
      snprintf(out, n, "Engine scan (beta)");
      break;
    case 18:
      snprintf(out, n, "SD logging: %s", !g_sdOk ? "No card" : (g_settings.sdLog ? "On" : "Off"));
      break;
    default: {
      int slot = id - 7;
      snprintf(out, n, "Home slot %d: %s", slot + 1, METRICS[metricIndex(g_settings.homeItems[slot])].label);
      break;
    }
  }
}

static lv_obj_t* makeLabel(lv_obj_t* parent, const lv_font_t* font, lv_color_t col, int x, int y, int w,
                           lv_text_align_t align);

static bool isBetaBuild() {
  const char* b = strrchr(FW_VERSION, 'b');
  return b && b[1] >= '0' && b[1] <= '9';
}

static void updateMenuRows() {
  bool bmw = g_settings.vehicle == "bmwe8x" || g_settings.vehicle == "bmwe8xturbo";
  if (isBetaBuild() && bmw) lv_obj_clear_flag(menuBtn[27], LV_OBJ_FLAG_HIDDEN);
  else lv_obj_add_flag(menuBtn[27], LV_OBJ_FLAG_HIDDEN);
  if (vehicleHasBoost()) lv_obj_clear_flag(menuBtn[3], LV_OBJ_FLAG_HIDDEN);
  else lv_obj_add_flag(menuBtn[3], LV_OBJ_FLAG_HIDDEN);
}

static void refreshMenu() {
  char buf[48];
  updateMenuRows();
  for (int i = 0; i < MENU_ROWS; i++) {
    menuText(i, buf, sizeof buf);
    lv_label_set_text(menuLabel[i], buf);
  }
}

static void armCb(lv_timer_t* t) {
  if (touchPressed()) {
    releasedAt = 0;
    return;
  }
  if (releasedAt == 0) {
    releasedAt = lv_tick_get();
    return;
  }
  if (lv_tick_elaps(releasedAt) > 250) {
    menuArmed = true;
    armTimer = nullptr;
    lv_timer_del(t);
  }
}

static void openMenu() {
  menuArmed = false;
  releasedAt = 0;
  armTimer = lv_timer_create(armCb, 30, nullptr);
  vehicleAtOpen = g_settings.vehicle;
  refreshMenu();
  lv_obj_scroll_to_y(menuObj, 0, LV_ANIM_OFF);
  lv_obj_clear_flag(menuObj, LV_OBJ_FLAG_HIDDEN);
  menuOpen = true;
}

static void closeMenu() {
  if (armTimer) {
    lv_timer_del(armTimer);
    armTimer = nullptr;
  }
  lv_obj_add_flag(menuObj, LV_OBJ_FLAG_HIDDEN);
  menuOpen = false;
  if (settingsSaveTimer) {
    lv_timer_del(settingsSaveTimer);
    settingsSaveTimer = nullptr;
  }
  settingsSave();
  if (curPage == RUN_PAGE) {
    loadBest();
    launchReset(runTargetKph());
  }
  updateWant();
  if (g_settings.vehicle != vehicleAtOpen) {
    Log.println("Vehicle changed, restarting");
    delay(300);
    ESP.restart();
  }
}

static lv_obj_t* makeButton(lv_obj_t* parent, int x, int y, int w, int h, uint32_t colour);

static void fillGradient(uint32_t outerHex, uint32_t centreHex) {
  static uint32_t filledOuter = 0xFFFFFFFF, filledCentre = 0xFFFFFFFF;
  if (!gradBuf || (outerHex == filledOuter && centreHex == filledCentre)) return;
  lv_color_t outer = lv_color_hex(outerHex);
  lv_color_t centre = lv_color_hex(centreHex);
  const float gx = 233.0f, gy = 210.0f, maxd = 246.0f;
  for (int y = 0; y < SCREEN; y++) {
    for (int x = 0; x < SCREEN; x++) {
      float dx = x - gx, dy = y - gy;
      float t = sqrtf(dx * dx + dy * dy) / maxd;
      if (t > 1.0f) t = 1.0f;
      gradBuf[y * SCREEN + x] = lv_color_mix(outer, centre, (uint8_t)(t * 255.0f));
    }
  }
  filledOuter = outerHex;
  filledCentre = centreHex;
  if (gradCanvas) lv_obj_invalidate(gradCanvas);
}

static void applyTheme() {
  bool dark = g_settings.darkMode;
  ThemeColours t = uiTheme();
  lv_obj_set_style_bg_color(lv_scr_act(), lv_color_hex(t.bgOuter), 0);
  if (gradCanvas) {
    if (dark) {
      lv_obj_add_flag(gradCanvas, LV_OBJ_FLAG_HIDDEN);
    } else {
      fillGradient(t.bgOuter, t.bgCentre);
      lv_obj_clear_flag(gradCanvas, LV_OBJ_FLAG_HIDDEN);
    }
  }
  if (menuObj) lv_obj_set_style_bg_color(menuObj, lv_color_hex(t.menuBg), 0);
  if (menuBar) lv_obj_set_style_bg_color(menuBar, lv_color_hex(t.menuBg), 0);
  if (pickObj) lv_obj_set_style_bg_color(pickObj, lv_color_hex(t.menuBg), 0);
  if (ecuObj) lv_obj_set_style_bg_color(ecuObj, lv_color_hex(t.menuBg), 0);
  applyThemeStyles();
}

static void setChannel(const char* channel) {
  g_settings.updateChannel = channel;
  char buf[48];
  menuText(14, buf, sizeof buf);
  lv_label_set_text(menuLabel[14], buf);
  settingsSaveSoon();
}

static void betaCancel(lv_event_t*) { lv_obj_add_flag(betaModal, LV_OBJ_FLAG_HIDDEN); }

static void betaAccept(lv_event_t*) {
  lv_obj_add_flag(betaModal, LV_OBJ_FLAG_HIDDEN);
  setChannel("beta");
}

static lv_obj_t* modalButton(lv_obj_t* parent, const char* text, int y, uint32_t colour, lv_event_cb_t cb) {
  lv_obj_t* b = lv_btn_create(parent);
  lv_obj_set_size(b, 260, 52);
  lv_obj_set_pos(b, 103, y);
  lv_obj_set_style_radius(b, 26, 0);
  styleButton(b, colour == 0x5A1FE0);
  lv_obj_set_style_shadow_width(b, 0, 0);
  lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, nullptr);
  lv_obj_t* l = lv_label_create(b);
  lv_obj_set_style_text_font(l, &lv_font_montserrat_20, 0);
  lv_obj_set_style_text_color(l, lv_color_hex(0xFFFFFF), 0);
  lv_label_set_text(l, text);
  lv_obj_center(l);
  return b;
}

static void buildBetaModal(lv_obj_t* scr) {
  betaModal = lv_obj_create(scr);
  lv_obj_remove_style_all(betaModal);
  lv_obj_set_size(betaModal, SCREEN, SCREEN);
  lv_obj_set_pos(betaModal, 0, 0);
  lv_obj_set_style_bg_color(betaModal, lv_color_hex(0x000000), 0);
  lv_obj_set_style_bg_opa(betaModal, LV_OPA_COVER, 0);
  lv_obj_clear_flag(betaModal, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_t* title = lv_label_create(betaModal);
  lv_obj_set_width(title, 340);
  lv_obj_set_pos(title, 63, 62);
  lv_obj_set_style_text_font(title, &lv_font_montserrat_28, 0);
  lv_obj_set_style_text_color(title, lv_color_hex(0xFF8A5A), 0);
  lv_obj_set_style_text_align(title, LV_TEXT_ALIGN_CENTER, 0);
  lv_label_set_text(title, "BETA");
  lv_obj_t* body = lv_label_create(betaModal);
  lv_obj_set_width(body, 320);
  lv_obj_set_pos(body, 73, 110);
  lv_obj_set_style_text_font(body, &lv_font_montserrat_20, 0);
  lv_obj_set_style_text_color(body, lv_color_hex(0xFFFFFF), 0);
  lv_obj_set_style_text_align(body, LV_TEXT_ALIGN_CENTER, 0);
  lv_label_set_long_mode(body, LV_LABEL_LONG_WRAP);
  lv_label_set_text(body, "Beta versions are test builds. They may be unstable, have bugs, or stop working. Use at your own risk.");
  modalButton(betaModal, "Cancel", 290, 0x5A1FE0, betaCancel);
  modalButton(betaModal, "Use Beta", 352, 0x2A0A78, betaAccept);
  lv_obj_add_flag(betaModal, LV_OBJ_FLAG_HIDDEN);
}

static const uint32_t SHUTDOWN_MIN_MS = 2000;
static const uint32_t SHUTDOWN_MAX_MS = 6000;
static const uint32_t SHUTDOWN_IDLE_MS = 400;
static uint32_t shutdownAt = 0;
static uint32_t shutdownIdleAt = 0;

static void shutdownCb(lv_timer_t*) {
  if (!touchIdle()) shutdownIdleAt = lv_tick_get();
  uint32_t waited = lv_tick_elaps(shutdownAt);
  if (waited < SHUTDOWN_MIN_MS) return;
  if (waited < SHUTDOWN_MAX_MS && !obdStopped()) return;
  if (touchPressed() || lv_tick_elaps(shutdownIdleAt) < SHUTDOWN_IDLE_MS) {
    if (touchPressed() || waited < SHUTDOWN_MAX_MS) return;
  }
  powerOff();
}

static void startShutdown() {
  if (shutdownAt) return;
  Log.println("Shutting down, tap to restart");
  if (settingsSaveTimer) {
    lv_timer_del(settingsSaveTimer);
    settingsSaveTimer = nullptr;
  }
  settingsSave();
  if (pageSaveTimer) {
    lv_timer_del(pageSaveTimer);
    savePageCb(nullptr);
  }
  obdStop();

  lv_obj_t* cover = lv_obj_create(lv_layer_top());
  lv_obj_remove_style_all(cover);
  lv_obj_set_size(cover, SCREEN, SCREEN);
  lv_obj_set_style_bg_color(cover, lv_color_hex(0x000000), 0);
  lv_obj_set_style_bg_opa(cover, LV_OPA_COVER, 0);
  lv_obj_add_flag(cover, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_clear_flag(cover, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_t* title = makeLabel(cover, &lv_font_montserrat_28, LAVENDER, 0, 196, SCREEN, LV_TEXT_ALIGN_CENTER);
  lv_label_set_text(title, "Shutting down");
  lv_obj_t* hint = makeLabel(cover, &lv_font_montserrat_20, lv_color_hex(0xFFFFFF), 0, 244, SCREEN, LV_TEXT_ALIGN_CENTER);
  lv_label_set_text(hint, "Tap the screen to restart");

  shutdownAt = lv_tick_get();
  shutdownIdleAt = shutdownAt;
  lv_timer_create(shutdownCb, 30, nullptr);
}

static const int PICK_AUTOMATIC = -1;
static const int PICK_AGAIN = -2;
static const int PICK_CANCEL = -3;
static const uint32_t PICK_TICK_MS = 100;
static const uint32_t PICK_IDLE_MS = 60000;
static lv_timer_t* pickTimer = nullptr;
static int pickShown = -1;
static bool pickAutoPending = false;
static bool pickClosed = false;

static void closePicker() {
  obdPickEnd();
  pickClosed = true;
  lv_obj_add_flag(pickObj, LV_OBJ_FLAG_HIDDEN);
  char buf[48];
  menuText(26, buf, sizeof buf);
  lv_label_set_text(menuLabel[26], buf);
}

static void chooseAdapter(const String& name, const String& address) {
  g_settings.adapterName = name;
  g_settings.adapterAddress = address;
  Log.printf("Adapter chosen: '%s' [%s]\n", name.c_str(), address.length() ? address.c_str() : "by name");
  settingsSave();
  closePicker();
}

static void pickClick(lv_event_t* e) {
  if (pickClosed) return;
  int id = (int)(intptr_t)lv_event_get_user_data(e);
  if (id == PICK_CANCEL) {
    closePicker();
  } else if (id == PICK_AUTOMATIC) {
    pickAutoPending = true;
  } else if (id == PICK_AGAIN) {
    obdPickSearch();
  } else if (obdPickState() == PICK_DONE && id < obdPickFound().count) {
    const FoundAdapter& a = obdPickFound().items[id];
    chooseAdapter(a.name, a.fixedAddress ? a.address : "");
  }
}

static lv_obj_t* pickText(const char* text, const lv_font_t* font, uint32_t colour) {
  lv_obj_t* l = lv_label_create(pickObj);
  lv_obj_set_width(l, 320);
  lv_obj_set_style_text_font(l, font, 0);
  lv_obj_set_style_text_color(l, lv_color_hex(colour), 0);
  lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
  lv_label_set_text(l, text);
  return l;
}

static void pickRow(const char* text, const char* detail, int id) {
  lv_obj_t* b = makeButton(pickObj, 0, 0, 340, 58, id == PICK_CANCEL ? 0x5A1FE0 : 0x2A0A78);
  lv_obj_add_event_cb(b, pickClick, LV_EVENT_CLICKED, (void*)(intptr_t)id);
  lv_obj_t* l = lv_label_create(b);
  lv_obj_set_style_text_font(l, &lv_font_montserrat_20, 0);
  lv_obj_set_style_text_color(l, lv_color_hex(0xFFFFFF), 0);
  lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
  lv_label_set_long_mode(l, LV_LABEL_LONG_DOT);
  lv_obj_set_size(l, 290, 24);
  lv_label_set_text(l, text);
  lv_obj_align(l, LV_ALIGN_CENTER, 0, detail ? -9 : 0);
  if (!detail) return;
  lv_obj_t* d = lv_label_create(b);
  lv_obj_set_style_text_font(d, &lv_font_montserrat_14, 0);
  lv_obj_set_style_text_color(d, lv_color_hex(0xFFFFFF), 0);
  lv_obj_set_style_text_opa(d, LV_OPA_70, 0);
  lv_label_set_text(d, detail);
  lv_obj_align(d, LV_ALIGN_CENTER, 0, 13);
}

static void buildPickRows(PickState state) {
  lv_obj_clean(pickObj);
  pickText("OBD ADAPTER", &lv_font_montserrat_28, 0xFFFFFF);
  const FoundList& list = obdPickFound();
  const char* status = "Getting ready...";
  if (state == PICK_WAITING && updaterWifiActive()) {
    status = pickAutoPending ? "Switching to Automatic after the update check..." : "Waiting for the update check to finish...";
  } else if (pickAutoPending) status = "Switching to Automatic...";
  else if (state == PICK_SEARCHING) status = "Searching...";
  else if (state == PICK_DONE) status = list.count ? "Tap yours to use it" : "Nothing found. Is it plugged in, with the ignition on?";
  pickText(status, &lv_font_montserrat_20, 0xFFFFFF);
  if (state == PICK_DONE) {
    for (int i = 0; i < list.count; i++) {
      const FoundAdapter& a = list.items[i];
      char detail[48];
      snprintf(detail, sizeof detail, "%s%s", foundSignal(a.rssi), a.current ? ", last used" : "");
      pickRow(foundLabel(a), detail, i);
    }
  }
  pickRow("Automatic", "Uses any adapter, OBDLink first", PICK_AUTOMATIC);
  if (state == PICK_DONE) pickRow("Search again", nullptr, PICK_AGAIN);
  pickRow("Cancel", nullptr, PICK_CANCEL);
  lv_obj_scroll_to_y(pickObj, 0, LV_ANIM_OFF);
}

static int pickView(PickState state) {
  return state + (state == PICK_WAITING && updaterWifiActive() ? 10 : 0) + (pickAutoPending ? 20 : 0);
}

static void pickCb(lv_timer_t* t) {
  if (pickClosed) {
    lv_obj_clean(pickObj);
    pickTimer = nullptr;
    lv_timer_del(t);
    return;
  }
  PickState state = obdPickState();
  if (pickAutoPending && state != PICK_WAITING) {
    chooseAdapter("OBDLink", "");
    return;
  }
  if (lv_disp_get_inactive_time(nullptr) > PICK_IDLE_MS) {
    Log.println("Adapter menu: closing, not touched for a minute");
    closePicker();
    return;
  }
  if (pickView(state) != pickShown) {
    pickShown = pickView(state);
    buildPickRows(state);
  }
}

static void openPicker() {
  pickClosed = false;
  pickAutoPending = false;
  obdPickSearch();
  PickState state = obdPickState();
  pickShown = pickView(state);
  buildPickRows(state);
  lv_obj_clear_flag(pickObj, LV_OBJ_FLAG_HIDDEN);
  if (!pickTimer) pickTimer = lv_timer_create(pickCb, PICK_TICK_MS, nullptr);
}

static lv_timer_t* ecuTimer = nullptr;

static void ecuRefresh() {
  char text[160];
  EcuScanState state = g_ecuScan.state;
  bool logging = g_sdOk && g_settings.sdLog;
  bool running = state == ECUS_RUNNING;
  const char* status = "";
  switch (state) {
    case ECUS_IDLE:
      status = logging ? "Asks the engine computer what it can read, and saves it to the log. Takes a few minutes. Stay parked with the engine running."
                       : "Turn on SD logging first, as the results are saved to the log.";
      break;
    case ECUS_RUNNING: break;
    case ECUS_DONE: status = "Finished. Download the log from Wi-Fi setup."; break;
    case ECUS_STOPPED: status = "Stopped."; break;
    case ECUS_NO_REPLY: status = "The engine computer didn't answer. The log has the details."; break;
    case ECUS_MOVING: status = "Stop the car first."; break;
    case ECUS_NO_SPEED: status = "Can't read the speed. Is the ignition on?"; break;
    case ECUS_OFFLINE: status = "Not connected to the car."; break;
  }
  if (running) {
    snprintf(text, sizeof text, "%s\n%d%%\n%d found", g_ecuScan.stop ? "Stopping..." : "Scanning, stay parked...", (int)g_ecuScan.percent, (int)g_ecuScan.found);
  } else if (state == ECUS_DONE || state == ECUS_STOPPED) {
    snprintf(text, sizeof text, "%s\n%d found", status, (int)g_ecuScan.found);
  } else {
    snprintf(text, sizeof text, "%s", status);
  }
  setText(ecuText, text);
  setText(lv_obj_get_child(ecuStart, 0), running ? "Stop" : state == ECUS_IDLE ? "Start" : "Scan again");
  if (lv_obj_has_flag(ecuStart, LV_OBJ_FLAG_HIDDEN) == logging) {
    if (logging) lv_obj_clear_flag(ecuStart, LV_OBJ_FLAG_HIDDEN);
    else lv_obj_add_flag(ecuStart, LV_OBJ_FLAG_HIDDEN);
  }
  if (lv_obj_has_flag(ecuClose, LV_OBJ_FLAG_HIDDEN) != running) {
    if (running) lv_obj_add_flag(ecuClose, LV_OBJ_FLAG_HIDDEN);
    else lv_obj_clear_flag(ecuClose, LV_OBJ_FLAG_HIDDEN);
  }
}

static void ecuTick(lv_timer_t*) { ecuRefresh(); }

static void ecuStartClick(lv_event_t*) {
  if (g_ecuScan.state == ECUS_RUNNING) {
    g_ecuScan.stop = true;
  } else if (g_live.state != OBD_LIVE) {
    g_ecuScan.state = ECUS_OFFLINE;
  } else {
    g_ecuScan.stop = false;
    g_ecuScan.percent = 0;
    g_ecuScan.found = 0;
    g_ecuScan.state = ECUS_RUNNING;
    g_ecuScan.start = true;
  }
  ecuRefresh();
}

static void ecuCloseClick(lv_event_t*) {
  if (g_ecuScan.state == ECUS_RUNNING) return;
  lv_obj_add_flag(ecuObj, LV_OBJ_FLAG_HIDDEN);
  if (ecuTimer) lv_timer_del(ecuTimer);
  ecuTimer = nullptr;
}

static void openEcuScan() {
  if (g_ecuScan.state != ECUS_RUNNING) g_ecuScan.state = ECUS_IDLE;
  ecuRefresh();
  lv_obj_clear_flag(ecuObj, LV_OBJ_FLAG_HIDDEN);
  if (!ecuTimer) ecuTimer = lv_timer_create(ecuTick, 200, nullptr);
}

static lv_obj_t* ecuLabel(lv_obj_t* parent, const lv_font_t* font, const char* text) {
  lv_obj_t* l = lv_label_create(parent);
  lv_obj_set_style_text_font(l, font, 0);
  lv_obj_set_style_text_color(l, lv_color_hex(0xFFFFFF), 0);
  lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
  lv_label_set_text(l, text);
  return l;
}

static lv_obj_t* ecuButton(const char* text, uint32_t colour, lv_event_cb_t cb) {
  lv_obj_t* b = makeButton(ecuObj, 0, 0, 260, 58, colour);
  lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, nullptr);
  lv_obj_center(ecuLabel(b, &lv_font_montserrat_20, text));
  return b;
}

static void buildEcuScan() {
  ecuLabel(ecuObj, &lv_font_montserrat_28, "ENGINE SCAN");
  ecuText = ecuLabel(ecuObj, &lv_font_montserrat_20, "");
  lv_obj_set_width(ecuText, 340);
  ecuStart = ecuButton("Start", 0x5A1FE0, ecuStartClick);
  ecuClose = ecuButton("Close", 0x2A0A78, ecuCloseClick);
  lv_obj_add_flag(ecuObj, LV_OBJ_FLAG_HIDDEN);
}

template <size_t N>
static int nextStep(const int (&steps)[N], int current) {
  for (int step : steps) {
    if (step > current) return step;
  }
  return steps[0];
}

static void menuClick(lv_event_t* e) {
  if (!menuArmed) return;
  int id = (int)(intptr_t)lv_event_get_user_data(e);
  if (id == 0) {
    closeMenu();
    return;
  }
  if (id == 16) return;
  if (id == 21) {
    startShutdown();
    return;
  }
  if (id == 14) {
    if (g_settings.updateChannel == "beta") setChannel("release");
    else lv_obj_clear_flag(betaModal, LV_OBJ_FLAG_HIDDEN);
    return;
  }
  if (id == 26) {
    openPicker();
    return;
  }
  if (id == 27) {
    openEcuScan();
    return;
  }
  if (id == 25) {
    settingsSave();
    wifiSetupRequest();
    Log.println("Wi-Fi setup requested, restarting");
    delay(300);
    ESP.restart();
    return;
  }
  if (id == 15) {
    settingsSave();
    if (updaterReady()) {
      Log.printf("Restarting into %s\n", updaterReady());
      delay(300);
      ESP.restart();
      return;
    }
    updaterRequestNow();
    Log.println("Update check requested, restarting");
    delay(300);
    ESP.restart();
    return;
  }
  if (id == 1) {
    if (g_settings.vehicle == "generic") g_settings.vehicle = "genericna";
    else if (g_settings.vehicle == "genericna") g_settings.vehicle = "meganers3";
    else if (g_settings.vehicle == "meganers3") g_settings.vehicle = "clio4rs";
    else if (g_settings.vehicle == "clio4rs") g_settings.vehicle = "megane4rs";
    else if (g_settings.vehicle == "megane4rs") g_settings.vehicle = "bmwe8x";
    else if (g_settings.vehicle == "bmwe8x") g_settings.vehicle = "bmwe8xturbo";
    else g_settings.vehicle = "generic";
    updateMenuRows();
  } else if (id == 2) {
    g_settings.speedUnit = g_settings.speedUnit == "mph" ? "kph" : "mph";
  } else if (id == 3) {
    if (g_settings.boostUnit == "bar") g_settings.boostUnit = "psi";
    else if (g_settings.boostUnit == "psi") g_settings.boostUnit = "kpa";
    else g_settings.boostUnit = "bar";
  } else if (id == 4) {
    g_settings.tempUnit = g_settings.tempUnit == "C" ? "F" : "C";
    char row[48];
    for (int i = 23; i <= 24; i++) {
      menuText(i, row, sizeof row);
      lv_label_set_text(menuLabel[i], row);
    }
  } else if (id == 23) {
    g_settings.oilWarning = nextStep(OIL_WARNING_STEPS, g_settings.oilWarning);
    oilAlert = TempAlert();
    updateWant();
  } else if (id == 24) {
    g_settings.coolantWarning = nextStep(COOLANT_WARNING_STEPS, g_settings.coolantWarning);
    coolantAlert = TempAlert();
    updateWant();
  } else if (id == 5) {
    int next = BRIGHTNESS_STEPS[0];
    for (int b : BRIGHTNESS_STEPS) {
      if (b > g_settings.brightness) {
        next = b;
        break;
      }
    }
    g_settings.brightness = next;
    displaySetBrightness(next);
  } else if (id == 6) {
    int cur = 0;
    for (int i = 0; i < START_OPTION_COUNT; i++) {
      if (g_settings.startScreen == START_OPTIONS[i]) cur = i;
    }
    cur = (cur + 1) % START_OPTION_COUNT;
    if (!vehicleHasBoost() && strcmp(START_OPTIONS[cur], "boost") == 0) cur = (cur + 1) % START_OPTION_COUNT;
    g_settings.startScreen = START_OPTIONS[cur];
  } else if (id == 11) {
    g_settings.bootAnimation = !g_settings.bootAnimation;
  } else if (id == 17) {
    g_settings.bootSound = !g_settings.bootSound;
  } else if (id == 19) {
    g_settings.flipScreen = !g_settings.flipScreen;
    displaySetFlipped(g_settings.flipScreen);
  } else if (id == 22) {
    g_settings.update = !g_settings.update;
  } else if (id == 20) {
    g_settings.topReading = !g_settings.topReading;
    updateWant();
  } else if (id == 18) {
    if (!g_sdOk) return;
    g_settings.sdLog = !g_settings.sdLog;
    logApply();
  } else if (id == 12) {
    g_settings.darkMode = !g_settings.darkMode;
    applyTheme();
  } else if (id == 13) {
    g_settings.theme = THEMES[(themeIndex() + 1) % THEME_COUNT].key;
    applyTheme();
  } else {
    int slot = id - 7;
    int next = (metricIndex(g_settings.homeItems[slot]) + 1) % METRIC_COUNT;
    if (!vehicleHasBoost() && next == M_BOOST) next = 1;
    g_settings.homeItems[slot] = METRICS[next].key;
    applyHomeSlots();
    updateWant();
  }
  char buf[48];
  menuText(id, buf, sizeof buf);
  lv_label_set_text(menuLabel[id], buf);
  refreshValues();
  settingsSaveSoon();
}

static void readyBadgeClick(lv_event_t*) {
  if (bootRunning() || menuOpen || !updaterReady()) return;
  settingsSave();
  Log.printf("Restarting into %s\n", updaterReady());
  delay(300);
  ESP.restart();
}

static void rootEvent(lv_event_t* e) {
  if (bootRunning() || menuOpen) return;
  lv_event_code_t code = lv_event_get_code(e);
  if (code == LV_EVENT_GESTURE) {
    lv_dir_t dir = lv_indev_get_gesture_dir(lv_indev_get_act());
    if (dir == LV_DIR_LEFT) showPage(curPage + 1, true, 1);
    else if (dir == LV_DIR_RIGHT) showPage(curPage - 1, true, -1);
  } else if (code == LV_EVENT_LONG_PRESSED) {
    openMenu();
  } else if (code == LV_EVENT_CLICKED && curPage == RUN_PAGE) {
    launchReset(runTargetKph());
    lastStamp = g_live.speedStamp;
  }
}

static void buildBackground(lv_obj_t* scr) {
  lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, 0);
  gradBuf = (lv_color_t*)heap_caps_malloc(SCREEN * SCREEN * sizeof(lv_color_t), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  if (!gradBuf) {
    Log.println("UI: couldn't allocate the gradient, using a flat colour");
    return;
  }
  lv_obj_t* cv = lv_canvas_create(scr);
  lv_canvas_set_buffer(cv, gradBuf, SCREEN, SCREEN, LV_IMG_CF_TRUE_COLOR);
  lv_obj_set_pos(cv, 0, 0);
  gradCanvas = cv;
}

static lv_obj_t* makeContainer(lv_obj_t* parent) {
  lv_obj_t* o = lv_obj_create(parent);
  lv_obj_remove_style_all(o);
  lv_obj_set_size(o, SCREEN, SCREEN);
  lv_obj_set_pos(o, 0, 0);
  lv_obj_clear_flag(o, (lv_obj_flag_t)(LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE));
  return o;
}

static lv_obj_t* makeLabel(lv_obj_t* parent, const lv_font_t* font, lv_color_t col, int x, int y, int w,
                           lv_text_align_t align) {
  lv_obj_t* l = lv_label_create(parent);
  lv_obj_set_width(l, w);
  lv_obj_set_pos(l, x, y);
  lv_obj_set_style_text_font(l, font, 0);
  if (col.full == LAVENDER.full) lv_obj_add_style(l, &stText, 0);
  else if (col.full == lv_color_hex(0xFFFFFF).full) lv_obj_add_style(l, &stValue, 0);
  else lv_obj_set_style_text_color(l, col, 0);
  lv_obj_set_style_text_align(l, align, 0);
  return l;
}

static lv_obj_t* makeIcon(lv_obj_t* parent, const lv_img_dsc_t* src, int x, int y) {
  lv_obj_t* img = lv_img_create(parent);
  lv_img_set_src(img, src);
  lv_obj_set_pos(img, x, y);
  lv_obj_add_style(img, &stIcon, 0);
  lv_obj_set_style_img_recolor_opa(img, LV_OPA_COVER, 0);
  return img;
}

static void buildHomePage(lv_obj_t* scr) {
  pageObj[0] = makeContainer(scr);
  for (int i = 0; i < HOME_SLOTS; i++) {
    int top = 76 + i * 84;
    int m = metricIndex(g_settings.homeItems[i]);
    homeIcon[i] = makeIcon(pageObj[0], METRICS[m].icon, 60, top + 12);
    lv_img_set_pivot(homeIcon[i], 0, 0);
    lv_img_set_zoom(homeIcon[i], 300);
    homeLabel[i] = makeLabel(pageObj[0], &lv_font_montserrat_34, LAVENDER, 132, top + 20, 176, LV_TEXT_ALIGN_LEFT);
    lv_label_set_text(homeLabel[i], METRICS[m].label);
    homeValue[i] = makeLabel(pageObj[0], &lv_font_montserrat_34, lv_color_hex(0xFFFFFF), 170, top + 20, 240, LV_TEXT_ALIGN_RIGHT);
    lv_label_set_text(homeValue[i], "--");
    if (i < HOME_SLOTS - 1) {
      lv_obj_t* line = lv_obj_create(pageObj[0]);
      lv_obj_remove_style_all(line);
      lv_obj_set_size(line, 360, 2);
      lv_obj_set_pos(line, 53, top + 82);
      lv_obj_add_style(line, &stFill, 0);
      lv_obj_set_style_bg_opa(line, LV_OPA_30, 0);
    }
  }
}

static void buildDualRow(lv_obj_t* page, int top, const lv_img_dsc_t* icon, const char* caption, lv_obj_t** value,
                         lv_obj_t** unit, const char* unitText) {
  lv_obj_t* img = makeIcon(page, icon, 64, top + 4);
  lv_img_set_pivot(img, 0, 0);
  lv_img_set_zoom(img, 384);
  lv_obj_t* cap = makeLabel(page, &lv_font_montserrat_20, LAVENDER, 40, top + 80, 120, LV_TEXT_ALIGN_CENTER);
  lv_label_set_text(cap, caption);
  *value = makeLabel(page, &font_digits, lv_color_hex(0xFFFFFF), 150, top, 190, LV_TEXT_ALIGN_RIGHT);
  lv_label_set_text(*value, "--");
  lv_obj_t* u = makeLabel(page, &lv_font_montserrat_28, LAVENDER, 346, top + 58, 70, LV_TEXT_ALIGN_LEFT);
  lv_label_set_text(u, unitText);
  if (unit) *unit = u;
}

static void buildDualPage(lv_obj_t* scr, int idx, const lv_img_dsc_t* iconA, const char* capA, const lv_img_dsc_t* iconB,
                          const char* capB, lv_obj_t** values, lv_obj_t** units, const char* unitText, int topA,
                          int topB) {
  pageObj[idx] = makeContainer(scr);
  buildDualRow(pageObj[idx], topA, iconA, capA, &values[0], units ? &units[0] : nullptr, unitText);
  buildDualRow(pageObj[idx], topB, iconB, capB, &values[1], units ? &units[1] : nullptr, unitText);
  lv_obj_t* line = lv_obj_create(pageObj[idx]);
  lv_obj_remove_style_all(line);
  lv_obj_set_size(line, 300, 2);
  lv_obj_set_pos(line, 83, (topA + topB + 104) / 2 - 1);
  lv_obj_add_style(line, &stFill, 0);
  lv_obj_set_style_bg_opa(line, LV_OPA_30, 0);
}

static void buildMetricPages(lv_obj_t* scr) {
  for (int m = 0; m < METRIC_COUNT; m++) {
    int p = -1;
    for (int i = 1; i < PAGE_COUNT; i++) {
      if (pageMetric(i) == m) p = i;
    }
    if (p < 0) continue;
    pageObj[p] = makeContainer(scr);
    pageTitle[m] = makeLabel(pageObj[p], &lv_font_montserrat_28, LAVENDER, 0, 114, SCREEN, LV_TEXT_ALIGN_CENTER);
    lv_obj_set_style_text_letter_space(pageTitle[m], 5, 0);
    lv_label_set_text(pageTitle[m], METRICS[m].label);
    pageValue[m] = makeLabel(pageObj[p], &font_digits, lv_color_hex(0xFFFFFF), 0, 148, SCREEN, LV_TEXT_ALIGN_CENTER);
    lv_label_set_text(pageValue[m], "--");
  }
  buildDualPage(scr, TEMPS_PAGE, &iconOil, "OIL", &iconCoolant, "COOLANT", tempsValue, tempsUnit, "°C", 100, 232);
  buildDualPage(scr, LOAD_PAGE, &iconLoad, "LOAD", &iconThrottle, "THROTTLE", loadValue, nullptr, "%", 92, 216);
  stripOilIcon = makeIcon(scr, &iconOil, 96, 343);
  stripOilVal = makeLabel(scr, &lv_font_montserrat_28, lv_color_hex(0xFFFFFF), 150, 349, 80, LV_TEXT_ALIGN_LEFT);
  stripCoolIcon = makeIcon(scr, &iconCoolant, 244, 343);
  stripCoolVal = makeLabel(scr, &lv_font_montserrat_28, lv_color_hex(0xFFFFFF), 298, 349, 80, LV_TEXT_ALIGN_LEFT);
  lv_label_set_text(stripOilVal, "--°");
  lv_label_set_text(stripCoolVal, "--°");
}

static void buildRunPage(lv_obj_t* scr) {
  pageObj[RUN_PAGE] = makeContainer(scr);
  runTitle = makeLabel(pageObj[RUN_PAGE], &lv_font_montserrat_28, LAVENDER, 0, 114, SCREEN, LV_TEXT_ALIGN_CENTER);
  lv_obj_set_style_text_letter_space(runTitle, 5, 0);
  runValue = makeLabel(pageObj[RUN_PAGE], &font_digits, lv_color_hex(0xFFFFFF), 0, 148, SCREEN, LV_TEXT_ALIGN_CENTER);
  lv_label_set_text(runValue, "0.00");
  runStatus = makeLabel(pageObj[RUN_PAGE], &lv_font_montserrat_20, lv_color_hex(0xFFFFFF), 0, 300, SCREEN, LV_TEXT_ALIGN_CENTER);
  runBest = makeLabel(pageObj[RUN_PAGE], &lv_font_montserrat_28, LAVENDER, 0, 345, SCREEN, LV_TEXT_ALIGN_CENTER);
  lv_label_set_text(runTitle, "0-60  MPH");
  lv_label_set_text(runStatus, "");
  lv_label_set_text(runBest, "");
}

static lv_obj_t* makeButton(lv_obj_t* parent, int x, int y, int w, int h, uint32_t colour) {
  lv_obj_t* b = lv_btn_create(parent);
  lv_obj_set_size(b, w, h);
  lv_obj_set_pos(b, x, y);
  lv_obj_set_style_radius(b, h / 2, 0);
  styleButton(b, colour == 0x5A1FE0);
  lv_obj_set_style_shadow_width(b, 0, 0);
  return b;
}

static void buildFaultPage(lv_obj_t* scr) {
  pageObj[FAULT_PAGE] = makeContainer(scr);
  faultIcon = makeIcon(pageObj[FAULT_PAGE], &iconEngine, 209, 190);
  lv_obj_t* title = makeLabel(pageObj[FAULT_PAGE], &lv_font_montserrat_28, LAVENDER, 0, 96, SCREEN, LV_TEXT_ALIGN_CENTER);
  lv_obj_set_style_text_letter_space(title, 5, 0);
  lv_label_set_text(title, "FAULT CODES");
  faultStatus = makeLabel(pageObj[FAULT_PAGE], &lv_font_montserrat_20, lv_color_hex(0xFFFFFF), 0, 138, SCREEN, LV_TEXT_ALIGN_CENTER);
  lv_label_set_text(faultStatus, "Press Scan");
  faultCodes = makeLabel(pageObj[FAULT_PAGE], &lv_font_montserrat_28, lv_color_hex(0xFFFFFF), 63, 170, 340, LV_TEXT_ALIGN_CENTER);
  lv_label_set_text(faultCodes, "");
  faultLight = makeLabel(pageObj[FAULT_PAGE], &lv_font_montserrat_16, LAVENDER, 0, 393, SCREEN, LV_TEXT_ALIGN_CENTER);
  lv_label_set_text(faultLight, "");

  lv_obj_t* scanBtn = makeButton(pageObj[FAULT_PAGE], 103, 262, 260, 56, 0x5A1FE0);
  lv_obj_add_event_cb(scanBtn, scanEvent, LV_EVENT_CLICKED, nullptr);
  lv_obj_t* scanLbl = lv_label_create(scanBtn);
  lv_obj_set_style_text_font(scanLbl, &lv_font_montserrat_20, 0);
  lv_obj_set_style_text_color(scanLbl, lv_color_hex(0xFFFFFF), 0);
  lv_label_set_text(scanLbl, "Scan");
  lv_obj_center(scanLbl);

  clearBtn = makeButton(pageObj[FAULT_PAGE], 103, 332, 260, 56, 0x2A0A78);
  lv_obj_add_event_cb(clearBtn, clearEvent, LV_EVENT_ALL, nullptr);
  clearBar = lv_bar_create(clearBtn);
  lv_obj_set_size(clearBar, 260, 56);
  lv_obj_center(clearBar);
  lv_bar_set_range(clearBar, 0, 100);
  lv_bar_set_value(clearBar, 0, LV_ANIM_OFF);
  lv_obj_set_style_bg_opa(clearBar, LV_OPA_TRANSP, LV_PART_MAIN);
  lv_obj_set_style_radius(clearBar, 28, LV_PART_MAIN);
  lv_obj_set_style_radius(clearBar, 28, LV_PART_INDICATOR);
  lv_obj_set_style_bg_color(clearBar, lv_color_hex(0xFF5A5A), LV_PART_INDICATOR);
  lv_obj_clear_flag(clearBar, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_t* clearLbl = lv_label_create(clearBtn);
  lv_obj_set_style_text_font(clearLbl, &lv_font_montserrat_20, 0);
  lv_obj_set_style_text_color(clearLbl, lv_color_hex(0xFFFFFF), 0);
  lv_label_set_text(clearLbl, "Hold to clear");
  lv_obj_center(clearLbl);
}

static LinkIcon makeLink(lv_obj_t* parent, const char* symbol) {
  LinkIcon link = {nullptr, nullptr, -1};
  link.box = lv_obj_create(parent);
  lv_obj_remove_style_all(link.box);
  lv_obj_set_size(link.box, 20, 20);
  lv_obj_clear_flag(link.box, (lv_obj_flag_t)(LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE));
  lv_obj_t* glyph = makeLabel(link.box, &lv_font_montserrat_16, LAVENDER, 0, 0, LV_SIZE_CONTENT, LV_TEXT_ALIGN_CENTER);
  lv_label_set_text(glyph, symbol);
  lv_obj_center(glyph);
  link.cross = lv_line_create(link.box);
  lv_line_set_points(link.cross, CROSS_POINTS, 2);
  lv_obj_set_style_line_width(link.cross, 2, 0);
  lv_obj_set_style_line_rounded(link.cross, true, 0);
  lv_obj_set_style_line_color(link.cross, lv_color_hex(CROSS_COLOUR), 0);
  lv_obj_set_pos(link.cross, 0, 0);
  return link;
}

static void buildChrome(lv_obj_t* scr) {
  statusLbl = makeLabel(scr, &lv_font_montserrat_20, lv_color_hex(0xFFFFFF), 0, 60, SCREEN, LV_TEXT_ALIGN_CENTER);
  lv_label_set_text(statusLbl, "");
  lv_obj_t* row = lv_obj_create(scr);
  lv_obj_remove_style_all(row);
  lv_obj_set_size(row, 250, 26);
  lv_obj_set_pos(row, (SCREEN - 250) / 2, 32);
  lv_obj_clear_flag(row, (lv_obj_flag_t)(LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE));
  lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
  lv_obj_set_flex_align(row, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_set_style_pad_column(row, 6, 0);
  btLink = makeLink(row, LV_SYMBOL_BLUETOOTH);
  wifiLink = makeLink(row, LV_SYMBOL_WIFI);
  lv_obj_add_flag(wifiLink.box, LV_OBJ_FLAG_HIDDEN);
  if (isBetaBuild()) {
    lv_obj_t* badge = lv_obj_create(row);
    lv_obj_remove_style_all(badge);
    lv_obj_set_size(badge, 26, 26);
    lv_obj_set_style_radius(badge, LV_RADIUS_CIRCLE, 0);
    lv_obj_add_style(badge, &stBtnMain, 0);
    lv_obj_set_style_bg_opa(badge, LV_OPA_COVER, 0);
    lv_obj_clear_flag(badge, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_t* glyph = lv_img_create(badge);
    lv_img_set_src(glyph, &iconBeta);
    lv_obj_set_style_img_recolor(glyph, lv_color_hex(0xFFFFFF), 0);
    lv_obj_set_style_img_recolor_opa(glyph, LV_OPA_COVER, 0);
    lv_obj_align(glyph, LV_ALIGN_CENTER, 0, 1);
  }
  readyBadge = lv_obj_create(row);
  lv_obj_remove_style_all(readyBadge);
  lv_obj_set_size(readyBadge, 26, 26);
  lv_obj_set_style_radius(readyBadge, LV_RADIUS_CIRCLE, 0);
  lv_obj_add_style(readyBadge, &stBtnMain, 0);
  lv_obj_set_style_bg_opa(readyBadge, LV_OPA_COVER, 0);
  lv_obj_add_flag(readyBadge, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_set_ext_click_area(readyBadge, 12);
  lv_obj_add_event_cb(readyBadge, readyBadgeClick, LV_EVENT_CLICKED, nullptr);
  lv_obj_t* arrow = lv_label_create(readyBadge);
  lv_obj_set_style_text_font(arrow, &lv_font_montserrat_16, 0);
  lv_obj_set_style_text_color(arrow, lv_color_hex(0xFFFFFF), 0);
  lv_label_set_text(arrow, LV_SYMBOL_DOWNLOAD);
  lv_obj_center(arrow);
  lv_obj_add_flag(readyBadge, LV_OBJ_FLAG_HIDDEN);
  topIcon = makeIcon(row, &iconOutside, 0, 0);
  topLbl = makeLabel(row, &lv_font_montserrat_20, LAVENDER, 0, 0, LV_SIZE_CONTENT, LV_TEXT_ALIGN_LEFT);
  lv_label_set_text(topLbl, "");
  lv_obj_add_flag(topIcon, LV_OBJ_FLAG_HIDDEN);
  lv_obj_add_flag(topLbl, LV_OBJ_FLAG_HIDDEN);
  int dots = 0;
  for (int i = 0; i < PAGE_COUNT; i++) dots += pageEnabled(i);
  int startX = SCREEN / 2 - (dots * 10 + (dots - 1) * 6) / 2;
  int slot = 0;
  for (int i = 0; i < PAGE_COUNT; i++) {
    dotObj[i] = lv_obj_create(scr);
    lv_obj_remove_style_all(dotObj[i]);
    lv_obj_set_size(dotObj[i], 10, 10);
    lv_obj_set_pos(dotObj[i], startX + slot * 16, 418);
    if (pageEnabled(i)) slot++;
    else lv_obj_add_flag(dotObj[i], LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_style_radius(dotObj[i], LV_RADIUS_CIRCLE, 0);
    lv_obj_add_style(dotObj[i], &stFill, 0);
    lv_obj_set_style_bg_opa(dotObj[i], LV_OPA_30, 0);
    lv_obj_clear_flag(dotObj[i], LV_OBJ_FLAG_CLICKABLE);
  }
}

static lv_obj_t* makeMenuPanel(lv_obj_t* scr) {
  lv_obj_t* o = lv_obj_create(scr);
  lv_obj_remove_style_all(o);
  lv_obj_set_size(o, SCREEN, SCREEN);
  lv_obj_set_pos(o, 0, 0);
  lv_obj_set_style_bg_color(o, lv_color_hex(0x0D0620), 0);
  lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
  lv_obj_set_flex_flow(o, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_flex_align(o, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_set_style_pad_top(o, 90, 0);
  lv_obj_set_style_pad_bottom(o, 90, 0);
  lv_obj_set_style_pad_row(o, 12, 0);
  lv_obj_set_scroll_dir(o, LV_DIR_VER);
  lv_obj_set_scrollbar_mode(o, LV_SCROLLBAR_MODE_OFF);
  return o;
}

static void buildMenu(lv_obj_t* scr) {
  menuObj = makeMenuPanel(scr);
  menuBar = lv_obj_create(menuObj);
  lv_obj_remove_style_all(menuBar);
  lv_obj_add_flag(menuBar, LV_OBJ_FLAG_FLOATING);
  lv_obj_set_size(menuBar, SCREEN, 84);
  lv_obj_align(menuBar, LV_ALIGN_TOP_MID, 0, -90);
  lv_obj_set_style_bg_color(menuBar, lv_color_hex(0x0D0620), 0);
  lv_obj_set_style_bg_opa(menuBar, LV_OPA_COVER, 0);
  for (int row = 0; row < MENU_ROWS; row++) {
    int i = MENU_ORDER[row];
    lv_obj_t* b = lv_btn_create(i == 0 ? menuBar : menuObj);
    lv_obj_set_size(b, i == 0 ? 60 : 340, i == 0 ? 60 : 58);
    lv_obj_set_style_radius(b, i == 0 ? 30 : 29, 0);
    if (i == 0) lv_obj_align(b, LV_ALIGN_TOP_MID, 0, 14);
    styleButton(b, i == 0);
    menuBtn[i] = b;
    if (i == 16) {
      lv_obj_set_style_bg_opa(b, LV_OPA_TRANSP, 0);
      lv_obj_clear_flag(b, LV_OBJ_FLAG_CLICKABLE);
    }
    lv_obj_set_style_shadow_width(b, 0, 0);
    lv_obj_add_event_cb(b, menuClick, LV_EVENT_CLICKED, (void*)(intptr_t)i);
    menuLabel[i] = lv_label_create(b);
    lv_obj_set_style_text_font(menuLabel[i], &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(menuLabel[i], lv_color_hex(0xFFFFFF), 0);
    lv_obj_center(menuLabel[i]);
  }
  lv_obj_set_style_text_font(menuLabel[0], &lv_font_montserrat_28, 0);
  lv_obj_move_foreground(menuBar);
  refreshMenu();
  lv_obj_add_flag(menuObj, LV_OBJ_FLAG_HIDDEN);
  pickObj = makeMenuPanel(scr);
  lv_obj_add_flag(pickObj, LV_OBJ_FLAG_HIDDEN);
  ecuObj = makeMenuPanel(scr);
  buildEcuScan();
  buildBetaModal(scr);
}

static void buildWarning() {
  warningObj = lv_obj_create(lv_layer_top());
  lv_obj_remove_style_all(warningObj);
  lv_obj_set_size(warningObj, SCREEN, SCREEN);
  lv_obj_set_style_bg_color(warningObj, lv_color_hex(0xB00000), 0);
  lv_obj_set_style_bg_opa(warningObj, LV_OPA_COVER, 0);
  lv_obj_add_flag(warningObj, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_clear_flag(warningObj, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_add_event_cb(warningObj, warningClick, LV_EVENT_CLICKED, nullptr);
  warningIcon = lv_img_create(warningObj);
  lv_img_set_src(warningIcon, &iconOil);
  lv_obj_set_style_img_recolor(warningIcon, lv_color_hex(0xFFFFFF), 0);
  lv_obj_set_style_img_recolor_opa(warningIcon, LV_OPA_COVER, 0);
  lv_obj_align(warningIcon, LV_ALIGN_TOP_MID, 0, 48);
  auto text = [](const lv_font_t* font, int y, const char* s) {
    lv_obj_t* l = lv_label_create(warningObj);
    lv_obj_set_width(l, SCREEN);
    lv_obj_set_pos(l, 0, y);
    lv_obj_set_style_text_font(l, font, 0);
    lv_obj_set_style_text_color(l, lv_color_hex(0xFFFFFF), 0);
    lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
    lv_label_set_text(l, s);
    return l;
  };
  warningTitle = text(&lv_font_montserrat_34, 112, "");
  warningValue = text(&font_digits, 158, "--");
  warningLimit = text(&lv_font_montserrat_28, 302, "");
  text(&lv_font_montserrat_20, 372, "Tap to clear");
  lv_obj_add_flag(warningObj, LV_OBJ_FLAG_HIDDEN);
}

static int startPage() {
  const String& s = g_settings.startScreen;
  if (s == "home") return 0;
  if (s == "last") {
    int p = 0;
    Preferences pr;
    if (pr.begin("ventpuck", true)) {
      p = pr.getInt("lastPage", 0);
      pr.end();
    }
    return (p >= 0 && p < PAGE_COUNT && pageEnabled(p)) ? p : 0;
  }
  if (s == "zerosixty") return RUN_PAGE;
  if (s == "faults") return FAULT_PAGE;
  if (s == "temps" || s == "oil" || s == "coolant") return TEMPS_PAGE;
  if (s == "load" || s == "throttle") return LOAD_PAGE;
  for (int i = 1; i < PAGE_COUNT; i++) {
    if (pageMetric(i) >= 0 && s == METRICS[pageMetric(i)].key) return pageEnabled(i) ? i : 0;
  }
  return 0;
}

void uiBuild(lv_obj_t* scr) {
  initThemeStyles();
  applyThemeStyles();
  fixHomeSlots();
  buildBackground(scr);
  buildHomePage(scr);
  buildMetricPages(scr);
  buildRunPage(scr);
  buildFaultPage(scr);
  buildChrome(scr);
  buildMenu(scr);
  buildWarning();
  applyTheme();
  lv_obj_add_flag(scr, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_event_cb(scr, rootEvent, LV_EVENT_ALL, nullptr);
  runTimer = lv_timer_create(runCb, 20, nullptr);
  lv_timer_pause(runTimer);
  faultTimer = lv_timer_create(faultCb, 30, nullptr);
  lv_timer_pause(faultTimer);
  showPage(startPage(), false);
  lv_timer_create(refreshCb, 50, nullptr);
}
