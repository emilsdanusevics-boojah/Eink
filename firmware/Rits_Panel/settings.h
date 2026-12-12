// Settings chosen on the phone page, kept in the ESP32's flash (NVS) as one JSON text.
#pragma once
#include <Preferences.h>

const int MAX_JOBS = 8;
struct Job { char name[32]; char date[11]; };  // date "YYYY-MM-DD"

struct Settings {
  char layout[4][12] = {"now", "departures", "wear", "map"};  // top left, top right, bottom left, bottom right
  int refreshMinutes = 15;  // full refresh, new data
  int liveSeconds = 60;     // transit quadrants in between (0 = off)
  int quietFrom = 1;        // no automatic refreshes from 01:00 ...
  int quietTo = 5;          // ... until 05:00 (same hour twice = never quiet)
  int walk[4] = {4, 4, 6, 7};  // minutes on foot to each stop group
  char guestSsid[33] = "";
  char guestPass[64] = "";
  char budgetUrl[256] = "";
  Job jobs[MAX_JOBS];
  int jobCount = 0;
} cfg;

void settingsToJson(JsonObject doc) {
  JsonArray l = doc["layout"].to<JsonArray>();
  for (auto &q : cfg.layout) l.add(q);
  doc["refreshMinutes"] = cfg.refreshMinutes;
  doc["liveSeconds"] = cfg.liveSeconds;
  doc["quietFrom"] = cfg.quietFrom;
  doc["quietTo"] = cfg.quietTo;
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
}

// Takes only the fields present, so the phone can send just what changed.
void settingsFromJson(JsonVariantConst doc) {
  if (doc["layout"].is<JsonArrayConst>())
    for (int i = 0; i < 4; i++)
      if (doc["layout"][i].is<const char *>()) strlcpy(cfg.layout[i], doc["layout"][i], sizeof cfg.layout[i]);
  if (doc["refreshMinutes"].is<int>()) cfg.refreshMinutes = constrain(doc["refreshMinutes"].as<int>(), 5, 120);
  if (doc["liveSeconds"].is<int>()) cfg.liveSeconds = constrain(doc["liveSeconds"].as<int>(), 0, 600);
  if (doc["quietFrom"].is<int>()) cfg.quietFrom = constrain(doc["quietFrom"].as<int>(), 0, 23);
  if (doc["quietTo"].is<int>()) cfg.quietTo = constrain(doc["quietTo"].as<int>(), 0, 23);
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
}

void loadSettings() {
  Preferences p;
  p.begin("rits", true);
  String s = p.getString("cfg", "");
  p.end();
  if (s.isEmpty()) return;
  JsonDocument doc;
  if (!deserializeJson(doc, s)) settingsFromJson(doc);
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
