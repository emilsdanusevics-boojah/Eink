// Settings chosen on the phone page, kept in the ESP32's flash (NVS) as one JSON text.
#pragma once
#include <Preferences.h>

const int MAX_JOBS = 8;
struct Job { char name[32]; char date[11]; };  // date "YYYY-MM-DD"

// Saved layouts ("Morning", "Guests"...), switched from the phone page or by tapping an NFC sticker.
// The id stays the same when others are deleted, so a sticker keeps working.
const int MAX_PRESETS = 8;
struct Preset { int id; char name[24]; char layout[4][12]; };

struct Settings {
  char layout[4][12] = {"now", "departures", "wear", "map"};  // top left, top right, bottom left, bottom right
  int refreshMinutes = 15;  // full refresh, new data
  int liveSeconds = 60;     // transit quadrants in between (0 = off)
  int quietFrom = 1;        // no automatic refreshes from 01:00 ...
  int quietTo = 5;          // ... until 05:00 (same hour twice = never quiet)
  bool sleepWhenQuiet = false;  // deep sleep through the pause: saves battery, but the phone can't reach it
  int batteryPin = 0;       // ADC pin with the battery voltage divider (0 = no battery sensor)
  float batteryRatio = 2.0; // battery volts / pin volts (2.0 for two equal resistors)
  int batteryLow = 20;      // warn at or below this percentage
  int walk[4] = {4, 4, 6, 7};  // minutes on foot to each stop group
  char guestSsid[33] = "";
  char guestPass[64] = "";
  char budgetUrl[256] = "";
  Job jobs[MAX_JOBS];
  int jobCount = 0;
  Preset presets[MAX_PRESETS];
  int presetCount = 0;
  int nextPresetId = 1;
  // Away: switched by the sticker at the front door. Refreshes less often and shows "Prom".
  int awayPreset = 0;          // saved layout to show while away (0 = keep the current one)
  int awayRefreshMinutes = 60;
  bool away = false;
  long awaySince = 0;          // unix time
  char homeLayout[4][12] = {"", "", "", ""};  // the layout to go back to
} cfg;

Preset *findPreset(int id) {
  for (int i = 0; i < cfg.presetCount; i++)
    if (cfg.presets[i].id == id) return &cfg.presets[i];
  return nullptr;
}

void settingsToJson(JsonObject doc) {
  JsonArray l = doc["layout"].to<JsonArray>();
  for (auto &q : cfg.layout) l.add(q);
  doc["refreshMinutes"] = cfg.refreshMinutes;
  doc["liveSeconds"] = cfg.liveSeconds;
  doc["quietFrom"] = cfg.quietFrom;
  doc["quietTo"] = cfg.quietTo;
  doc["sleepWhenQuiet"] = cfg.sleepWhenQuiet;
  doc["batteryPin"] = cfg.batteryPin;
  doc["batteryRatio"] = cfg.batteryRatio;
  doc["batteryLow"] = cfg.batteryLow;
  JsonArray wk = doc["walk"].to<JsonArray>();
  for (int m : cfg.walk) wk.add(m);
  doc["guestSsid"] = cfg.guestSsid;
  doc["guestPass"] = cfg.guestPass;
  doc["budgetUrl"] = cfg.budgetUrl;
  JsonArray jobs = doc["jobs"].to<JsonArray>();
  for (int i = 0; i < cfg.jobCount; i++) {
    JsonObject j = jobs.add<JsonObject>();
    j["name"] = cfg.jobs[i].name;
    j["date"] = cfg.jobs[i].date;
  }
  JsonArray ps = doc["presets"].to<JsonArray>();
  for (int i = 0; i < cfg.presetCount; i++) {
    JsonObject o = ps.add<JsonObject>();
    o["id"] = cfg.presets[i].id;
    o["name"] = cfg.presets[i].name;
    JsonArray l = o["layout"].to<JsonArray>();
    for (auto &q : cfg.presets[i].layout) l.add(q);
  }
  doc["nextPresetId"] = cfg.nextPresetId;
  doc["awayPreset"] = cfg.awayPreset;
  doc["awayRefreshMinutes"] = cfg.awayRefreshMinutes;
  doc["away"] = cfg.away;
  doc["awaySince"] = cfg.awaySince;
  JsonArray h = doc["homeLayout"].to<JsonArray>();
  for (auto &q : cfg.homeLayout) h.add(q);
}

// Copies a 4-quarter layout from JSON, keeping only module ids this firmware knows.
bool layoutFromJson(JsonVariantConst arr, char out[4][12]);

// Takes only the fields present, so the phone can send just what changed.
void settingsFromJson(JsonVariantConst doc) {
  if (doc["layout"].is<JsonArrayConst>())
    for (int i = 0; i < 4; i++)
      if (doc["layout"][i].is<const char *>()) strlcpy(cfg.layout[i], doc["layout"][i], sizeof cfg.layout[i]);
  if (doc["refreshMinutes"].is<int>()) cfg.refreshMinutes = constrain(doc["refreshMinutes"].as<int>(), 5, 120);
  if (doc["liveSeconds"].is<int>()) cfg.liveSeconds = constrain(doc["liveSeconds"].as<int>(), 0, 600);
  if (doc["quietFrom"].is<int>()) cfg.quietFrom = constrain(doc["quietFrom"].as<int>(), 0, 23);
  if (doc["quietTo"].is<int>()) cfg.quietTo = constrain(doc["quietTo"].as<int>(), 0, 23);
  if (doc["sleepWhenQuiet"].is<bool>()) cfg.sleepWhenQuiet = doc["sleepWhenQuiet"];
  if (doc["batteryPin"].is<int>()) {
    int pin = doc["batteryPin"];
    if (pin == 0 || pin == 32 || pin == 33 || pin == 34 || pin == 35 || pin == 36 || pin == 39) cfg.batteryPin = pin;  // ADC1 pins (ADC2 doesn't work with Wi-Fi on)
  }
  if (doc["batteryRatio"].is<float>()) cfg.batteryRatio = constrain(doc["batteryRatio"].as<float>(), 1.0f, 6.0f);
  if (doc["batteryLow"].is<int>()) cfg.batteryLow = constrain(doc["batteryLow"].as<int>(), 5, 50);
  if (doc["walk"].is<JsonArrayConst>())
    for (int i = 0; i < 4; i++)
      if (doc["walk"][i].is<int>()) cfg.walk[i] = constrain(doc["walk"][i].as<int>(), 0, 60);
  if (doc["guestSsid"].is<const char *>()) strlcpy(cfg.guestSsid, doc["guestSsid"], sizeof cfg.guestSsid);
  if (doc["guestPass"].is<const char *>()) strlcpy(cfg.guestPass, doc["guestPass"], sizeof cfg.guestPass);
  if (doc["budgetUrl"].is<const char *>()) strlcpy(cfg.budgetUrl, doc["budgetUrl"], sizeof cfg.budgetUrl);
  if (doc["jobs"].is<JsonArrayConst>()) {
    cfg.jobCount = 0;
    for (JsonVariantConst j : doc["jobs"].as<JsonArrayConst>()) {
      if (cfg.jobCount >= MAX_JOBS) break;
      const char *name = j["name"] | "", *date = j["date"] | "";
      if (!*name || strlen(date) != 10) continue;
      strlcpy(cfg.jobs[cfg.jobCount].name, name, sizeof cfg.jobs[0].name);
      strlcpy(cfg.jobs[cfg.jobCount].date, date, sizeof cfg.jobs[0].date);
      cfg.jobCount++;
    }
  }
  if (doc["awayPreset"].is<int>()) cfg.awayPreset = doc["awayPreset"].as<int>();
  if (doc["awayRefreshMinutes"].is<int>()) cfg.awayRefreshMinutes = constrain(doc["awayRefreshMinutes"].as<int>(), 15, 360);
}

// Fields only the board itself changes (saved layouts, away state): read when loading from flash.
void stateFromJson(JsonVariantConst doc) {
  if (doc["presets"].is<JsonArrayConst>()) {
    cfg.presetCount = 0;
    for (JsonVariantConst o : doc["presets"].as<JsonArrayConst>()) {
      if (cfg.presetCount >= MAX_PRESETS) break;
      Preset &p = cfg.presets[cfg.presetCount];
      p.id = o["id"] | 0;
      strlcpy(p.name, o["name"] | "", sizeof p.name);
      if (p.id <= 0 || !p.name[0] || !layoutFromJson(o["layout"], p.layout)) continue;
      cfg.presetCount++;
    }
  }
  cfg.nextPresetId = max(doc["nextPresetId"] | 1, 1);
  for (int i = 0; i < cfg.presetCount; i++) cfg.nextPresetId = max(cfg.nextPresetId, cfg.presets[i].id + 1);
  cfg.away = doc["away"] | false;
  cfg.awaySince = doc["awaySince"] | 0L;
  if (!layoutFromJson(doc["homeLayout"], cfg.homeLayout)) cfg.homeLayout[0][0] = 0;
}

void loadSettings() {
  Preferences p;
  p.begin("rits", true);
  String s = p.getString("cfg", "");
  p.end();
  if (s.isEmpty()) return;
  JsonDocument doc;
  if (!deserializeJson(doc, s)) { settingsFromJson(doc); stateFromJson(doc); }
}

void saveSettings() {
  JsonDocument doc;
  settingsToJson(doc.to<JsonObject>());
  String s;
  serializeJson(doc, s);
  Preferences p;
  p.begin("rits", false);
  p.putString("cfg", s);
  p.end();
}
