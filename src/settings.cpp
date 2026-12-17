// Copyright © Charlie Howard 2026 All rights reserved
#include "settings.h"
#include "sdlog.h"
#include "wifiKeep.h"
#include "FS.h"
#include "SD_MMC.h"
#include "esp_heap_caps.h"
#include <Preferences.h>

// SD pins
#define SD_CLK_PIN 2
#define SD_CMD_PIN 1
#define SD_D0_PIN 3

Settings g_settings;
bool g_sdOk = false;
uint8_t* g_logoPng = nullptr;
size_t g_logoLen = 0;

static bool mountSd() {
  if (!SD_MMC.setPins(SD_CLK_PIN, SD_CMD_PIN, SD_D0_PIN, -1, -1, -1)) {
    Log.println("SD: pin setup failed, using defaults");
    return false;
  }
  if (!SD_MMC.begin("/sdcard", true, false)) {
    Log.println("SD: no card (or unreadable), using defaults");
    return false;
  }
  if (SD_MMC.cardType() == CARD_NONE) {
    Log.println("SD: no card, using defaults");
    return false;
  }
  Log.println("SD: card mounted");
  return true;
}

static bool parseBool(String v, bool def) {
  v.trim();
  v.toLowerCase();
  if (v == "true" || v == "1" || v == "yes" || v == "on") return true;
  if (v == "false" || v == "0" || v == "no" || v == "off") return false;
  return def;
}

static bool parseColour(String v, uint32_t& out) {
  v.trim();
  if (v.startsWith("#")) v.remove(0, 1);
  else if (v.startsWith("0x") || v.startsWith("0X")) v.remove(0, 2);
  if (v.length() != 6) return false;
  for (size_t i = 0; i < 6; i++) {
    if (!isxdigit((unsigned char)v[i])) return false;
  }
  out = (uint32_t)strtoul(v.c_str(), nullptr, 16);
  return true;
}

static const char* METRIC_KEYS[] = {"boost", "oil", "coolant", "rpm", "speed", "voltage", "iat", "load", "throttle"};

static bool metricKeyValid(const String& k) {
  for (const char* m : METRIC_KEYS) {
    if (k == m) return true;
  }
  return false;
}

static void parseHomeItems(String val) {
  int slot = 0;
  int start = 0;
  while (slot < 4 && start <= (int)val.length()) {
    int comma = val.indexOf(',', start);
    String item = comma < 0 ? val.substring(start) : val.substring(start, comma);
    item.trim();
    item.toLowerCase();
    if (metricKeyValid(item)) g_settings.homeItems[slot] = item;
    slot++;
    if (comma < 0) break;
    start = comma + 1;
  }
}

static int parseWarning(const String& v, int def) {
  if (!parseBool(v, true)) return 0;
  int c = v.toInt();
  return c >= 60 && c <= 160 ? c : def;
}

static const char* SETTING_KEYS[] = {"update", "ssid", "password", "ssid2", "password2", "ssid3", "password3", "ssid4", "password4", "ssid5", "password5", "colour1", "colour2", "speed_unit", "boost_unit",
                                     "temp_unit", "brightness", "flip_screen", "boot_animation", "boot_sound", "vehicle", "start_screen", "home_items", "dark_mode", "top_reading", "update_channel", "theme", "sd_log", "adapter_name", "adapter_address", "oil_warning", "coolant_warning"};

static bool wifiKey(const String& k, int* slot, bool* isPassword) {
  String rest;
  if (k.startsWith("ssid")) {
    *isPassword = false;
    rest = k.substring(4);
  } else if (k.startsWith("password")) {
    *isPassword = true;
    rest = k.substring(8);
  } else {
    return false;
  }
  if (rest.length() == 0) {
    *slot = 0;
    return true;
  }
  if (rest.length() != 1 || rest[0] < '2' || rest[0] > '0' + WIFI_SLOTS) return false;
  *slot = rest[0] - '1';
  return true;
}

static String quoteIfNeeded(const String& v) {
  if (!v.length()) return v;
  bool spaces = v.startsWith(" ") || v.endsWith(" ");
  bool quotes = v.length() >= 2 && v.startsWith("\"") && v.endsWith("\"");
  return spaces || quotes ? "\"" + v + "\"" : v;
}

static String iniValue(const char* key) {
  String k = key;
  char buf[16];
  if (k == "update") return g_settings.update ? "true" : "false";
  if (k == "update_channel") return g_settings.updateChannel;
  if (k == "theme") return g_settings.theme;
  int wifiSlot;
  bool wifiPw;
  if (wifiKey(k, &wifiSlot, &wifiPw)) return quoteIfNeeded(wifiPw ? g_settings.wifiPassword[wifiSlot] : g_settings.wifiSsid[wifiSlot]);
  if (k == "colour1") {
    snprintf(buf, sizeof buf, "#%06X", (unsigned)g_settings.colour1);
    return String(buf);
  }
  if (k == "colour2") {
    snprintf(buf, sizeof buf, "#%06X", (unsigned)g_settings.colour2);
    return String(buf);
  }
  if (k == "speed_unit") return g_settings.speedUnit;
  if (k == "boost_unit") return g_settings.boostUnit;
  if (k == "temp_unit") return g_settings.tempUnit;
  if (k == "brightness") return String(g_settings.brightness);
  if (k == "flip_screen") return g_settings.flipScreen ? "true" : "false";
  if (k == "boot_animation") return g_settings.bootAnimation ? "true" : "false";
  if (k == "boot_sound") return g_settings.bootSound ? "true" : "false";
  if (k == "dark_mode") return g_settings.darkMode ? "true" : "false";
  if (k == "top_reading") return g_settings.topReading ? "true" : "false";
  if (k == "sd_log") return g_settings.sdLog ? "true" : "false";
  if (k == "oil_warning") return g_settings.oilWarning ? String(g_settings.oilWarning) : String("off");
  if (k == "coolant_warning") return g_settings.coolantWarning ? String(g_settings.coolantWarning) : String("off");
  if (k == "vehicle") return g_settings.vehicle;
  if (k == "adapter_name") return quoteIfNeeded(g_settings.adapterName);
  if (k == "adapter_address") return g_settings.adapterAddress;
  if (k == "start_screen") return g_settings.startScreen;
  if (k == "home_items") {
    return g_settings.homeItems[0] + "," + g_settings.homeItems[1] + "," + g_settings.homeItems[2] + "," +
           g_settings.homeItems[3];
  }
  return "";
}

bool vehicleHasBoost() { return g_settings.vehicle != "genericna" && g_settings.vehicle != "bmwe8x"; }

int wifiCount() {
  int n = 0;
  for (int i = 0; i < WIFI_SLOTS; i++) {
    if (g_settings.wifiSsid[i].length() > 0) n++;
  }
  return n;
}

static bool hasControlChars(const String& v) {
  for (size_t i = 0; i < v.length(); i++) {
    if ((uint8_t)v[i] < 0x20 || v[i] == 0x7F) return true;
  }
  return false;
}

const char* settingsAddWifi(const String& ssid, const String& password) {
  if (ssid.length() == 0) return "Enter the network name.";
  if (ssid.length() > 32 || hasControlChars(ssid)) return "That network name isn't valid.";
  if (password.length() > 0 && password.length() < 8) return "The password must be at least 8 characters.";
  if (password.length() > 64 || hasControlChars(password)) return "That password isn't valid.";
  int slot = -1;
  for (int i = WIFI_SLOTS - 1; i >= 0; i--) {
    if (g_settings.wifiSsid[i].length() == 0) slot = i;
  }
  for (int i = 0; i < WIFI_SLOTS; i++) {
    if (g_settings.wifiSsid[i] == ssid) slot = i;
  }
  if (slot < 0) return "There's no room for another network. Remove one first.";
  g_settings.wifiSsid[slot] = ssid;
  g_settings.wifiPassword[slot] = password;
  return nullptr;
}

bool settingsRemoveWifi(const String& ssid) {
  bool removed = false;
  for (int i = 0; i < WIFI_SLOTS; i++) {
    if (ssid.length() == 0 || g_settings.wifiSsid[i] != ssid) continue;
    g_settings.wifiSsid[i] = "";
    g_settings.wifiPassword[i] = "";
    removed = true;
  }
  return removed;
}

static void applyKey(String key, String val) {
  key.trim();
  key.toLowerCase();
  val.trim();
  if (val.length() >= 2 && val.startsWith("\"") && val.endsWith("\"")) val = val.substring(1, val.length() - 1);

  int wifiSlot;
  bool wifiPw;
  if (wifiKey(key, &wifiSlot, &wifiPw)) {
    if (wifiPw) g_settings.wifiPassword[wifiSlot] = val;
    else g_settings.wifiSsid[wifiSlot] = val;
    return;
  }

  if (key == "update") {
    g_settings.update = parseBool(val, false);
  } else if (key == "theme" || key == "accent") {
    val.toLowerCase();
    val.replace(" ", "");
    val.replace("_", "");
    static const char* names[] = {"purple", "blue", "cyan", "green", "yellow", "orange", "red", "pink", "white", "bmw", "bmwmodern", "bmwsport"};
    for (const char* n : names) {
      if (val == n) g_settings.theme = val;
    }
  } else if (key == "update_channel") {
    val.toLowerCase();
    if (val == "release" || val == "beta") g_settings.updateChannel = val;
  } else if (key == "colour1" || key == "color1") {
    if (!parseColour(val, g_settings.colour1)) Log.printf("Settings: bad colour1 '%s', keeping default\n", val.c_str());
  } else if (key == "colour2" || key == "color2") {
    if (!parseColour(val, g_settings.colour2)) Log.printf("Settings: bad colour2 '%s', keeping default\n", val.c_str());
  } else if (key == "speed_unit") {
    val.toLowerCase();
    if (val == "mph" || val == "kph") g_settings.speedUnit = val;
  } else if (key == "boost_unit") {
    val.toLowerCase();
    if (val == "bar" || val == "psi" || val == "kpa") g_settings.boostUnit = val;
  } else if (key == "temp_unit") {
    val.toUpperCase();
    if (val == "C" || val == "F") g_settings.tempUnit = val;
  } else if (key == "brightness") {
    int b = val.toInt();
    g_settings.brightness = b < 5 ? 5 : (b > 100 ? 100 : b);
  } else if (key == "flip_screen") {
    g_settings.flipScreen = parseBool(val, false);
  } else if (key == "boot_animation") {
    g_settings.bootAnimation = parseBool(val, true);
  } else if (key == "boot_sound") {
    g_settings.bootSound = parseBool(val, true);
  } else if (key == "dark_mode") {
    g_settings.darkMode = parseBool(val, true);
  } else if (key == "top_reading") {
    g_settings.topReading = parseBool(val, true);
  } else if (key == "sd_log") {
    g_settings.sdLog = parseBool(val, false);
  } else if (key == "oil_warning") {
    g_settings.oilWarning = parseWarning(val, g_settings.oilWarning);
  } else if (key == "coolant_warning") {
    g_settings.coolantWarning = parseWarning(val, g_settings.coolantWarning);
  } else if (key == "vehicle") {
    val.toLowerCase();
    if (val == "renault") val = "meganers3";
    if (val == "generic" || val == "genericna" || val == "meganers3" || val == "clio4rs" || val == "megane4rs" || val == "bmwe8x" || val == "bmwe8xturbo") g_settings.vehicle = val;
  } else if (key == "adapter_name") {
    g_settings.adapterName = val;
  } else if (key == "adapter_address") {
    val.toLowerCase();
    if (val.length() == 0 || val.length() == 17) g_settings.adapterAddress = val;
  } else if (key == "start_screen") {
    val.toLowerCase();
    if (val == "last" || val == "home" || val == "zerosixty" || val == "faults" || val == "temps" || metricKeyValid(val)) g_settings.startScreen = val;
  } else if (key == "home_items") {
    parseHomeItems(val);
  } else if (key.length()) {
    Log.printf("Settings: unknown key '%s' ignored\n", key.c_str());
  }
}

static int loadSettingsFile() {
  String savedSsid[WIFI_SLOTS], savedPassword[WIFI_SLOTS];
  bool given[WIFI_SLOTS] = {false};
  for (int i = 0; i < WIFI_SLOTS; i++) {
    savedSsid[i] = g_settings.wifiSsid[i];
    savedPassword[i] = g_settings.wifiPassword[i];
    g_settings.wifiPassword[i] = "";
  }
  File f = SD_MMC.open("/settings.ini", FILE_READ);
  if (!f) {
    Log.println("Settings: couldn't open settings.ini, using the settings saved on the gauge");
    for (int i = 0; i < WIFI_SLOTS; i++) g_settings.wifiPassword[i] = savedPassword[i];
    return 0;
  }
  while (f.available()) {
    String line = f.readStringUntil('\n');
    line.replace("\r", "");
    line.trim();
    if (line.length() == 0 || line.startsWith("#") || line.startsWith(";")) continue;
    int eq = line.indexOf('=');
    if (eq <= 0) continue;
    applyKey(line.substring(0, eq), line.substring(eq + 1));
  }
  f.close();
  int onCard = 0;
  for (int i = 0; i < WIFI_SLOTS; i++) {
    given[i] = g_settings.wifiPassword[i].length() > 0;
    if (given[i]) onCard++;
  }
  wifiKeepPasswords(savedSsid, savedPassword, g_settings.wifiSsid, g_settings.wifiPassword, given, WIFI_SLOTS);
  Log.println("Settings: loaded settings.ini");
  return onCard;
}

static bool savedOnGauge(const char* key) {
  Preferences p;
  if (!p.begin("ventpuck", true)) return false;
  bool same = p.isKey(key) && p.getString(key) == iniValue(key);
  p.end();
  return same;
}

static bool writePassword(File& f, const char* key) {
  String value = iniValue(key);
  if (value.length() && savedOnGauge(key)) {
    f.printf("# %s is saved on the gauge, not here. To change it, add a line with %s= and the new one\n", key, key);
    return true;
  }
  f.printf("%s=%s\n", key, value.c_str());
  return !value.length();
}

static bool writeIniTo(const char* path) {
  File f = SD_MMC.open(path, FILE_WRITE);
  if (!f) return false;
  f.print("# VentPuck settings. All optional, and missing values use the defaults.\n");
  f.print("# Comments must be on their own line, because hex colours start with #.\n");
  f.print("# These can also be changed from the on-screen menu: press and hold on any screen.\n\n");
  f.print("# Vehicle: meganers3 (Renault Megane RS Mk3), clio4rs (Renault Clio RS Mk4), megane4rs (Renault Megane RS Mk4) - all three add engine ECU readings such as oil temp, bmwe8x (BMW 1 Series E8x, standard OBD for now, no boost screen), bmwe8xturbo (BMW 135i / 1M, same as bmwe8x with the boost screen), generic (standard OBD only) or genericna (standard OBD, no boost screen)\n");
  f.printf("vehicle=%s\n\n", iniValue("vehicle").c_str());
  f.print("# Adapter: part of the OBD adapter's Bluetooth name (not case sensitive). With OBDLink, any other BLE OBD adapter is used if there isn't one. Leave it empty to use the first BLE OBD adapter it finds\n");
  f.printf("adapter_name=%s\n", iniValue("adapter_name").c_str());
  f.print("# Adapter address: set when you choose an adapter in the menu, and then only that one is used. Leave it empty to go by the name\n");
  f.printf("adapter_address=%s\n\n", iniValue("adapter_address").c_str());
  f.print("# Updates (Wi-Fi is only used to check for updates). update_channel is release or beta, and beta builds may be unstable\n");
  f.printf("update=%s\n", iniValue("update").c_str());
  f.printf("update_channel=%s\n", iniValue("update_channel").c_str());
  f.print("# Up to 5 Wi-Fi networks, and it joins the strongest one it can see\n");
  f.printf("ssid=%s\n", iniValue("ssid").c_str());
  bool passwordsOff = writePassword(f, "password");
  for (int i = 2; i <= WIFI_SLOTS; i++) {
    char key[16];
    snprintf(key, sizeof key, "ssid%d", i);
    f.printf("%s=%s\n", key, iniValue(key).c_str());
    snprintf(key, sizeof key, "password%d", i);
    if (!writePassword(f, key)) passwordsOff = false;
  }
  f.print("\n");
  f.print("# Dial gradient as hex #RRGGBB, used with the purple theme: colour1 = outer edge, colour2 = middle\n");
  f.printf("colour1=%s\n", iniValue("colour1").c_str());
  f.printf("colour2=%s\n\n", iniValue("colour2").c_str());
  f.print("# Units: speed mph or kph, boost bar or psi or kpa, temp C or F\n");
  f.printf("speed_unit=%s\n", iniValue("speed_unit").c_str());
  f.printf("boost_unit=%s\n", iniValue("boost_unit").c_str());
  f.printf("temp_unit=%s\n\n", iniValue("temp_unit").c_str());
  f.print("# Temperature warnings: the oil and coolant temperatures, always in C, that bring up the full-screen warning and beep. 60 to 160, or off\n");
  f.printf("oil_warning=%s\n", iniValue("oil_warning").c_str());
  f.printf("coolant_warning=%s\n\n", iniValue("coolant_warning").c_str());
  f.print("# Screens: start_screen is last, home, boost, temps, rpm, speed, voltage, iat, load, zerosixty or faults\n");
  f.print("# home_items are the four readings on the home screen, from boost, oil, coolant, rpm, speed, voltage, iat, load, throttle\n");
  f.printf("start_screen=%s\n", iniValue("start_screen").c_str());
  f.printf("home_items=%s\n\n", iniValue("home_items").c_str());
  f.print("# Display\n");
  f.printf("brightness=%s\n", iniValue("brightness").c_str());
  f.print("# Flip screen: true turns the display and touch upside down, for a gauge that is mounted upside down\n");
  f.printf("flip_screen=%s\n", iniValue("flip_screen").c_str());
  f.printf("boot_animation=%s\n", iniValue("boot_animation").c_str());
  f.printf("boot_sound=%s\n", iniValue("boot_sound").c_str());
  f.print("# Top reading: true shows the outside temperature at the top of the screen, or the battery voltage if the car doesn't report it\n");
  f.printf("top_reading=%s\n", iniValue("top_reading").c_str());
  f.print("# Dark mode: true makes the background black, which saves power and looks best on the AMOLED\n");
  f.printf("dark_mode=%s\n", iniValue("dark_mode").c_str());
  f.print("# Theme: purple, blue, cyan, green, yellow, orange, red, pink, white, bmw, bmwmodern or bmwsport. Purple uses colour1 and colour2 for the gradient.\n");
  f.print("# bmw makes all the text BMW cluster orange, bmwmodern makes the labels orange and the readings white, bmwsport makes the labels red and the readings white\n");
  f.printf("theme=%s\n\n", iniValue("theme").c_str());
  f.print("# Logging: true writes the serial output to ventpuck.log on the card\n");
  f.printf("sd_log=%s\n", iniValue("sd_log").c_str());
  f.close();
  if (!passwordsOff) Log.println("Settings: a Wi-Fi password couldn't be saved on the gauge, so it's still on the card");
  return true;
}

static bool iniComplete(const char* path) {
  File f = SD_MMC.open(path, FILE_READ);
  if (!f) return false;
  String last = "sd_log=" + iniValue("sd_log") + "\n";
  size_t size = f.size();
  bool ok = size > last.length() && f.seek(size - last.length()) && f.readStringUntil('\0') == last;
  f.close();
  return ok;
}

static bool writeIni() {
  const char* path = "/settings.ini";
  const char* fresh = "/settings.new";
  if (!writeIniTo(fresh) || !iniComplete(fresh)) {
    SD_MMC.remove(fresh);
    return false;
  }
  if (SD_MMC.exists(path) && !SD_MMC.remove(path)) return false;
  return SD_MMC.rename(fresh, path);
}

static void nvsLoad() {
  Preferences p;
  if (!p.begin("ventpuck", true)) return;
  for (const char* k : SETTING_KEYS) {
    if (p.isKey(k)) applyKey(k, p.getString(k));
  }
  if (!p.isKey("theme") && p.isKey("accent")) applyKey("theme", p.getString("accent"));
  p.end();
}

void settingsSave() {
  Preferences p;
  if (p.begin("ventpuck", false)) {
    for (const char* k : SETTING_KEYS) p.putString(k, iniValue(k));
    p.end();
  }
  if (g_sdOk) {
    if (writeIni()) Log.println("Settings: saved");
    else Log.println("Settings: couldn't write settings.ini");
  }
}

static uint32_t be32(const uint8_t* p) {
  return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3];
}

static void loadLogo() {
  if (!SD_MMC.exists("/logo.png")) return;
  File f = SD_MMC.open("/logo.png", FILE_READ);
  if (!f) return;
  size_t n = f.size();
  if (n < 64 || n > 1024 * 1024) {
    Log.printf("Logo: /logo.png is %u bytes, must be between 64 bytes and 1 MB, using built-in logo\n", (unsigned)n);
    f.close();
    return;
  }
  uint8_t* buf = (uint8_t*)heap_caps_malloc(n, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  if (!buf) {
    Log.println("Logo: out of memory, using built-in logo");
    f.close();
    return;
  }
  size_t got = f.read(buf, n);
  f.close();
  static const uint8_t magic[8] = {0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a};
  if (got != n || memcmp(buf, magic, 8) != 0) {
    Log.println("Logo: /logo.png isn't a valid PNG, using built-in logo");
    heap_caps_free(buf);
    return;
  }
  uint32_t w = be32(buf + 16), h = be32(buf + 20);
  if (w == 0 || h == 0 || w > 1024 || h > 1024) {
    Log.printf("Logo: /logo.png is %ux%u, max 1024x1024, using built-in logo\n", (unsigned)w, (unsigned)h);
    heap_caps_free(buf);
    return;
  }
  g_logoPng = buf;
  g_logoLen = n;
  Log.printf("Logo: using /logo.png (%ux%u, %u bytes)\n", (unsigned)w, (unsigned)h, (unsigned)n);
}

void settingsInit() {
  nvsLoad();
  g_sdOk = mountSd();
  if (g_sdOk) {
    if (SD_MMC.exists("/settings.ini")) {
      int onCard = loadSettingsFile();
      if (onCard) {
        Log.printf("Settings: %d Wi-Fi password(s) on the card, moving to the gauge\n", onCard);
        settingsSave();
      }
    } else if (writeIni()) Log.println("Settings: no settings.ini found, created one on the card");
    loadLogo();
  }
  Log.printf("Settings: vehicle=%s update=%d wifi=%d colour1=#%06X colour2=#%06X units=%s/%s/%s brightness=%d boot_animation=%d boot_sound=%d\n",
                g_settings.vehicle.c_str(), g_settings.update, wifiCount(), (unsigned)g_settings.colour1,
                (unsigned)g_settings.colour2, g_settings.speedUnit.c_str(), g_settings.boostUnit.c_str(),
                g_settings.tempUnit.c_str(), g_settings.brightness, g_settings.bootAnimation,
                g_settings.bootSound);
  Log.printf("Settings: start_screen=%s home_items=%s\n", g_settings.startScreen.c_str(), iniValue("home_items").c_str());
}
