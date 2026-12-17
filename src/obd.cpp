// Copyright © Charlie Howard 2026 All rights reserved

#include <Arduino.h>
#include <NimBLEDevice.h>
#include "obd.h"
#include "sdlog.h"
#include "settings.h"
#include "dtc.h"
#include "adapterPick.h"
#include "ecuScan.h"
#include <Preferences.h>
#include <math.h>
#include <esp_task_wdt.h>

static NimBLEClient* client = nullptr;
static NimBLERemoteCharacteristic* txChar = nullptr;  // FFF2 (write)
static NimBLERemoteCharacteristic* rxChar = nullptr;  // FFF1 (notify)

static portMUX_TYPE rxMux = portMUX_INITIALIZER_UNLOCKED;
static char rxBuf[1024];
static size_t rxLen = 0;
static volatile bool gotPrompt = false;
static SemaphoreHandle_t promptSignal = nullptr;
static bool lastTimedOut = false;
static bool pollEnabled = true;
static volatile bool pauseRequested = false;
static volatile bool pauseActive = false;
static bool supported[256] = {false};
static bool worked[256] = {false};
static bool renaultOil = false;
static bool renaultBoost = false;
static bool renaultBaro = false;
static bool renaultVolt = false;
static bool boostAbsolute = true;
static float renaultBaroMbar = NAN;
static bool bmwOil = false;
static bool bmwKwpOil = false;
static int bmwVariant = 0;
static int bmwFormula = 0;

static const uint32_t STALE_MS = 10000;
static const uint32_t WDT_MS = 60000;

static const uint16_t FAST_INTERVAL = 12;
static const uint32_t FAST_TRIAL_MS = 60000;
static const int FAST_MAX_TIMEOUTS = 3;
static bool fastLink = true;
static int timeoutRun = 0;
static uint32_t connectedAt = 0;
static bool writeNoAck = true;
static uint16_t loggedInterval = 0;
static ble_gap_upd_params refused = {};
static volatile uint32_t refusedAt = 0;
static bool refusedLogged = false;
static const uint32_t PAIR_SLOW_MS = 10000;
static const char* NO_PAIR_KEY = "noPair";
static String noPairAddress;
static bool pairTimedOut = false;

static void setNoPair(const String& addr) {
  if (noPairAddress == addr) return;
  noPairAddress = addr;
  Preferences p;
  if (p.begin("ventpuck", false)) {
    p.putString(NO_PAIR_KEY, addr);
    p.end();
  }
  Log.println(addr.length() ? "Secure connection: this adapter works without it, skipping it from now on"
                            : "Secure connection: trying it again next time");
}

static void loadNoPair() {
  Preferences p;
  if (!p.begin("ventpuck", true)) return;
  if (p.isKey(NO_PAIR_KEY)) noPairAddress = p.getString(NO_PAIR_KEY);
  p.end();
}

static void tryPairingAgain(const String& addr) {
  if (addr == noPairAddress) setNoPair("");
}
static bool carAnswered = false;
static bool canBus = false;
static bool kwpBus = false;
static bool canRefused = false;
static uint32_t carCheckedAt = 0;
static const uint32_t CAR_CHECK_MS = 5000;
static uint32_t replyCount = 0;
static uint32_t replyMs = 0;
static uint32_t rateStart = 0;

struct Tracked {
  volatile float* value;
  uint32_t at;
};

static Tracked tracked[] = {
    {&g_live.rpm, 0},    {&g_live.speedKph, 0}, {&g_live.coolantC, 0},    {&g_live.oilC, 0},
    {&g_live.mapKpa, 0}, {&g_live.batteryV, 0}, {&g_live.iatC, 0},        {&g_live.loadPct, 0},
    {&g_live.throttlePct, 0}, {&g_live.ambientC, 0}};

static void put(volatile float& f, float v) {
  f = v;
  for (Tracked& t : tracked) {
    if (t.value == &f) t.at = millis();
  }
}

static void expireStale() {
  uint32_t now = millis();
  for (Tracked& t : tracked) {
    if (!isnan(*t.value) && now - t.at > STALE_MS) *t.value = NAN;
  }
}

static void holdLive() {
  uint32_t now = millis();
  for (Tracked& t : tracked) {
    if (!isnan(*t.value)) t.at = now;
  }
}

static void clearLive() {
  for (Tracked& t : tracked) *t.value = NAN;
  g_live.baroKpa = NAN;
}

struct KeyPid {
  uint8_t pid;
  const char* name;
  const char* unit;
};

static const KeyPid KEYS[] = {
    {0x0C, "RPM", "rpm"},
    {0x0D, "Speed", "km/h"},
    {0x05, "Coolant", "C"},
    {0x5C, "Oil temp", "C"},
    {0x0B, "MAP", "kPa"},
    {0x33, "Baro", "kPa"},
    {0x0F, "Intake air", "C"},
    {0x42, "Module voltage", "V"},
    {0x04, "Engine load", "%"},
    {0x11, "Throttle", "%"},
    {0x06, "Short fuel trim", "%"},
    {0x07, "Long fuel trim", "%"},
    {0x46, "Ambient", "C"},
    {0x2F, "Fuel level", "%"},
    {0x14, "O2 B1S1 volts", "V"},
    {0x15, "O2 B1S2 volts", "V"},
    {0x24, "Lambda B1S1 (24)", ""},
    {0x25, "Lambda B1S2 (25)", ""},
    {0x34, "Lambda B1S1 (34)", ""},
    {0x35, "Lambda B1S2 (35)", ""},
};

static int decimals(const KeyPid& k) {
  switch (k.pid) {
    case 0x14:
    case 0x15:
    case 0x24:
    case 0x25:
    case 0x34:
    case 0x35:
    case 0x42:
      return 2;
    default:
      return 1;
  }
}

static void onNotify(NimBLERemoteCharacteristic*, uint8_t* data, size_t len, bool) {
  bool prompt = false;
  portENTER_CRITICAL(&rxMux);
  for (size_t i = 0; i < len; i++) {
    char c = (char)data[i];
    if (c == '>') {
      gotPrompt = true;
      prompt = true;
    } else if (rxLen < sizeof rxBuf - 1) {
      rxBuf[rxLen++] = c;
    }
  }
  portEXIT_CRITICAL(&rxMux);
  if (prompt) xSemaphoreGive(promptSignal);
}

static void rxClear() {
  portENTER_CRITICAL(&rxMux);
  rxLen = 0;
  gotPrompt = false;
  portEXIT_CRITICAL(&rxMux);
  xSemaphoreTake(promptSignal, 0);
}

static String rxTake() {
  static char copy[sizeof rxBuf];
  portENTER_CRITICAL(&rxMux);
  memcpy(copy, rxBuf, rxLen);
  copy[rxLen] = 0;
  portEXIT_CRITICAL(&rxMux);
  return String(copy);
}

static bool uuidHas(const NimBLEUUID& u, const char* fragment) {
  String s = u.toString().c_str();
  s.toLowerCase();
  return s.indexOf(fragment) >= 0;
}

static bool advertisesSerial(const NimBLEAdvertisedDevice* d) {
  return d->isAdvertisingService(NimBLEUUID((uint16_t)0xFFF0)) || d->isAdvertisingService(NimBLEUUID((uint16_t)0xFFE0));
}

static bool nameLooksLikeObd(const String& lowerName) {
  return lowerName.indexOf("obd") >= 0 || lowerName.indexOf("elm") >= 0 || lowerName.indexOf("vlink") >= 0 ||
         lowerName.indexOf("vgate") >= 0;
}

static const char* DEFAULT_ADAPTER = "obdlink";
static const uint32_t OTHER_ADAPTER_MS = 2000;
static const uint32_t PICK_SCAN_MS = 6000;

enum AdapterRank : uint8_t { RANK_NONE, RANK_SERIAL, RANK_OBD_NAME, RANK_WANTED };

static String want;
static String wantAddress;
static bool anyAdapter = false;
static volatile bool scanFound = false;
static volatile bool scanFoundOther = false;
static const int REJECTED_MAX = 8;
static String rejected[REJECTED_MAX];
static int rejectedCount = 0;

static bool isRejected(const String& addr) {
  for (int i = 0; i < rejectedCount; i++) {
    if (rejected[i] == addr) return true;
  }
  return false;
}

static void rejectAdapter(const String& addr) {
  if (rejectedCount < REJECTED_MAX && !isRejected(addr)) rejected[rejectedCount++] = addr;
}

static const char* NO_ADDRESS = "00:00:00:00:00:00";

static volatile bool stopping = false;
static volatile bool pickRequested = false;
static volatile bool pickSearch = false;
static volatile PickState pickProgress = PICK_WAITING;
static FoundList found = {};
static String currentAddress;

static AdapterRank adapterRank(const NimBLEAdvertisedDevice* d) {
  if (wantAddress.length()) {
    String addr = d->getAddress().toString().c_str();
    return addr == wantAddress || addr == NO_ADDRESS ? RANK_WANTED : RANK_NONE;
  }
  String name = d->getName().c_str();
  name.toLowerCase();
  if (want.length() && name.indexOf(want) >= 0) return RANK_WANTED;
  if (!anyAdapter || isRejected(d->getAddress().toString().c_str())) return RANK_NONE;
  if (nameLooksLikeObd(name)) return RANK_OBD_NAME;
  return advertisesSerial(d) ? RANK_SERIAL : RANK_NONE;
}

static void noteAdapter(const NimBLEAdvertisedDevice* d) {
  AdapterRank rank = adapterRank(d);
  if (rank == RANK_WANTED || (rank != RANK_NONE && !want.length())) scanFound = true;
  else if (rank == RANK_OBD_NAME) scanFoundOther = true;
}

class ScanWatcher : public NimBLEScanCallbacks {
  void onDiscovered(const NimBLEAdvertisedDevice* d) override { noteAdapter(d); }
  void onResult(const NimBLEAdvertisedDevice* d) override { noteAdapter(d); }
};

class LinkWatcher : public NimBLEClientCallbacks {
  bool onConnParamsUpdateRequest(NimBLEClient* c, const ble_gap_upd_params* p) override {
    if (fastLink && p->itvl_max > FAST_INTERVAL) {
      refused = *p;
      refusedAt = millis();
      return false;
    }
    c->setConnectionParams(p->itvl_min, p->itvl_max, p->latency, p->supervision_timeout);
    return true;
  }
};

static ScanWatcher scanWatcher;
static LinkWatcher linkWatcher;

static void logInterval(bool always) {
  if (!client || !client->isConnected()) return;
  if (refusedAt && !refusedLogged) {
    refusedLogged = true;
    Log.printf("Bluetooth interval: the adapter asked for %.2f-%.2f ms, staying fast\n", refused.itvl_min * 1.25f, refused.itvl_max * 1.25f);
  }
  uint16_t interval = client->getConnInfo().getConnInterval();
  if (!interval || (!always && interval == loggedInterval)) return;
  if (always || !loggedInterval) Log.printf("Bluetooth interval: %.2f ms\n", interval * 1.25f);
  else Log.printf("Bluetooth interval: changed from %.2f to %.2f ms\n", loggedInterval * 1.25f, interval * 1.25f);
  loggedInterval = interval;
}

static bool sendsNoAck() { return writeNoAck && txChar && txChar->canWriteNoResponse(); }

static void useAck(const char* why) {
  if (!writeNoAck) return;
  writeNoAck = false;
  Log.printf("Bluetooth: %s, waiting for acknowledgements until restart\n", why);
}

static void resetRate() {
  replyCount = 0;
  replyMs = 0;
  rateStart = millis();
}

static void slowLink(const char* why) {
  if (!fastLink) return;
  fastLink = false;
  Log.printf("Bluetooth: %s, using the normal interval until restart\n", why);
  if (client && client->isConnected()) {
    if (refusedAt) {
      client->updateConnParams(refused.itvl_min, refused.itvl_max, refused.latency, refused.supervision_timeout);
      return;
    }
    client->updateConnParams(BLE_GAP_INITIAL_CONN_ITVL_MIN, BLE_GAP_INITIAL_CONN_ITVL_MAX, BLE_GAP_INITIAL_CONN_LATENCY,
                             BLE_GAP_INITIAL_SUPERVISION_TIMEOUT);
  }
}

static String cmd(const String& c, uint32_t timeoutMs);

static bool answersLikeObd() {
  for (int i = 0; i < 2; i++) {
    cmd("ATI", 3000);
    if (gotPrompt) return true;
  }
  return false;
}

static bool connectAdapter() {
  NimBLEScan* scan = NimBLEDevice::getScan();
  scan->setActiveScan(true);
  scan->setScanCallbacks(&scanWatcher);
  want = g_settings.adapterName;
  want.trim();
  want.toLowerCase();
  wantAddress = g_settings.adapterAddress;
  anyAdapter = !wantAddress.length() && (!want.length() || want == DEFAULT_ADAPTER);
  if (wantAddress.length()) Log.printf("Scanning for the chosen adapter, '%s' [%s] (up to 8 s)...\n", g_settings.adapterName.c_str(), wantAddress.c_str());
  else if (want.length()) Log.printf("Scanning for an adapter named '%s'%s (up to 8 s)...\n", g_settings.adapterName.c_str(), anyAdapter ? ", or any other BLE OBD adapter" : "");
  else Log.println("Scanning for any BLE OBD adapter (up to 8 s)...");
  scanFound = false;
  scanFoundOther = false;
  uint32_t otherAt = 0;
  uint32_t scanStart = millis();
  if (scan->start(8000, false)) {
    while (!scanFound && scan->isScanning() && !pickRequested) {
      if (scanFoundOther && !otherAt) otherAt = millis();
      if (otherAt && millis() - otherAt >= OTHER_ADAPTER_MS) break;
      delay(20);
    }
    scan->stop();
  }
  if (pickRequested) return false;
  Log.printf("Scan took %u ms\n", (unsigned)(millis() - scanStart));
  NimBLEScanResults results = scan->getResults();
  esp_task_wdt_reset();

  const NimBLEAdvertisedDevice* target = nullptr;
  AdapterRank best = RANK_NONE;
  for (uint32_t i = 0; i < results.getCount(); i++) {
    const NimBLEAdvertisedDevice* d = results.getDevice(i);
    String name = d->getName().c_str();
    Log.printf("  found: %s [%s] type %u RSSI %d%s\n", name.length() ? name.c_str() : "(no name)",
                  d->getAddress().toString().c_str(), d->getAddress().getType(), d->getRSSI(),
                  advertisesSerial(d) ? " serial" : "");
    AdapterRank rank = adapterRank(d);
    if (rank > best) {
      best = rank;
      target = d;
    }
  }
  if (!target) {
    Log.println("No adapter found. Is it plugged in, with the ignition on?");
    rejectedCount = 0;
    return false;
  }

  String targetAddr = target->getAddress().toString().c_str();
  bool guessed = best != RANK_WANTED;
  if (guessed) Log.println("Trying the most likely adapter");
  if (targetAddr == NO_ADDRESS) {
    Log.printf("Adapter address resolves to zero (stored bonds: %d), clearing bonds\n", NimBLEDevice::getNumBonds());
    NimBLEDevice::deleteAllBonds();
    return false;
  }

  if (client) {
    if (client->isConnected()) client->disconnect();
    NimBLEDevice::deleteClient(client);
    client = nullptr;
  }
  rxChar = nullptr;
  txChar = nullptr;
  client = NimBLEDevice::createClient();
  if (!client) {
    Log.println("Couldn't create a BLE client.");
    return false;
  }
  client->setClientCallbacks(&linkWatcher, false);
  if (fastLink) {
    client->setConnectionParams(FAST_INTERVAL, FAST_INTERVAL, BLE_GAP_INITIAL_CONN_LATENCY, BLE_GAP_INITIAL_SUPERVISION_TIMEOUT);
  }
  timeoutRun = 0;
  refusedAt = 0;
  refusedLogged = false;
  Log.printf("Connecting to %s (type %u)...\n", targetAddr.c_str(), target->getAddress().getType());
  if (!client->connect(target)) {
    Log.println("Connection failed.");
    if (guessed && !fastLink) rejectAdapter(targetAddr);
    slowLink("the fast connection failed");
    return false;
  }
  connectedAt = millis();
  scan->clearResults();
  esp_task_wdt_reset();
  Log.printf("Connected, MTU %u\n", client->getMTU());

  pairTimedOut = false;
  if (targetAddr == noPairAddress) {
    Log.println("Secure connection: skipped, this adapter doesn't answer it");
  } else {
    uint32_t pairAt = millis();
    bool secure = client->secureConnection();
    pairTimedOut = !secure && client->isConnected() && millis() - pairAt >= PAIR_SLOW_MS;
    Log.printf("Secure connection: %s after %u ms\n", secure ? "ok" : "not established", (unsigned)(millis() - pairAt));
  }
  logInterval(true);

  esp_task_wdt_reset();
  Log.println("Services:");
  for (auto* svc : client->getServices(true)) {
    Log.printf("  service %s\n", svc->getUUID().toString().c_str());
    for (auto* chr : svc->getCharacteristics(true)) {
      Log.printf("    char %s%s%s%s\n", chr->getUUID().toString().c_str(),
                    chr->canNotify() ? " notify" : "", chr->canWrite() ? " write" : "",
                    chr->canWriteNoResponse() ? " writeNR" : "");
      if (uuidHas(svc->getUUID(), "fff0")) {
        if (uuidHas(chr->getUUID(), "fff1")) rxChar = chr;
        if (uuidHas(chr->getUUID(), "fff2")) txChar = chr;
      } else if (uuidHas(svc->getUUID(), "ffe0") && uuidHas(chr->getUUID(), "ffe1") && !rxChar && !txChar) {
        rxChar = chr;
        txChar = chr;
      }
    }
  }

  if (!rxChar || !txChar) {
    Log.println("Couldn't find a serial service (FFF0 with FFF1/FFF2, or FFE0 with FFE1).");
    tryPairingAgain(targetAddr);
    if (guessed) {
      if (!fastLink) rejectAdapter(targetAddr);
      client->disconnect();
    }
    slowLink("setting up the fast connection failed");
    return false;
  }
  if (!rxChar->subscribe(true, onNotify)) {
    Log.println("Couldn't subscribe to notifications.");
    tryPairingAgain(targetAddr);
    if (guessed) {
      if (!fastLink) rejectAdapter(targetAddr);
      client->disconnect();
    }
    slowLink("setting up the fast connection failed");
    return false;
  }
  if (guessed && !answersLikeObd()) {
    Log.println("It doesn't answer like an OBD adapter, trying another.");
    tryPairingAgain(targetAddr);
    rejectAdapter(targetAddr);
    client->disconnect();
    return false;
  }
  Log.printf("Subscribed, link ready. Requests sent %s acknowledgement.\n\n", sendsNoAck() ? "without" : "with");
  currentAddress = targetAddr;
  return true;
}

static bool pickScan() {
  NimBLEScan* scan = NimBLEDevice::getScan();
  scan->setActiveScan(true);
  scan->setScanCallbacks(nullptr);
  if (!scan->start(PICK_SCAN_MS, false)) return true;
  while (scan->isScanning()) {
    if (!pickRequested || pauseRequested || stopping) {
      scan->stop();
      scan->clearResults();
      return false;
    }
    esp_task_wdt_reset();
    delay(50);
  }
  bool lostBond = false;
  found.count = 0;
  NimBLEScanResults results = scan->getResults();
  for (int i = 0; i < results.getCount(); i++) {
    const NimBLEAdvertisedDevice* d = results.getDevice(i);
    FoundAdapter a = {};
    foundCleanName(d->getName().c_str(), a.name, sizeof a.name);
    snprintf(a.address, sizeof a.address, "%s", d->getAddress().toString().c_str());
    if (strcmp(a.address, NO_ADDRESS) == 0) {
      lostBond = true;
      continue;
    }
    String lowerName = a.name;
    lowerName.toLowerCase();
    a.rssi = d->getRSSI();
    a.likely = nameLooksLikeObd(lowerName) || advertisesSerial(d);
    a.fixedAddress = d->getAddress().isPublic() || d->getAddress().isStatic();
    a.current = currentAddress == a.address;
    foundAdd(found, a);
  }
  scan->clearResults();
  if (lostBond) {
    Log.println("An adapter's address resolves to zero, clearing bonds");
    NimBLEDevice::deleteAllBonds();
  }
  Log.printf("Adapter menu: found %d\n", found.count);
  for (int i = 0; i < found.count; i++) {
    const FoundAdapter& a = found.items[i];
    Log.printf("  %s [%s] RSSI %d%s%s\n", foundLabel(a), a.address, a.rssi, a.likely ? " likely" : "", a.current ? " current" : "");
  }
  return !lostBond;
}

static void pickLoop() {
  Log.println("Adapter menu: open");
  while (pickRequested && !stopping) {
    esp_task_wdt_reset();
    if (pauseRequested) {
      pauseActive = true;
      delay(100);
      continue;
    }
    if (pickSearch) {
      pickProgress = PICK_SEARCHING;
      pickSearch = false;
      bool ok = pickScan();
      if (!ok && pickRequested && !pauseRequested) {
        pickScan();
        ok = !pauseRequested;
      }
      if (ok) pickProgress = PICK_DONE;
      else if (pickRequested) pickSearch = true;
    }
    delay(50);
  }
  rejectedCount = 0;
  timeoutRun = 0;
  fastLink = true;
  writeNoAck = true;
  Log.println("Adapter menu: closed");
}

static bool bleWrite(const String& s) {
  size_t mtu = client->getMTU();
  size_t chunk = mtu > 3 ? mtu - 3 : 20;
  for (size_t i = 0; i < s.length(); i += chunk) {
    size_t end = i + chunk;
    if (end > s.length()) end = s.length();
    String part = s.substring(i, end);
    const uint8_t* data = (const uint8_t*)part.c_str();
    if (sendsNoAck()) {
      if (txChar->writeValue(data, part.length(), false)) continue;
      if (!client->isConnected() || !txChar->canWrite()) return false;
      useAck("sending without acknowledgement failed");
    }
    if (!txChar->writeValue(data, part.length(), txChar->canWrite())) return false;
  }
  return true;
}

static String cmd(const String& c, uint32_t timeoutMs = 5000) {
  if (lastTimedOut) {
    uint32_t t0 = millis();
    while (!gotPrompt && millis() - t0 < 300) delay(5);
  }
  rxClear();
  uint32_t sentAt = millis();
  if (!client || !txChar || !bleWrite(c + "\r")) return "WRITE FAILED";
  uint32_t start = millis();
  while (!gotPrompt) {
    uint32_t waited = millis() - start;
    if (waited >= timeoutMs) break;
    xSemaphoreTake(promptSignal, pdMS_TO_TICKS(timeoutMs - waited));
  }
  esp_task_wdt_reset();
  bool ok = gotPrompt;
  lastTimedOut = !ok;
  timeoutRun = ok ? 0 : timeoutRun + 1;
  if (ok) {
    replyCount++;
    replyMs += millis() - sentAt;
  }
  if (timeoutRun >= FAST_MAX_TIMEOUTS) {
    if (sendsNoAck() && txChar->canWrite()) {
      useAck("the adapter stopped replying");
      timeoutRun = 0;
    } else {
      slowLink("the adapter stopped replying");
    }
  }
  String r = rxTake();
  r.trim();
  r.replace("\r", "|");
  return ok ? r : r + " [TIMEOUT]";
}

static int readPid(uint8_t pid, uint8_t* out, int maxLen) {
  char req[8];
  snprintf(req, sizeof req, "01%02X1", pid);
  String r = cmd(req);
  char hdr[6];
  snprintf(hdr, sizeof hdr, "41%02X", pid);
  int idx = r.indexOf(hdr);
  if (idx < 0) return -1;
  int n = 0;
  for (int i = idx + 4; i + 1 < (int)r.length() && n < maxLen; i += 2) {
    if (!isxdigit(r[i]) || !isxdigit(r[i + 1])) break;
    out[n++] = (uint8_t)strtol(r.substring(i, i + 2).c_str(), nullptr, 16);
  }
  return n;
}

static bool decodePid(uint8_t pid, const uint8_t* d, int n, float& v) {
  if (n < 1) return false;
  switch (pid) {
    case 0x04:  // engine load
    case 0x11:  // throttle
    case 0x2F:  // fuel level
      v = d[0] * 100.0f / 255.0f;
      return true;
    case 0x05:  // coolant
    case 0x0F:  // intake air
    case 0x46:  // ambient
    case 0x5C:  // oil temp
      v = d[0] - 40.0f;
      return true;
    case 0x06:  // short fuel trim
    case 0x07:  // long fuel trim
      v = (d[0] - 128.0f) * 100.0f / 128.0f;
      return true;
    case 0x0B:  // MAP
    case 0x33:  // barometric
    case 0x0D:  // speed
      v = d[0];
      return true;
    case 0x0C:  // RPM
      if (n < 2) return false;
      v = (d[0] * 256 + d[1]) / 4.0f;
      return true;
    case 0x14:  // O2 sensor voltage (narrowband)
    case 0x15:
      v = d[0] / 200.0f;
      return true;
    case 0x24:
    case 0x25:
    case 0x34:
    case 0x35:
      if (n < 2) return false;
      v = (d[0] * 256 + d[1]) * 2.0f / 65536.0f;
      return true;
    case 0x42:  // control module voltage
      if (n < 2) return false;
      v = (d[0] * 256 + d[1]) / 1000.0f;
      return true;
    default:
      return false;
  }
}

static bool readValue(uint8_t pid, float& v) {
  uint8_t d[8];
  int n = readPid(pid, d, sizeof d);
  return n > 0 && decodePid(pid, d, n, v);
}

static int readDid(uint16_t did, uint8_t* out, int maxLen) {
  char req[12];
  snprintf(req, sizeof req, "22%04X1", did);
  String r = cmd(req);
  char hdr[8];
  snprintf(hdr, sizeof hdr, "62%04X", did);
  int idx = r.indexOf(hdr);
  if (idx < 0) return -1;
  int n = 0;
  for (int i = idx + 6; i + 1 < (int)r.length() && n < maxLen; i += 2) {
    if (!isxdigit(r[i]) || !isxdigit(r[i + 1])) break;
    out[n++] = (uint8_t)strtol(r.substring(i, i + 2).c_str(), nullptr, 16);
  }
  return n;
}

static bool readDidValue(uint16_t did, float& v) {
  uint8_t d[4];
  if (readDid(did, d, 4) < 2) return false;
  uint16_t raw = ((uint16_t)d[0] << 8) | d[1];
  switch (did) {
    case 0x2007:
      v = ((float)raw - 2730.0f) / 10.0f;
      return true;
    case 0x2005:
      v = raw / 100.0f;
      return true;
    case 0x2009:
    case 0x2401:
    case 0x240B:
    case 0x2402:
      v = raw;
      return true;
    default:
      return false;
  }
}

static void initAdapter() {
  Log.println("--- Initialising adapter ---");
  const char* init[] = {"ATZ", "ATE0", "ATL0", "ATS0", "ATH0", "ATSP0"};
  for (const char* c : init) {
    String r = cmd(c, c == init[0] ? 6000 : 3000);
    if (c == init[0] && lastTimedOut && sendsNoAck() && txChar->canWrite()) {
      useAck("no reply to the first request");
      r = cmd(c, 6000);
    }
    Log.printf("%s -> %s\n", c, r.c_str());
    if (c == init[0]) delay(300);
  }
  const char* info[] = {"ATI", "STI", "STDI", "ATRV"};
  for (const char* c : info) {
    Log.printf("%s -> %s\n", c, cmd(c, 3000).c_str());
  }
}

static void speedRate(uint32_t ms) {
  uint32_t start = millis();
  int n = 0;
  uint8_t d[4];
  while (millis() - start < ms) {
    if (readPid(0x0D, d, 4) > 0) n++;
  }
  float secs = (millis() - start) / 1000.0f;
  Log.printf("Speed-only polling: %d reads in %.1f s = %.1f reads/s\n", n, secs, n / secs);
}

static void summaryLine(const char* screen, bool ok, const char* detail) {
  Log.printf("  %-10s %s  %s\n", screen, ok ? "OK    " : "FAILED", detail);
}

static bool testDid(uint16_t did, const char* name, const char* unit, float& out) {
  bool ok = readDidValue(did, out);
  if (ok) Log.printf("  %-24s (22%04X): %.1f %s\n", name, did, out, unit);
  else Log.printf("  %-24s (22%04X): no reply\n", name, did);
  return ok;
}

static void probeRenault() {
  Log.println("\n--- Renault engine ECU requests (service 22 to 7E0) ---");
  renaultOil = renaultBaro = renaultBoost = renaultVolt = false;
  if (!canBus) {
    Log.println("  Skipped, the car isn't connected over CAN");
    return;
  }
  cmd("ATSH7E0", 3000);
  float v;
  float boostMbar = NAN;
  renaultOil = testDid(0x2007, "Oil temp", "C", v);
  if (renaultOil) put(g_live.oilC, v);
  renaultBaro = testDid(0x2009, "Atmospheric pressure", "mbar", v);
  if (renaultBaro) renaultBaroMbar = v;
  renaultBoost = testDid(0x2401, "Boost pressure", "mbar", boostMbar);
  if (renaultBoost) {
    boostAbsolute = boostMbar > 600.0f;
    Log.printf("  Boost pressure looks %s\n", boostAbsolute ? "absolute (about atmospheric at idle)" : "relative (about zero at idle)");
  }
  renaultVolt = testDid(0x2005, "Battery voltage", "V", v);
  if (renaultVolt) put(g_live.batteryV, v);
  float extra;
  testDid(0x240B, "Intake manifold pressure", "mbar", extra);
  testDid(0x2402, "Boost setpoint", "hPa", extra);
  if (!renaultOil && !renaultBoost && !renaultBaro && !renaultVolt) {
    Log.println("  No replies, going back to standard OBD addressing");
    cmd("ATSH7DF", 3000);
  }
}

static bool bmwParse(const String& reply, bool raw, uint8_t* d, int* n) {
  String s = reply;
  s.replace(" ", "");
  int start = 0;
  while (start <= (int)s.length()) {
    int end = s.indexOf('|', start);
    if (end < 0) end = s.length();
    String line = s.substring(start, end);
    int idx = line.indexOf("624402");
    if (idx >= 0) {
      int bytesAfter = ((int)line.length() - (idx + 6)) / 2;
      int count;
      if (raw) {
        if (idx < 2) return false;
        int pci = (int)strtol(line.substring(idx - 2, idx).c_str(), nullptr, 16);
        count = pci - 3;
        if (count < 1 || count > 4) return false;
        if (count > bytesAfter) count = bytesAfter;
      } else {
        count = bytesAfter > 4 ? 4 : bytesAfter;
      }
      for (int i = 0; i < count; i++) {
        d[i] = (uint8_t)strtol(line.substring(idx + 6 + i * 2, idx + 8 + i * 2).c_str(), nullptr, 16);
      }
      *n = count;
      return count > 0;
    }
    start = end + 1;
  }
  return false;
}

static void bmwRestore() {
  cmd("ATCRA", 2000);
  cmd("ATCEA", 2000);
  cmd("ATCAF1", 2000);
  cmd("ATH0", 2000);
  cmd("ATSH7DF", 2000);
}

static bool bmwQuery(int variant, uint8_t* d, int* n, String* replyOut) {
  String r;
  bool raw = variant < 2;
  if (variant < 2) {
    cmd("ATCAF0", 2000);
    cmd("ATSH6F1", 2000);
    cmd("ATH1", 2000);
    cmd(variant == 0 ? "ATCRA612" : "ATCRA", 2000);
    r = cmd("1203224402", 2000);
  } else {
    cmd("ATCAF1", 2000);
    cmd("ATSH6F1", 2000);
    cmd("ATH0", 2000);
    cmd("ATCEA12", 2000);
    cmd("ATCRA612", 2000);
    r = cmd("224402", 2000);
  }
  if (replyOut) *replyOut = r;
  return bmwParse(r, raw, d, n);
}

static void bmwDecode(const uint8_t* d, int n, float* a, float* b) {
  if (n == 1) {
    *a = (float)d[0] - 60.0f;
    *b = d[0] * 0.75f - 48.0f;
  } else {
    uint16_t raw = ((uint16_t)d[0] << 8) | d[1];
    *a = (float)(int16_t)raw * 0.1f;
    *b = raw * 0.75f - 48.0f;
  }
}

static bool bmwPlausible(float t) { return t > -40.0f && t < 200.0f; }

static bool kwpRestore() {
  for (int i = 0; i < 2; i++) {
    if (cmd("ATSHC133F1", 2000).indexOf("OK") >= 0) return true;
  }
  return false;
}

static void kwpOilOff(const char* why) {
  Log.printf("BMW oil over KWP: %s, turning it off and restarting the adapter\n", why);
  bmwOil = false;
  bmwKwpOil = false;
  initAdapter();
  Log.printf("0100 -> %s\n", cmd("0100", 10000).c_str());
}

static bool kwpReadOil(float& out, String* replyOut) {
  String r = cmd("ATSH8112F1", 2000);
  if (r.indexOf("OK") >= 0) r = cmd("21561", 2000);
  if (replyOut) *replyOut = r;
  return ecuKwpOil(r.c_str(), out);
}

static void probeKwpOil() {
  if (g_settings.vehicle != "bmwe8x" || !kwpBus) {
    Log.println("  Skipped, the car isn't connected over CAN");
    return;
  }
  Log.println("  Not CAN, trying 21 56 over KWP (probably oil temperature, not confirmed)");
  float v = NAN;
  bool ok = false;
  for (int i = 0; i < 2 && !ok; i++) {
    String reply;
    ok = kwpReadOil(v, &reply);
    Log.printf("  2156 -> %s\n", reply.c_str());
  }
  bool restored = kwpRestore();
  String check = cmd("0100", 5000);
  Log.printf("  normal readings after it: 0100 -> %s\n", check.c_str());
  if (!restored || check.indexOf("4100") < 0) {
    kwpOilOff("normal readings stopped");
    return;
  }
  if (!ok) {
    Log.println("  No usable reply, oil temperature stays unavailable");
    return;
  }
  Log.printf("  using it as oil temperature: %.1f C\n", v);
  bmwOil = true;
  bmwKwpOil = true;
  put(g_live.oilC, v);
}

static bool bmwReadOil(float& out) {
  if (bmwKwpOil) {
    bool read = kwpReadOil(out, nullptr);
    if (!kwpRestore() && client->isConnected()) kwpOilOff("couldn't go back to normal readings");
    return read;
  }
  uint8_t d[4];
  int n = 0;
  String reply;
  bool ok = bmwQuery(bmwVariant, d, &n, &reply);
  bmwRestore();
  if (!ok) return false;
  float a, b;
  bmwDecode(d, n, &a, &b);
  out = bmwFormula == 0 ? a : b;
  return bmwPlausible(out);
}

static void probeBmw() {
  Log.println("\n--- BMW engine ECU request (22 4402 to the DME at 0x12) ---");
  bmwOil = false;
  bmwKwpOil = false;
  if (worked[0x5C]) {
    Log.println("  Standard PID 5C already works, so no BMW request is needed");
    return;
  }
  if (!canBus) {
    probeKwpOil();
    return;
  }
  const char* names[] = {"raw frame, reply filter 612", "raw frame, no reply filter", "extended addressing 12"};
  for (int v = 0; v < 3; v++) {
    uint8_t d[4];
    int n = 0;
    String reply;
    bool ok = bmwQuery(v, d, &n, &reply);
    Log.printf("  variant %d (%s): %s\n", v, names[v], reply.c_str());
    if (!ok) continue;
    float a, b;
    bmwDecode(d, n, &a, &b);
    float coolant = NAN;
    readValue(0x05, coolant);
    Log.printf("  got %d byte(s), reading A %.1f C, reading B %.1f C, coolant %.1f C\n", n, a, b, coolant);
    bool pa = bmwPlausible(a), pb = bmwPlausible(b);
    if (pa && pb && !isnan(coolant)) bmwFormula = fabsf(a - coolant) <= fabsf(b - coolant) ? 0 : 1;
    else bmwFormula = pa ? 0 : 1;
    bmwVariant = v;
    bmwOil = true;
    put(g_live.oilC, bmwFormula == 0 ? a : b);
    Log.printf("  using variant %d and reading %c\n", v, bmwFormula == 0 ? 'A' : 'B');
    break;
  }
  if (!bmwOil) Log.println("  No usable reply from the DME, oil temperature stays unavailable");
  bmwRestore();
}

static void printSummary() {
  Log.println("\n--- Summary: will each planned screen work? ---");
  summaryLine("RPM", worked[0x0C], "PID 0C");
  summaryLine("Speed", worked[0x0D], "PID 0D");
  summaryLine("Coolant", worked[0x05], "PID 05");
  summaryLine("Oil temp", worked[0x5C] || renaultOil || bmwOil,
              worked[0x5C] ? "PID 5C" : (renaultOil ? "Renault request 22 2007" : (bmwKwpOil ? "BMW request 21 56 over KWP, not confirmed" : bmwOil ? "BMW request 22 4402" : "not available")));
  summaryLine("Boost", worked[0x0B] || renaultBoost,
              renaultBoost ? "Renault boost pressure 22 2401"
                           : (worked[0x33] ? "MAP 0B minus baro 33"
                                           : (worked[0x0B] ? "MAP 0B, baro assumed 101.3 kPa" : "MAP 0B not available")));
  summaryLine("Voltage", worked[0x42] || renaultVolt,
              worked[0x42] ? "PID 42" : (renaultVolt ? "Renault request 22 2005" : "PID 42 not available (ATRV adapter voltage still works)"));
  bool lambdaOk = worked[0x24] || worked[0x25] || worked[0x34] || worked[0x35];
  bool o2Volts = worked[0x14] || worked[0x15];
  summaryLine("Lambda", lambdaOk,
              lambdaOk ? "lambda PIDs" : (o2Volts ? "only O2 voltage PIDs" : "no O2 PIDs"));
  Log.println("Check the values above against the car: coolant vs the dash gauge, speed vs the speedo,");
  Log.println("RPM at idle, and MAP/boost near 0 bar at idle.\n");
}

static bool isBmw() { return g_settings.vehicle == "bmwe8x" || g_settings.vehicle == "bmwe8xturbo"; }

static void tryCan() {
  Log.println("The car answered, but not over CAN. Trying CAN...");
  cmd("ATSP6", 3000);
  String r = cmd("0100", 10000);
  Log.printf("0100 over CAN -> %s\n", r.c_str());
  if (r.indexOf("4100") >= 0) {
    canBus = true;
    Log.println("Using CAN");
    return;
  }
  canRefused = true;
  for (int i = 0; i < 3; i++) {
    cmd("ATSP0", 3000);
    r = cmd("0100", 10000);
    Log.printf("No CAN, going back: 0100 -> %s\n", r.c_str());
    if (r.indexOf("4100") >= 0) return;
    delay(1000);
  }
}

static void probe() {
  memset(supported, 0, sizeof supported);
  memset(worked, 0, sizeof worked);
  carAnswered = false;
  Log.println("\n--- Probing supported PIDs ---");

  String warmUp = cmd("0100", 10000);
  Log.printf("0100 warm-up -> %s\n", warmUp.c_str());
  String protocol = cmd("ATDP", 3000);
  canBus = protocol.indexOf("CAN") >= 0;
  kwpBus = protocol.indexOf("14230") >= 0;
  Log.printf("ATDP -> %s\n", protocol.c_str());
  if (isBmw() && !canBus && !canRefused && warmUp.indexOf("4100") >= 0) tryCan();

  uint8_t d[8];
  for (int base = 0x00; base <= 0x60; base += 0x20) {
    int n = readPid(base, d, 4);
    if (n < 4) {
      Log.printf("PID %02X: no valid reply (ignition on? engine running?)\n", base);
      break;
    }
    carAnswered = true;
    for (int i = 0; i < 32; i++) {
      if (d[i / 8] & (0x80 >> (i % 8))) supported[base + 1 + i] = true;
    }
    if (!(d[3] & 0x01)) break;
  }

  Log.print("Supported PIDs:");
  for (int p = 1; p <= 0x80; p++) {
    if (supported[p]) Log.printf(" %02X", p);
  }
  Log.println();

  Log.println("\nKey readings:");
  for (const KeyPid& k : KEYS) {
    if (!supported[k.pid]) {
      Log.printf("  %-18s (01%02X): NOT supported\n", k.name, k.pid);
      continue;
    }
    float v;
    if (readValue(k.pid, v)) {
      worked[k.pid] = true;
      Log.printf("  %-18s (01%02X): supported, %.*f %s\n", k.name, k.pid, decimals(k), v, k.unit);
    } else {
      Log.printf("  %-18s (01%02X): supported, but no usable reply\n", k.name, k.pid);
    }
  }
  if (g_settings.vehicle == "meganers3" || g_settings.vehicle == "clio4rs" || g_settings.vehicle == "megane4rs") probeRenault();
  if (isBmw()) probeBmw();
  printSummary();
  Log.println("--- Probe done ---\n");
  carCheckedAt = millis();
}

static void checkCarAgain() {
  if (carAnswered || millis() - carCheckedAt < CAR_CHECK_MS) return;
  bool answered = cmd("0100", 10000).indexOf("4100") >= 0;
  carCheckedAt = millis();
  if (!answered) return;
  Log.println("The car is answering now, checking what it supports again");
  probe();
  resetRate();
}

static void pollOnce() {
  uint32_t t0 = millis();
  String line;
  float map = NAN, baro = NAN;

  for (const KeyPid& k : KEYS) {
    if (!supported[k.pid]) continue;
    float v;
    if (!readValue(k.pid, v)) continue;
    switch (k.pid) {
      case 0x0C: put(g_live.rpm, v); break;
      case 0x0D: put(g_live.speedKph, v); break;
      case 0x05: put(g_live.coolantC, v); break;
      case 0x5C: if (!renaultOil) put(g_live.oilC, v); break;
      case 0x0B: if (!renaultBoost) put(g_live.mapKpa, v); break;
      case 0x33: if (!renaultBoost) g_live.baroKpa = v; break;
      default: break;
    }
    if (k.pid == 0x0B) map = v;
    if (k.pid == 0x33) baro = v;
    char buf[48];
    snprintf(buf, sizeof buf, "%s %.*f%s | ", k.name, decimals(k), v, k.unit);
    line += buf;
  }

  static uint32_t cycle = 0;
  bool slow = (cycle++ % 10) == 0;
  float rv;
  if (renaultBoost && readDidValue(0x2401, rv)) {
    float baroMbar = isnan(renaultBaroMbar) ? 1013.0f : renaultBaroMbar;
    float absMbar = boostAbsolute ? rv : rv + baroMbar;
    map = absMbar / 10.0f;
    baro = baroMbar / 10.0f;
    put(g_live.mapKpa, map);
    g_live.baroKpa = baro;
  }
  if (slow) {
    if (renaultBaro && readDidValue(0x2009, rv)) renaultBaroMbar = rv;
    if (renaultOil && readDidValue(0x2007, rv)) put(g_live.oilC, rv);
    if (renaultVolt && readDidValue(0x2005, rv)) put(g_live.batteryV, rv);
    if (!renaultVolt) {
      float av = cmd("ATRV", 2000).toFloat();
      if (av > 0.0f) put(g_live.batteryV, av);
    }
  }
  if (renaultOil && !isnan(g_live.oilC)) {
    char buf[32];
    snprintf(buf, sizeof buf, "Oil %.1fC | ", (float)g_live.oilC);
    line += buf;
  }
  if (!isnan(g_live.batteryV)) {
    char buf[32];
    snprintf(buf, sizeof buf, "Batt %.2fV | ", (float)g_live.batteryV);
    line += buf;
  }

  if (!isnan(map)) {
    float b = isnan(baro) ? 101.3f : baro;
    char buf[48];
    snprintf(buf, sizeof buf, "BOOST %.2f bar | ", (map - b) / 100.0f);
    line += buf;
  }

  Log.printf("%s%ums\n", line.c_str(), (unsigned)(millis() - t0));
}

static String lineBuf;

static bool pollAllMode = false;

static float thrZero = NAN;
static float thrSaved = NAN;
static float thrRaw = NAN;
static bool thrLoaded = false;

static float throttleScaled(float raw) {
  if (!thrLoaded) {
    thrLoaded = true;
    Preferences p;
    if (p.begin("ventpuck", true)) {
      thrZero = p.getFloat("thrZero", NAN);
      p.end();
    }
    thrSaved = thrZero;
  }
  thrRaw = raw;
  static int lowRun = 0;
  static float lowMax = 0.0f;
  if (raw < 30.0f && (isnan(thrZero) || raw < thrZero)) {
    lowMax = lowRun == 0 ? raw : fmaxf(lowMax, raw);
    if (++lowRun >= 5) {
      thrZero = lowMax;
      lowRun = 0;
    }
  } else {
    lowRun = 0;
  }
  if (!isnan(thrZero) && (isnan(thrSaved) || thrSaved - thrZero >= 0.5f)) {
    Preferences p;
    if (p.begin("ventpuck", false)) {
      p.putFloat("thrZero", thrZero);
      p.end();
      thrSaved = thrZero;
    }
  }
  float z = isnan(thrZero) ? 0.0f : thrZero;
  float out = (raw - z) * 100.0f / (100.0f - z);
  if (out < 0.0f) out = 0.0f;
  if (out > 100.0f) out = 100.0f;
  return out;
}

static const uint32_t TEMP_MS = 2000;
static const uint32_t VOLT_MS = 1000;
static const uint32_t BMW_OIL_MS = 5000;

static void pollNeeded() {
  static uint32_t cycle = 0;
  static uint32_t lastLog = 0;
  uint32_t t0 = millis();
  bool slow = (cycle++ % 10) == 0;
  uint32_t mainMask = g_want.main;
  uint32_t secMask = g_want.secondary;
  bool any = false;
  float v;
  auto need = [&](int bit) { return (mainMask & (1u << bit)) || (slow && (secMask & (1u << bit))); };
  static uint32_t lastSlowRead[10] = {0};
  uint32_t now = millis();
  auto needSlow = [&](int bit, float current, uint32_t everyMs) {
    if (!((mainMask | secMask) & (1u << bit))) return false;
    uint32_t wait = isnan(current) ? 500 : everyMs;
    if (lastSlowRead[bit] && now - lastSlowRead[bit] < wait) return false;
    lastSlowRead[bit] = now;
    return true;
  };

  if (need(M_RPM) && readValue(0x0C, v)) {
    put(g_live.rpm, v);
    any = true;
  }
  if (need(M_SPEED) && readValue(0x0D, v)) {
    put(g_live.speedKph, v);
    g_live.speedStamp = millis();
    any = true;
  }
  if (needSlow(M_COOLANT, g_live.coolantC, TEMP_MS) && readValue(0x05, v)) {
    put(g_live.coolantC, v);
    any = true;
  }
  bool oilOver = g_settings.oilWarning > 0 && g_live.oilC >= g_settings.oilWarning;
  if (needSlow(M_OIL, g_live.oilC, bmwOil && !oilOver ? BMW_OIL_MS : TEMP_MS)) {
    if (renaultOil) {
      if (readDidValue(0x2007, v)) {
        put(g_live.oilC, v);
        any = true;
      }
    } else if (bmwOil) {
      if (bmwReadOil(v)) {
        put(g_live.oilC, v);
        any = true;
      } else if (!oilOver && !isnan(g_live.oilC)) {
        lastSlowRead[M_OIL] = now - (BMW_OIL_MS - TEMP_MS);
      }
    } else if (worked[0x5C] && readValue(0x5C, v)) {
      put(g_live.oilC, v);
      any = true;
    }
  }
  if (need(M_BOOST)) {
    if (renaultBoost) {
      if (slow && renaultBaro && readDidValue(0x2009, v)) renaultBaroMbar = v;
      if (readDidValue(0x2401, v)) {
        float baroMbar = isnan(renaultBaroMbar) ? 1013.0f : renaultBaroMbar;
        float absMbar = boostAbsolute ? v : v + baroMbar;
        put(g_live.mapKpa, absMbar / 10.0f);
        g_live.baroKpa = baroMbar / 10.0f;
        any = true;
      }
    } else {
      if (slow && worked[0x33] && readValue(0x33, v)) g_live.baroKpa = v;
      if (readValue(0x0B, v)) {
        put(g_live.mapKpa, v);
        any = true;
      }
    }
  }
  if (needSlow(M_VOLTAGE, g_live.batteryV, VOLT_MS)) {
    if (renaultVolt) {
      if (readDidValue(0x2005, v)) {
        put(g_live.batteryV, v);
        any = true;
      }
    } else {
      float av = cmd("ATRV", 2000).toFloat();
      if (av > 0.0f) {
        put(g_live.batteryV, av);
        any = true;
      }
    }
  }
  if (worked[0x0F] && needSlow(M_IAT, g_live.iatC, TEMP_MS) && readValue(0x0F, v)) {
    put(g_live.iatC, v);
    any = true;
  }
  if (worked[0x04] && need(M_LOAD) && readValue(0x04, v)) {
    put(g_live.loadPct, v);
    any = true;
  }
  if (worked[0x11] && need(M_THROTTLE) && readValue(0x11, v)) {
    put(g_live.throttlePct, throttleScaled(v));
    any = true;
  }
  if (worked[0x46] && needSlow(WANT_AMBIENT, g_live.ambientC, TEMP_MS) && readValue(0x46, v)) {
    put(g_live.ambientC, v);
    any = true;
  }
  if (!any) delay(30);
  if (millis() - lastLog > 1000) {
    lastLog = millis();
    uint32_t span = lastLog - rateStart;
    float perSec = span ? replyCount * 1000.0f / span : 0.0f;
    float avgMs = replyCount ? (float)replyMs / replyCount : 0.0f;
    logInterval(false);
    Log.printf("rpm %.0f speed %.0f coolant %.1f oil %.1f map %.1f baro %.1f batt %.2f load %.1f thr %.1f (raw %.1f) | want %02X/%02X | %ums | %.1f reads/s, avg %.0f ms\n",
                  (float)g_live.rpm, (float)g_live.speedKph, (float)g_live.coolantC, (float)g_live.oilC,
                  (float)g_live.mapKpa, (float)g_live.baroKpa, (float)g_live.batteryV, (float)g_live.loadPct,
                  (float)g_live.throttlePct, thrRaw, (unsigned)mainMask, (unsigned)secMask, (unsigned)(millis() - t0), perSec, avgMs);
    resetRate();
  }
}

static bool replyHasFailure(const String& r) {
  return r.indexOf("NO DATA") >= 0 || r.indexOf("UNABLE") >= 0 || r.indexOf("TIMEOUT") >= 0 ||
         r.indexOf("ERROR") >= 0 || r.indexOf('?') >= 0 || r.indexOf("WRITE FAILED") >= 0;
}

static void dropDtcCommand() {
  if (g_dtc.command == DTC_NONE && g_dtc.state != DTCS_SCANNING) return;
  g_dtc.command = DTC_NONE;
  g_dtc.state = DTCS_OFFLINE;
}

static void handleDtcCommand() {
  DtcCommand c = g_dtc.command;
  if (c == DTC_NONE) return;
  g_dtc.command = DTC_NONE;
  if (c == DTC_SCAN) {
    g_dtc.state = DTCS_SCANNING;
    String r = cmd("03", 6000);
    DtcList list;
    dtcParse(r.c_str(), &list);
    Log.printf("DTC scan reply: %s | %d code(s)\n", r.c_str(), list.count);
    if (list.count == 0 && replyHasFailure(r)) {
      g_dtc.count = 0;
      g_dtc.pendingCount = 0;
      g_dtc.state = DTCS_ERROR;
      return;
    }
    r = cmd("07", 6000);
    DtcList pending;
    dtcParse(r.c_str(), &pending, DTC_PENDING);
    g_dtc.pendingRead = pending.count > 0 || r.indexOf("47") >= 0;
    dtcRemove(&pending, list);
    Log.printf("DTC pending reply: %s | %d not already stored\n", r.c_str(), pending.count);
    r = cmd("0101", 6000);
    bool light = false;
    int reported = 0;
    g_dtc.statusRead = dtcStatusParse(r.c_str(), &light, &reported);
    g_dtc.engineLight = light;
    g_dtc.reported = reported;
    Log.printf("DTC status reply: %s | engine light %s, car reports %d\n", r.c_str(), !g_dtc.statusRead ? "unknown" : light ? "on" : "off", reported);
    for (int i = 0; i < pending.count; i++) strcpy(g_dtc.pending[i], pending.codes[i]);
    g_dtc.pendingCount = pending.count;
    for (int i = 0; i < list.count; i++) strcpy(g_dtc.codes[i], list.codes[i]);
    g_dtc.count = list.count;
    g_dtc.state = DTCS_DONE;
  } else if (c == DTC_CLEAR) {
    g_dtc.state = DTCS_SCANNING;
    float kph = NAN;
    bool speedRead = readValue(0x0D, kph) || readValue(0x0D, kph);
    DtcClearCheck check = dtcClearCheck(speedRead, kph);
    if (check != DTC_CLEAR_OK) {
      Log.printf("DTC clear refused: %s\n", check == DTC_CLEAR_MOVING ? "the car is moving" : "couldn't read the speed");
      g_dtc.state = check == DTC_CLEAR_MOVING ? DTCS_MOVING : DTCS_NO_SPEED;
      return;
    }
    String r = cmd("04", 6000);
    Log.printf("DTC clear reply: %s\n", r.c_str());
    if (r.indexOf("44") >= 0 && !replyHasFailure(r)) {
      g_dtc.count = 0;
      g_dtc.pendingCount = 0;
      g_dtc.state = DTCS_CLEARED;
    } else {
      g_dtc.state = DTCS_ERROR;
    }
  }
}

static void dropEcuScan() {
  g_ecuScan.start = false;
  if (g_ecuScan.state == ECUS_RUNNING) g_ecuScan.state = ECUS_OFFLINE;
}

static bool ecuScanGoing() {
  while (pauseRequested && !stopping && !pickRequested && !g_ecuScan.stop && client->isConnected()) {
    pauseActive = true;
    esp_task_wdt_reset();
    delay(100);
  }
  if (!pauseRequested) pauseActive = false;
  return !stopping && !pickRequested && !g_ecuScan.stop && client->isConnected();
}

static String ecuAsk(const char* request) {
  if (!canBus) return cmd(String(request) + "1", 3000);
  char frame[20];
  snprintf(frame, sizeof frame, "12%02X%s", (unsigned)(strlen(request) / 2), request);
  String padded = frame;
  while (padded.length() < 16) padded += "00";
  return cmd(padded, 3000);
}

static void ecuAddress() {
  if (canBus) {
    cmd("ATCAF0", 2000);
    cmd("ATSH6F1", 2000);
    cmd("ATH1", 2000);
    cmd("ATCRA612", 2000);
  } else {
    cmd("ATAL", 2000);
    Log.printf("  ATSH8112F1 -> %s\n", cmd("ATSH8112F1", 2000).c_str());
  }
}

static bool ecuAnswers() {
  const char* tests[] = {"1A80", "2100", "224402"};
  for (int attempt = 0; attempt < 2; attempt++) {
    if (attempt) Log.printf("  No answer, restarting the connection: ATPC -> %s\n", cmd("ATPC", 3000).c_str());
    for (const char* t : tests) {
      if (!ecuScanGoing()) return false;
      String r = ecuAsk(t);
      Log.printf("  test %s -> %s\n", t, r.c_str());
      if (ecuScanReply(t, r.c_str()) != ECU_NONE) return true;
    }
  }
  return false;
}

static void ecuScanBlocks() {
  static const int MAX_SILENT = 20;
  int total = ecuScanTotal();
  int before = 0;
  for (int b = 0; b < ECU_SCAN_BLOCK_COUNT; b++) {
    const EcuScanBlock& block = ECU_SCAN_BLOCKS[b];
    Log.printf("Service %02X, %s:\n", block.service, block.name);
    int values = 0, rejected = 0, silent = 0, silentRun = 0;
    const char* ended = "";
    for (int id = block.first; id <= block.last; id++) {
      if (!ecuScanGoing()) {
        ended = ", stopped early";
        break;
      }
      g_ecuScan.percent = (before + id - block.first) * 100 / total;
      if (ecuScanSkip(block.service, id)) continue;
      char request[12];
      ecuScanRequest(block, id, request, sizeof request);
      String r = ecuAsk(request);
      EcuReply kind = ecuScanReply(request, r.c_str());
      silentRun = kind == ECU_NONE ? silentRun + 1 : 0;
      if (kind == ECU_VALUE || kind == ECU_OTHER) {
        Log.printf("  %s -> %s%s\n", request, r.c_str(), kind == ECU_OTHER ? " (unexpected)" : "");
        if (kind == ECU_VALUE) g_ecuScan.found = g_ecuScan.found + 1;
        values++;
      } else if (kind == ECU_NONE) {
        silent++;
      } else {
        if (!rejected++) Log.printf("  first refusal: %s -> %s\n", request, r.c_str());
      }
      if (kind == ECU_NO_SERVICE) {
        ended = ", the car doesn't have this service";
        break;
      }
      if (silentRun >= MAX_SILENT) {
        ended = ", gave up after 20 without a reply";
        break;
      }
    }
    Log.printf("  %d logged, %d refused, %d without a reply%s\n", values, rejected, silent, ended);
    before += block.last - block.first + 1;
    if (!ecuScanGoing()) return;
  }
}

static void handleEcuScan() {
  if (!g_ecuScan.start) return;
  g_ecuScan.start = false;
  Log.println("\n--- Engine scan (reads only) ---");
  float kph = NAN;
  bool speedRead = readValue(0x0D, kph) || readValue(0x0D, kph);
  DtcClearCheck check = dtcClearCheck(speedRead, kph);
  if (check != DTC_CLEAR_OK) {
    Log.printf("Engine scan refused: %s\n", check == DTC_CLEAR_MOVING ? "the car is moving" : "couldn't read the speed");
    g_ecuScan.state = check == DTC_CLEAR_MOVING ? ECUS_MOVING : ECUS_NO_SPEED;
    return;
  }
  float rpm = NAN, coolant = NAN, intake = NAN;
  readValue(0x0C, rpm);
  readValue(0x05, coolant);
  readValue(0x0F, intake);
  Log.printf("%s, rpm %.0f, coolant %.1f C, intake air %.1f C\n", canBus ? "CAN" : "Not CAN", rpm, coolant, intake);
  clearLive();
  ecuAddress();
  bool answered = ecuAnswers();
  if (answered) ecuScanBlocks();
  bool connected = client->isConnected();
  EcuScanState result = !connected ? ECUS_OFFLINE : g_ecuScan.stop || stopping || pickRequested ? ECUS_STOPPED : answered ? ECUS_DONE : ECUS_NO_REPLY;
  Log.printf("--- Engine scan %s, %d value(s) found ---\n\n",
             result == ECUS_DONE ? "finished" : result == ECUS_NO_REPLY ? "got no answer" : result == ECUS_OFFLINE ? "lost the connection" : "stopped",
             (int)g_ecuScan.found);
  g_ecuScan.state = result;
  if (!connected || stopping || pickRequested) return;
  initAdapter();
  probe();
  resetRate();
}

static void handleSerial() {
  while (Serial.available()) {
    char c = (char)Serial.read();
    if (c != '\n' && c != '\r') {
      lineBuf += c;
      continue;
    }
    lineBuf.trim();
    if (lineBuf.length()) {
      if (lineBuf.equalsIgnoreCase("poll off")) {
        pollEnabled = false;
        Log.println("Polling off");
      } else if (lineBuf.equalsIgnoreCase("poll on")) {
        pollEnabled = true;
        Log.println("Polling on");
      } else if (lineBuf.equalsIgnoreCase("poll all")) {
        pollAllMode = true;
        Log.println("Polling everything");
      } else if (lineBuf.equalsIgnoreCase("poll ui")) {
        pollAllMode = false;
        Log.println("Polling what the screen needs");
      } else if (lineBuf.equalsIgnoreCase("probe")) {
        probe();
        if (supported[0x0D]) speedRate(3000);
      } else if (lineBuf.equalsIgnoreCase("bmw")) {
        probeBmw();
      } else if (lineBuf.equalsIgnoreCase("reinit")) {
        initAdapter();
      } else {
        Log.printf("> %s\n< %s\n", lineBuf.c_str(), cmd(lineBuf).c_str());
      }
    }
    lineBuf = "";
  }
}

LiveData g_live;
WantData g_want;
DtcStatus g_dtc;
EcuScanStatus g_ecuScan;

static volatile bool stopped = false;

static void disconnectClient() {
  if (!client || !client->isConnected()) return;
  client->disconnect();
  uint32_t t0 = millis();
  while (client->isConnected() && millis() - t0 < 1000) delay(10);
}

static void parkTask() {
  esp_task_wdt_delete(nullptr);
  disconnectClient();
  stopped = true;
  for (;;) vTaskSuspend(nullptr);
}

static void watchdogStart() {
  esp_task_wdt_config_t cfg = {.timeout_ms = WDT_MS, .idle_core_mask = 1 << 0, .trigger_panic = true};
  esp_err_t e = esp_task_wdt_reconfigure(&cfg);
  if (e == ESP_ERR_INVALID_STATE) e = esp_task_wdt_init(&cfg);
  if (e == ESP_OK) e = esp_task_wdt_add(nullptr);
  Log.printf("OBD watchdog: %s\n", e == ESP_OK ? "on" : esp_err_to_name(e));
}

static void obdTask(void*) {
  Log.println("\nVentPuck OBD starting");
  watchdogStart();
  NimBLEDevice::init("VentPuck");
  NimBLEDevice::setMTU(247);
  NimBLEDevice::setSecurityAuth(true, false, true);
  const uint8_t keyDistEnc = 0x01;
  NimBLEDevice::setSecurityInitKey(keyDistEnc);
  NimBLEDevice::setSecurityRespKey(keyDistEnc);
  Log.printf("Stored bonds: %d\n", NimBLEDevice::getNumBonds());
  loadNoPair();

  for (;;) {
    g_live.state = OBD_SEARCHING;
    esp_task_wdt_reset();
    for (;;) {
      esp_task_wdt_reset();
      if (stopping) parkTask();
      if (pickRequested) {
        pickLoop();
        continue;
      }
      if (pauseRequested) {
        if (!pauseActive) {
          NimBLEDevice::getScan()->clearResults();
          pauseActive = true;
          Log.println("Adapter search paused");
        }
        delay(200);
        continue;
      }
      if (connectAdapter()) break;
      esp_task_wdt_reset();
      if (stopping) parkTask();
      if (pickRequested) continue;
      Log.println("Retrying in 3 s...\n");
      for (int i = 0; i < 30 && !pauseRequested && !pickRequested; i++) delay(100);
    }
    esp_task_wdt_reset();
    if (stopping) parkTask();
    g_live.state = OBD_CONNECTED;
    lastTimedOut = false;
    initAdapter();
    if (!gotPrompt) tryPairingAgain(currentAddress);
    else if (pairTimedOut) setNoPair(currentAddress);
    probe();
    logInterval(true);
    resetRate();
    dropDtcCommand();
    dropEcuScan();
    g_live.state = OBD_LIVE;

    while (!stopping && !pickRequested && client && client->isConnected()) {
      esp_task_wdt_reset();
      handleSerial();
      handleDtcCommand();
      if (!pauseRequested) handleEcuScan();
      pauseActive = pauseRequested;
      if (pauseActive) holdLive();
      if (pollEnabled && !pauseActive) {
        checkCarAgain();
        if (pollAllMode) pollOnce();
        else pollNeeded();
      } else {
        delay(50);
        resetRate();
      }
      if (!pauseActive) expireStale();
    }
    if (stopping) parkTask();
    if (pickRequested) {
      disconnectClient();
    } else {
      Log.println("Disconnected, reconnecting...");
      if (millis() - connectedAt < FAST_TRIAL_MS) {
        tryPairingAgain(currentAddress);
        useAck("the connection dropped early");
        slowLink("the fast connection dropped early");
      } else if (refusedAt && millis() - refusedAt < FAST_TRIAL_MS) {
        slowLink("the connection dropped after refusing the adapter's speed");
      }
    }
    g_live.state = OBD_SEARCHING;
    dropDtcCommand();
    dropEcuScan();
    clearLive();
    delay(1000);
  }
}

void obdStop() { stopping = true; }

void obdPickSearch() {
  pickSearch = true;
  pickRequested = true;
}

void obdPickEnd() { pickRequested = false; }

PickState obdPickState() { return pickSearch ? PICK_WAITING : pickProgress; }

const FoundList& obdPickFound() { return found; }

void obdPause(bool pause) {
  pauseRequested = pause;
  if (!pause) {
    pauseActive = false;
    return;
  }
  uint32_t t0 = millis();
  uint32_t limit = g_live.state == OBD_LIVE ? 3000 : 10000;
  while (g_live.state != OBD_CONNECTED && !pauseActive && millis() - t0 < limit) delay(20);
}

bool obdStopped() { return stopped || g_live.state == OBD_STARTING || g_live.state == OBD_SEARCHING; }

void obdStart() {
  promptSignal = xSemaphoreCreateBinary();
  xTaskCreatePinnedToCore(obdTask, "obd", 12288, nullptr, 1, nullptr, 0);
}
