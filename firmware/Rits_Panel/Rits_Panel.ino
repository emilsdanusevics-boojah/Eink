// Rīts panel: a 7.5" e-paper wall display in four quarters, controlled from your phone.
// Waveshare 7.5" V2 (800x480, black/white) on the Waveshare e-Paper ESP32 Driver Board.
//
// Each quarter (400x240) shows one module, chosen on the phone page the board serves on your
// home Wi-Fi: open http://rits.local/ (or the IP address shown on the screen at start-up).
// The page also has a Refresh button, settings, and firmware updates over Wi-Fi.
//
// The whole screen is redrawn with new data every 15 minutes (a full refresh, which also clears
// ghosting). Transport quarters update in between without flashing (partial refresh).
// It stays awake to answer the phone, so keep it on USB power.
//
// Libraries (Library Manager): GxEPD2, U8g2_for_Adafruit_GFX, ArduinoJson.
// Board: "ESP32 Dev Module". Partition Scheme: "Minimal SPIFFS (1.9MB APP with OTA/190KB SPIFFS)"
// (needed for updates over Wi-Fi; the first upload with this scheme has to be over USB).

#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include <GxEPD2_BW.h>
#include <U8g2_for_Adafruit_GFX.h>
#include <time.h>
#ifndef HOST_PREVIEW
#include <ESPmDNS.h>
#include <ArduinoOTA.h>
#include <esp_sleep.h>
#endif

// ---------- Change these ----------
const char *WIFI_SSID = "your-wifi-name";
const char *WIFI_PASS = "your-wifi-password";
const char *HOSTNAME = "rits";   // phone page at http://rits.local/
const float LAT = 56.960;        // home: near Brīvības iela 95, Riga
const float LON = 24.130;

// Stop groups (Rīgas Satiksme stop IDs, see saraksti.lv); a group can join two poles.
struct StopGroup { const char *title; const char *stops[2]; };
const StopGroup GROUPS[] = {
  {"Matīsa iela, uz centru", {"0269", "2020"}},       // bus, trolleybus towards Ģertrūdes iela
  {"Matīsa iela, no centra", {"0268", "2021"}},       // bus, trolleybus towards Tallinas iela
  {"Brīvības iela, uz Mežaparku", {"3227", ""}},      // tram 11 on Miera iela, towards Laima
  {"Laima, uz centru", {"3224", ""}},                 // tram 11 on Miera iela, towards Brīvības iela
};
const int GROUP_COUNT = sizeof(GROUPS) / sizeof(GROUPS[0]);
struct MapStop { float lat, lon; const char *label; int dx, dy; };
const MapStop MAP_STOPS[] = {
  {56.96028, 24.13067, "Matīsa iela", 10, -6},
  {56.95951, 24.12901, "Brīvības iela", -84, 16},
  {56.96347, 24.13180, "Laima", 9, 4},
};
// ----------------------------------

const char *FW_VERSION = "1.3.1";

// Why the board went to sleep; kept through deep sleep.
#ifndef HOST_PREVIEW
RTC_DATA_ATTR bool sleptEmpty = false;   // empty battery: stay asleep until it's charged
RTC_DATA_ATTR bool sleptNight = false;   // night pause: wake up quietly, no start-up screen
#else
bool sleptEmpty = false, sleptNight = false;
#endif

#include "namedays.h"
#include "map.h"
#include "settings.h"
#include "sources.h"
#include "modules.h"
#include "battery.h"

GxEPD2_BW<GxEPD2_750_T7, GxEPD2_750_T7::HEIGHT / 4> display(GxEPD2_750_T7(/*CS=*/15, /*DC=*/27, /*RST=*/26, /*BUSY=*/25));
SPIClass hspi(HSPI);

int renderCount = 0;       // tells the phone when to reload the picture
time_t lastFull = 0, lastLive = 0;
bool quarterDirty[4] = {false, false, false, false};
bool refreshRequested = false;  // Refresh button: new data for everything, full refresh
bool redrawRequested = false;   // settings changed: redraw with the data we have
time_t lastPhoneChange = 0;     // keeps the board awake a while after the phone changes something

bool isQuiet() {
  if (cfg.quietFrom == cfg.quietTo) return false;
  int h = now.tm_hour;
  return cfg.quietFrom < cfg.quietTo ? (h >= cfg.quietFrom && h < cfg.quietTo) : (h >= cfg.quietFrom || h < cfg.quietTo);
}

// Full refreshes on the clock: :00, :15, :30, :45 for 15 minutes (less often while away).
time_t nextFullAt() {
  long step = (cfg.away ? cfg.awayRefreshMinutes : cfg.refreshMinutes) * 60L;
  return lastFull ? (lastFull / step + 1) * step : time(nullptr);
}

uint16_t neededSources(int onlyQuarter = -1) {
  uint16_t m = 0;
  for (int q = 0; q < 4; q++)
    if (onlyQuarter < 0 || q == onlyQuarter) m |= moduleFor(cfg.layout[q]).sources;
  return m;
}

#include "tags.h"
#include "web.h"

bool fetchOne(Source id, String &err) {
  switch (id) {
    case S_WEATHER: return fetchWeather(err);
    case S_AIR: return fetchAir(err);
    case S_WARN: return fetchWarnings(err);
    case S_DEPS: return fetchDepartures(err);
    case S_GPS: return fetchVehicles(err);
    case S_PRICE: return fetchPrices(err);
    case S_PLANES: return fetchPlanes(err);
    case S_RAINMAP: return fetchRainMap(err);
    case S_BUDGET: return fetchBudget(err);
  }
  return false;
}

// Fetches the sources in mask that are due (or all of them, with force).
void updateSources(uint16_t mask, bool force) {
  for (auto &s : SOURCES) {
    if (!(mask & s.id)) continue;
    time_t t = time(nullptr);
    bool due = force || !s.okAt || s.maxAgeMin == 0 || t - s.okAt >= s.maxAgeMin * 60L - 30;
    if (s.id == S_PRICE && price.ok && price.hours <= 24 && now.tm_hour >= 14 && t - s.triedAt >= 20 * 60) due = true;  // tomorrow's prices
    bool failedRecently = s.triedAt > s.okAt && t - s.triedAt < 120;
    if (!due || (failedRecently && !force)) continue;
    if (s.id == S_GPS && !source(S_DEPS).okAt) continue;  // positions are matched to departures
    s.triedAt = t;
    String err;
    if (fetchOne(s.id, err)) { s.okAt = time(nullptr); s.error = ""; }
    else { s.error = err; Serial.printf("%s: %s\n", s.name, err.c_str()); }
    server.handleClient();  // stay responsive between fetches
  }
  getLocalTime(&now, 0);
}

// ---------- pushing the canvas to the panel ----------

void pushToPanel(bool full, int x = 0, int y = 0, int w = 800, int h = 480) {
  if (full) display.setFullWindow();
  else display.setPartialWindow(x, y, w, h);
  display.firstPage();
  do { display.drawBitmap(0, 0, canvas.getBuffer(), 800, 480, GxEPD_WHITE, GxEPD_BLACK); } while (display.nextPage());
  display.powerOff();  // keeps the controller's memory, so partial refreshes still work
  renderCount++;
}

void renderFull() {
  drawAll();
  pushToPanel(true);
  lastFull = lastLive = time(nullptr);
}

// Redraws some quarters with one partial refresh covering them.
void renderQuarters(const bool which[4]) {
  int x0 = 800, y0 = 480, x1 = 0, y1 = 0;
  for (int q = 0; q < 4; q++) {
    if (!which[q]) continue;
    drawQuarter(q);
    x0 = min(x0, QX[q]); y0 = min(y0, QY[q]);
    x1 = max(x1, QX[q] + QW); y1 = max(y1, QY[q] + QH);
  }
  if (x1 == 0) return;
  drawDividers();
  pushToPanel(false, x0, y0, x1 - x0, y1 - y0);
}

// ---------- sleep ----------

void sleepFor(long seconds) {
  Serial.printf("Sleeping %ld s\n", seconds);
  display.hibernate();
#ifndef HOST_PREVIEW
  esp_sleep_enable_timer_wakeup((uint64_t)seconds * 1000000ULL);
  esp_deep_sleep_start();
#endif
}

// Empty battery: say so on the screen (it stays there without power) and check again every 30 min.
void sleepEmpty() {
  if (!sleptEmpty) {
    drawBatteryEmpty();
    pushToPanel(true);
  }
  sleptEmpty = true;
  sleepFor(30 * 60);
}

// Night pause with "sleep" on: one last refresh with "Nakts pauze līdz 05:00", then off until then.
void sleepUntilMorning() {
  long secs = ((cfg.quietTo - now.tm_hour + 24) % 24) * 3600L - now.tm_min * 60L - now.tm_sec;
  if (secs <= 0) secs += 24 * 3600L;
  sleepingUntil = time(nullptr) + secs;
  drawAll();
  pushToPanel(true);
  sleptNight = true;
  sleepFor(secs + 20);
}

// ---------- Wi-Fi ----------

bool connectWifi() {
  if (WiFi.status() == WL_CONNECTED) return true;
  WiFi.mode(WIFI_STA);
  WiFi.setHostname(HOSTNAME);
  WiFi.setMinSecurity(WIFI_AUTH_WPA_PSK);
  WiFi.setAutoReconnect(true);
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  for (int i = 0; i < 40 && WiFi.status() != WL_CONNECTED; i++) delay(500);
  if (WiFi.status() != WL_CONNECTED) return false;
  Serial.printf("Wi-Fi OK: %s, signal %d dBm\n", WiFi.localIP().toString().c_str(), WiFi.RSSI());
  return true;
}

void drawBootScreen() {
  String url = "http://" + WiFi.localIP().toString() + "/";
  canvas.fillScreen(WHITE);
  drawQr(40, 120, 240, url);
  text.setFont(u8g2_font_luBS24_te);
  drawText(310, 150, "Rīts");
  text.setFont(u8g2_font_luRS14_te);
  drawText(310, 190, "Vadi ekrānu no telefona:");
  text.setFont(u8g2_font_luBS18_te);
  drawText(310, 228, String("http://") + HOSTNAME + ".local/");
  text.setFont(u8g2_font_luRS14_te);
  drawText(310, 262, "vai " + url);
  drawText(310, 304, "Notēmē kameru uz koda.");
  text.setFont(u8g2_font_luRS10_te);
  drawText(310, 350, String("Programmatūra ") + FW_VERSION + " · ielādē datus...");
}

void setup() {
  Serial.begin(115200);
  canvasPtr = new GFXcanvas1(800, 480);
  if (!canvasPtr->getBuffer()) {  // can't draw anything without it
    Serial.println("Not enough memory for the screen buffer");
    delay(5000);
    ESP.restart();
  }
  hspi.begin(13, 12, 14, 15);  // this board wires the panel to non-default SPI pins
  display.epd2.selectSPI(hspi, SPISettings(4000000, MSBFIRST, SPI_MODE0));
  display.init(115200);
  text.begin(canvas);
  text.setFontMode(1);
  text.setForegroundColor(GxEPD_BLACK);
  text.setBackgroundColor(GxEPD_WHITE);
  loadSettings();
  loadBudget();
  bool quietWake = false;
#ifndef HOST_PREVIEW
  quietWake = esp_sleep_get_wakeup_cause() == ESP_SLEEP_WAKEUP_TIMER;
#endif
  readBattery();
  // After an empty-battery sleep, wait for a clearly charged battery before starting again.
  if (isBatteryEmpty(quietWake && sleptEmpty ? 3.65f : 3.45f)) sleepEmpty();
  sleptEmpty = false;
  quietWake = quietWake && sleptNight;
  sleptNight = false;

  for (bool shown = false; !connectWifi();) {
    if (!shown) {
      drawMessage("Nav Wi-Fi", String("Neizdevās pieslēgties tīklam \"") + WIFI_SSID + "\". Mēģinu vēlreiz ik pēc minūtes.");
      pushToPanel(true);
      shown = true;
    }
    WiFi.disconnect(true);
    delay(60000);
  }
  configTzTime("EET-2EEST,M3.5.0/3,M10.5.0/4", "pool.ntp.org", "time.google.com");  // Europe/Riga
  getLocalTime(&now, 15000);

  MDNS.begin(HOSTNAME);
  MDNS.addService("http", "tcp", 80);
  ArduinoOTA.setHostname(HOSTNAME);  // Arduino IDE: Tools > Port > rits
  ArduinoOTA.onStart([] { Serial.println("OTA update starting"); });
  ArduinoOTA.begin();
  startWebServer();

  if (!quietWake) {  // waking up from the night pause: straight to the quarters
    drawBootScreen();
    pushToPanel(true);
  }
  updateSources(neededSources(), true);
  renderFull();
}

void loop() {
  server.handleClient();
  ArduinoOTA.handle();
  delay(2);

  static unsigned long lastCheck = 0;
  if (millis() - lastCheck < 1000) return;
  lastCheck = millis();
  if (!connectWifi()) return;
  getLocalTime(&now, 0);
  time_t t = time(nullptr);

  static unsigned long lastBattery = 0;
  if (cfg.batteryPin && millis() - lastBattery > 60000) {
    lastBattery = millis();
    bool wasLow = isBatteryLow();
    readBattery();
    if (isBatteryEmpty()) sleepEmpty();
    if (isBatteryLow() != wasLow) redrawRequested = true;  // show or hide the warning
  }

  // Live map sticker: the whole screen, every 30 seconds, even in quiet hours or away.
  // Changes from the phone wait until it ends.
  if (liveMapUntil) {
    if (t >= liveMapUntil) {
      liveMapUntil = 0;
      redrawRequested = true;
    } else {
      if (liveMapLast && t - liveMapLast < LIVE_MAP_EVERY) return;
      bool first = !liveMapLast;
      liveMapLast = t;
      updateSources(S_DEPS | S_GPS, false);
      drawLiveMap();
      pushToPanel(first);  // later frames: partial refresh, no flashing
      return;
    }
  }
  if (refreshRequested) {
    refreshRequested = redrawRequested = false;
    for (bool &d : quarterDirty) d = false;
    updateSources(neededSources(), true);
    renderFull();
    return;
  }
  if (redrawRequested) {  // after settings or the live map: full redraw, fetching only what's due
    redrawRequested = false;
    for (bool &d : quarterDirty) d = false;
    updateSources(neededSources(), false);
    renderFull();
    return;
  }
  bool dirty[4], any = false;
  for (int q = 0; q < 4; q++) { dirty[q] = quarterDirty[q]; quarterDirty[q] = false; any |= dirty[q]; }
  if (any) {  // a quarter changed on the phone
    uint16_t m = 0;
    for (int q = 0; q < 4; q++)
      if (dirty[q]) m |= neededSources(q);
    updateSources(m, false);
    renderQuarters(dirty);
    return;
  }
  if (isQuiet()) {
    // Not straight after start-up or a change on the phone, so there's time to fix the settings.
    if (cfg.sleepWhenQuiet && millis() > 5 * 60000UL && t - lastPhoneChange > 5 * 60) sleepUntilMorning();
    return;
  }
  if (t >= nextFullAt()) {
    updateSources(neededSources(), false);
    renderFull();
    return;
  }
  if (!cfg.away && cfg.liveSeconds > 0 && t - lastLive >= cfg.liveSeconds) {
    bool live[4];
    uint16_t m = 0;
    for (int q = 0; q < 4; q++) {
      const Module &mod = moduleFor(cfg.layout[q]);
      live[q] = mod.live;
      if (mod.live) m |= mod.sources;
    }
    lastLive = t;
    if (!m) return;
    updateSources(m, false);
    renderQuarters(live);
  }
}
