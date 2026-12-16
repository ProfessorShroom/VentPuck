// Copyright © Charlie Howard 2026 All rights reserved
#include "wifiSetup.h"
#include <Arduino.h>
#include <ArduinoJson.h>
#include <DNSServer.h>
#include <Preferences.h>
#include <WebServer.h>
#include <WiFi.h>
#include <vector>
#include "esp_heap_caps.h"
#include "esp_random.h"
#include "lvgl.h"
#include "display.h"
#include "sdlog.h"
#include "settings.h"
#include "ui.h"
#include "wifiSetupPage.h"

static const uint32_t IDLE_MS = 5UL * 60UL * 1000UL;
static const uint32_t SCAN_MS = 12000;
static const char* PAGE_URL = "http://192.168.4.1/";

struct FoundNetwork {
  String ssid;
  bool secure;
};

static std::vector<FoundNetwork> networks;
static WebServer* server = nullptr;
static char apName[20];
static char apPassword[12];
static bool finished = false;
static uint32_t activeAt = 0;

static lv_obj_t* cover = nullptr;
static lv_obj_t* titleLbl = nullptr;
static lv_obj_t* qr = nullptr;
static lv_obj_t* infoLbl = nullptr;
static lv_obj_t* statusLbl = nullptr;
static lv_obj_t* finishLbl = nullptr;

void wifiSetupRequest() {
  Preferences p;
  if (p.begin("ventpuck", false)) {
    p.putBool("wifiSetup", true);
    p.end();
  }
}

static bool takeRequest() {
  Preferences p;
  if (!p.begin("ventpuck", false)) return false;
  bool requested = p.getBool("wifiSetup", false);
  if (requested) p.putBool("wifiSetup", false);
  p.end();
  return requested;
}

static lv_obj_t* makeText(const lv_font_t* font, uint32_t colour, int y, int w) {
  lv_obj_t* l = lv_label_create(cover);
  lv_obj_set_width(l, w);
  lv_obj_align(l, LV_ALIGN_TOP_MID, 0, y);
  lv_obj_set_style_text_font(l, font, 0);
  lv_obj_set_style_text_color(l, lv_color_hex(colour), 0);
  lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
  lv_label_set_text(l, "");
  return l;
}

static void finishClick(lv_event_t*) { finished = true; }

static void uiOpen() {
  ThemeColours theme = uiTheme();
  cover = lv_obj_create(lv_layer_top());
  lv_obj_remove_style_all(cover);
  lv_obj_set_size(cover, 466, 466);
  lv_obj_set_pos(cover, 0, 0);
  lv_obj_set_style_bg_color(cover, lv_color_hex(theme.menuBg), 0);
  lv_obj_set_style_bg_opa(cover, LV_OPA_COVER, 0);
  lv_obj_clear_flag(cover, LV_OBJ_FLAG_SCROLLABLE);

  titleLbl = makeText(&lv_font_montserrat_28, theme.icon, 34, 260);
  lv_label_set_text(titleLbl, "WI-FI SETUP");

  qr = lv_qrcode_create(cover, 174, lv_color_black(), lv_color_white());
  lv_obj_set_style_border_color(qr, lv_color_white(), 0);
  lv_obj_set_style_border_width(qr, 10, 0);
  lv_obj_align(qr, LV_ALIGN_TOP_MID, 0, 76);
  lv_obj_add_flag(qr, LV_OBJ_FLAG_HIDDEN);

  infoLbl = makeText(&lv_font_montserrat_20, theme.value, 280, 380);
  statusLbl = makeText(&lv_font_montserrat_16, theme.icon, 360, 320);
  lv_label_set_long_mode(statusLbl, LV_LABEL_LONG_DOT);
  lv_obj_set_height(statusLbl, 20);

  lv_obj_t* button = lv_btn_create(cover);
  lv_obj_set_size(button, 150, 48);
  lv_obj_align(button, LV_ALIGN_TOP_MID, 0, 390);
  lv_obj_set_style_radius(button, 24, 0);
  lv_obj_set_style_shadow_width(button, 0, 0);
  lv_obj_set_style_bg_color(button, lv_color_hex(theme.btnDark), 0);
  lv_obj_set_style_bg_color(button, lv_color_hex(theme.btnPressed), LV_STATE_PRESSED);
  lv_obj_add_event_cb(button, finishClick, LV_EVENT_CLICKED, nullptr);
  finishLbl = lv_label_create(button);
  lv_obj_set_style_text_font(finishLbl, &lv_font_montserrat_20, 0);
  lv_obj_set_style_text_color(finishLbl, lv_color_hex(0xFFFFFF), 0);
  lv_label_set_text(finishLbl, "Cancel");
  lv_obj_center(finishLbl);
}

static void showQr(const char* text) {
  lv_qrcode_update(qr, text, strlen(text));
  lv_obj_clear_flag(qr, LV_OBJ_FLAG_HIDDEN);
}

static void showStep(bool phoneJoined) {
  char text[96];
  if (phoneJoined) {
    showQr(PAGE_URL);
    lv_label_set_text(infoLbl, "If the page doesn't open,\nscan this or go to\n192.168.4.1");
  } else {
    snprintf(text, sizeof text, "WIFI:T:WPA;S:%s;P:%s;;", apName, apPassword);
    showQr(text);
    snprintf(text, sizeof text, "Scan to join, or connect to\n%s\nPassword: %s", apName, apPassword);
    lv_label_set_text(infoLbl, text);
  }
}

static void pumpFor(uint32_t ms) {
  uint32_t t0 = millis();
  while (millis() - t0 < ms) {
    if (server) server->handleClient();
    displayLoop();
    delay(5);
  }
}

static void scan() {
  networks.clear();
  WiFi.scanNetworks(true);
  uint32_t t0 = millis();
  int found = WIFI_SCAN_RUNNING;
  while (!finished && millis() - t0 < SCAN_MS) {
    found = WiFi.scanComplete();
    if (found != WIFI_SCAN_RUNNING) break;
    displayLoop();
    delay(10);
  }
  for (int i = 0; i < found; i++) {
    String ssid = WiFi.SSID(i);
    bool known = ssid.length() == 0;
    for (const FoundNetwork& n : networks) known = known || n.ssid == ssid;
    if (!known) networks.push_back({ssid, WiFi.encryptionType(i) != WIFI_AUTH_OPEN});
  }
  WiFi.scanDelete();
  Log.printf("Wi-Fi setup: found %u network(s)\n", (unsigned)networks.size());
}

static void makeCredentials() {
  static const char LETTERS[] = "abcdefghjkmnpqrstuvwxyz23456789";
  snprintf(apName, sizeof apName, "VentPuck-%04u", (unsigned)(esp_random() % 10000));
  for (int i = 0; i < 10; i++) apPassword[i] = LETTERS[esp_random() % (sizeof LETTERS - 1)];
  apPassword[10] = 0;
}

static void sendText(int code, const char* text) {
  server->sendHeader("Cache-Control", "no-store");
  server->send(code, "text/plain; charset=utf-8", text);
}

static void handlePage() {
  activeAt = millis();
  server->sendHeader("Cache-Control", "no-store");
  server->send(200, "text/html; charset=utf-8", WIFI_SETUP_PAGE);
}

static void handleState() {
  activeAt = millis();
  JsonDocument doc;
  JsonArray saved = doc["saved"].to<JsonArray>();
  for (const String& ssid : g_settings.wifiSsid) {
    if (ssid.length()) saved.add(ssid);
  }
  JsonArray found = doc["networks"].to<JsonArray>();
  for (const FoundNetwork& n : networks) found.add(n.ssid);
  doc["log"] = logFileSize();
  String body;
  serializeJson(doc, body);
  server->sendHeader("Cache-Control", "no-store");
  server->send(200, "application/json", body);
}

static void handleSave() {
  activeAt = millis();
  String ssid = server->arg("ssid");
  String password = server->arg("password");
  if (!password.length()) {
    for (const FoundNetwork& n : networks) {
      if (n.ssid == ssid && n.secure) {
        sendText(400, "That network needs a password.");
        return;
      }
    }
  }
  const char* error = settingsAddWifi(ssid, password);
  if (error) {
    sendText(400, error);
    return;
  }
  settingsSave();
  Log.printf("Wi-Fi setup: saved '%s'\n", ssid.c_str());
  lv_label_set_text_fmt(statusLbl, "Saved %s", ssid.c_str());
  lv_label_set_text(finishLbl, "Finish");
  sendText(200, "Saved");
}

static void handleRemove() {
  activeAt = millis();
  String ssid = server->arg("ssid");
  if (!settingsRemoveWifi(ssid)) {
    sendText(404, "That network isn't saved.");
    return;
  }
  settingsSave();
  Log.printf("Wi-Fi setup: removed '%s'\n", ssid.c_str());
  lv_label_set_text_fmt(statusLbl, "Removed %s", ssid.c_str());
  lv_label_set_text(finishLbl, "Finish");
  sendText(200, "Removed");
}

static void logProgress(size_t done, size_t total) {
  static uint32_t shownAt = 0;
  activeAt = millis();
  if (millis() - shownAt < 250) return;
  shownAt = millis();
  lv_label_set_text_fmt(statusLbl, "Sending log: %u%%", (unsigned)((uint64_t)done * 100 / total));
  displayLoop();
}

static void handleLog() {
  activeAt = millis();
  size_t total = logFileSize();
  if (total == 0) {
    sendText(404, "There's no log on the SD card.");
    return;
  }
  server->sendHeader("Cache-Control", "no-store");
  server->sendHeader("Content-Disposition", "attachment; filename=\"ventpuck.log\"");
  server->setContentLength(total);
  server->send(200, "application/octet-stream", "");
  size_t sent = logCopyTo(server->client(), total, logProgress);
  if (sent < total) server->client().stop();
  activeAt = millis();
  Log.printf("Wi-Fi setup: sent %u of %u log bytes\n", (unsigned)sent, (unsigned)total);
  lv_label_set_text(statusLbl, sent == total ? "Log sent" : "Log not sent, try again");
}

static void handleFinish() {
  sendText(200, "Restarting");
  finished = true;
}

static void handleOther() {
  server->sendHeader("Location", PAGE_URL);
  server->sendHeader("Cache-Control", "no-store");
  server->send(302, "text/plain", "");
}

static void serve() {
  DNSServer dns;
  if (!dns.start()) Log.println("Wi-Fi setup: DNS didn't start, the page won't open by itself");
  WebServer web(80);
  server = &web;
  web.on("/", HTTP_GET, handlePage);
  web.on("/state", HTTP_GET, handleState);
  web.on("/save", HTTP_POST, handleSave);
  web.on("/remove", HTTP_POST, handleRemove);
  web.on("/log", HTTP_GET, handleLog);
  web.on("/finish", HTTP_POST, handleFinish);
  web.onNotFound(handleOther);
  web.begin();
  Log.printf("Wi-Fi setup: ready on %s (free internal heap %u, largest block %u)\n", apName,
             (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL),
             (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL));

  lv_label_set_text(statusLbl, "Waiting for your phone...");
  bool joined = false;
  showStep(joined);
  activeAt = millis();
  while (!finished && millis() - activeAt < IDLE_MS) {
    web.handleClient();
    bool now = WiFi.softAPgetStationNum() > 0;
    if (now != joined) {
      joined = now;
      activeAt = millis();
      showStep(joined);
      lv_label_set_text(statusLbl, joined ? "Phone connected" : "Waiting for your phone...");
    }
    displayLoop();
    delay(5);
  }
  if (!finished) Log.println("Wi-Fi setup: timed out");
  lv_obj_add_flag(qr, LV_OBJ_FLAG_HIDDEN);
  lv_label_set_text(infoLbl, "Restarting...");
  lv_label_set_text(statusLbl, "");
  pumpFor(1200);
  web.stop();
  dns.stop();
  server = nullptr;
}

bool wifiSetupBootPending() {
  Preferences p;
  if (!p.begin("ventpuck", true)) return false;
  bool pending = p.getBool("wifiSetup", false);
  p.end();
  return pending;
}

void wifiSetupBoot() {
  if (!takeRequest()) return;
  Log.println("Wi-Fi setup: starting");
  uiOpen();
  lv_label_set_text(infoLbl, "Looking for networks...");
  displayLoop();
  WiFi.persistent(false);
  WiFi.mode(WIFI_STA);
  scan();
  if (!finished) {
    makeCredentials();
    WiFi.mode(WIFI_AP);
    if (WiFi.softAP(apName, apPassword, 1, 0, 2)) {
      serve();
    } else {
      Log.println("Wi-Fi setup: the hotspot didn't start");
      lv_label_set_text(infoLbl, "Couldn't start Wi-Fi setup");
      pumpFor(3000);
    }
  }
  WiFi.mode(WIFI_OFF);
  Log.println("Wi-Fi setup: finished, restarting");
  delay(300);
  ESP.restart();
}
