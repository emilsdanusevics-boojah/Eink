// The web server: phone page, its small JSON API, a picture of the screen, and firmware updates.
#pragma once
#include <WebServer.h>
#include <Update.h>
#include "page.h"

WebServer server(80);

// Requests that change something must come from this board's own page (blocks other websites
// from posting to it through your phone's browser).
bool sameOrigin() {
  String origin = server.header("Origin");
  if (origin.isEmpty()) return true;
  return origin == "http://" + server.hostHeader();
}

void sendJson(JsonDocument &doc) {
  String out;
  serializeJson(doc, out);
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "application/json", out);
}

String uptimeText() {
  unsigned long m = millis() / 60000;
  if (m < 60) return String(m) + " min";
  if (m < 2880) return String(m / 60) + " h " + String(m % 60) + " min";
  return String(m / 1440) + " days";
}

void handleState() {
  JsonDocument doc;
  getLocalTime(&now, 0);
  doc["version"] = FW_VERSION;
  doc["time"] = hhmm(now.tm_hour, now.tm_min);
  doc["ip"] = WiFi.localIP().toString();
  doc["rssi"] = WiFi.RSSI();
  doc["heap"] = ESP.getFreeHeap();
  doc["uptime"] = uptimeText();
  doc["renders"] = renderCount;
  doc["lastFull"] = lastFull ? hhmm(lastFull) : "";
  doc["nextFull"] = hhmm(nextFullAt());
  doc["quiet"] = isQuiet();
  if (cfg.batteryPin) {
    JsonObject b = doc["battery"].to<JsonObject>();
    b["ok"] = battery.ok;
    b["volts"] = round(battery.volts * 100) / 100.0;
    if (battery.ok) { b["percent"] = battery.percent; b["low"] = isBatteryLow(); }
  }
  doc["liveMapLeft"] = liveMapUntil ? max(0L, (long)(liveMapUntil - time(nullptr))) : 0;
  settingsToJson(doc["settings"].to<JsonObject>());
  JsonArray groups = doc["groups"].to<JsonArray>();
  for (int g = 0; g < GROUP_COUNT; g++) groups.add(GROUPS[g].title);
  JsonArray mods = doc["modules"].to<JsonArray>();
  for (const Module &m : MODULES) {
    JsonObject o = mods.add<JsonObject>();
    o["id"] = m.id;
    o["group"] = m.group;
    o["name"] = m.name;
    o["desc"] = m.desc;
    if (m.live) o["live"] = true;
    bool setup = (strcmp(m.id, "guestwifi") == 0 && !cfg.guestSsid[0]) || (strcmp(m.id, "budget") == 0 && !cfg.budgetUrl[0] && !budget.ok) ||
                 (strcmp(m.id, "jobs") == 0 && cfg.jobCount == 0);
    if (setup) o["setup"] = true;
  }
  uint16_t used = neededSources();
  JsonArray src = doc["sources"].to<JsonArray>();
  for (auto &s : SOURCES) {
    JsonObject o = src.add<JsonObject>();
    o["name"] = s.name;
    o["used"] = (used & s.id) != 0;
    o["ok"] = s.okAt ? hhmm(s.okAt) : "";
    if (s.error.length() && s.triedAt >= s.okAt) o["error"] = s.error;
  }
  sendJson(doc);
}

// The canvas as a 1-bit BMP, so the phone shows exactly what the panel shows.
void handleScreen() {
  const int W = 800, H = 480, ROW = W / 8;  // 100 bytes, already a multiple of 4
  uint8_t head[62] = {'B', 'M'};
  uint32_t size = sizeof head + ROW * H;
  auto put32 = [&](int at, uint32_t v) { for (int i = 0; i < 4; i++) head[at + i] = v >> (8 * i); };
  put32(2, size);
  put32(10, sizeof head);   // pixel data offset
  put32(14, 40);            // info header size
  put32(18, W);
  put32(22, H);             // positive: rows bottom-up
  head[26] = 1;             // planes
  head[28] = 1;             // bits per pixel
  put32(34, ROW * H);
  put32(46, 2);             // colours in palette
  // palette: 0 = black, 1 = white (the canvas stores white as 1)
  head[58] = head[59] = head[60] = 0xFF;
  server.setContentLength(size);
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "image/bmp", "");
  server.sendContent((const char *)head, sizeof head);
  static uint8_t chunk[ROW * 16];
  const uint8_t *buf = canvas.getBuffer();
  for (int y = H - 1; y >= 0;) {
    int n = 0;
    for (; n < 16 && y >= 0; n++, y--) memcpy(chunk + n * ROW, buf + y * ROW, ROW);
    server.sendContent((const char *)chunk, n * ROW);
  }
}

void handleLayout() {
  if (!sameOrigin()) return server.send(403, "text/plain", "wrong origin");
  JsonDocument doc;
  if (deserializeJson(doc, server.arg("plain"))) return server.send(400, "text/plain", "bad JSON");
  int q = doc["q"] | -1;
  const char *id = doc["id"] | "";
  if (q < 0 || q > 3 || strcmp(moduleFor(id).id, id) != 0) return server.send(400, "text/plain", "unknown quarter or module");
  strlcpy(cfg.layout[q], id, sizeof cfg.layout[q]);
  saveSettings();
  quarterDirty[q] = true;
  lastPhoneChange = time(nullptr);
  server.send(200, "text/plain", "ok");
}

void handleSettings() {
  if (!sameOrigin()) return server.send(403, "text/plain", "wrong origin");
  JsonDocument doc;
  if (deserializeJson(doc, server.arg("plain"))) return server.send(400, "text/plain", "bad JSON");
  doc.remove("layout");  // quarters change through /api/layout, saved layouts through /api/presets
  bool budgetChanged = doc["budgetUrl"].is<const char *>() && strcmp(doc["budgetUrl"], cfg.budgetUrl) != 0;
  settingsFromJson(doc);
  saveSettings();
  lastPhoneChange = time(nullptr);
  if (doc["batteryPin"].is<int>() || doc["batteryRatio"].is<float>()) { battery.ok = false; readBattery(); }
  if (budgetChanged) { source(S_BUDGET).okAt = 0; budget.ok = false; }
  redrawRequested = true;
  server.send(200, "text/plain", "ok");
}

// The Rīts phone app sends this month's budget: {"month":"2026-12","total":800,"spent":488.5}
void saveBudget() {
  Preferences p;
  p.begin("rits", false);
  p.putString("budget", String(budget.month) + "," + String(budget.total, 2) + "," + String(budget.spent, 2));
  p.end();
}
void loadBudget() {
  Preferences p;
  p.begin("rits", true);
  String s = p.getString("budget", "");
  p.end();
  int a = s.indexOf(','), b = s.lastIndexOf(',');
  if (a != 7 || b <= a) return;
  strlcpy(budget.month, s.c_str(), sizeof budget.month);
  budget.total = s.substring(a + 1, b).toFloat();
  budget.spent = s.substring(b + 1).toFloat();
  budget.ok = budget.pushed = true;
}

void handleBudget() {
  if (!sameOrigin()) return server.send(403, "text/plain", "wrong origin");
  JsonDocument doc;
  if (deserializeJson(doc, server.arg("plain"))) return server.send(400, "text/plain", "bad JSON");
  const char *month = doc["month"] | "";
  if (strlen(month) != 7 || !doc["total"].is<float>() || !doc["spent"].is<float>()) return server.send(400, "text/plain", "need month, total, spent");
  bool changed = !budget.ok || strcmp(budget.month, month) != 0 || fabs(budget.total - doc["total"].as<float>()) > 0.5 || fabs(budget.spent - doc["spent"].as<float>()) > 0.5;
  strlcpy(budget.month, month, sizeof budget.month);
  budget.total = doc["total"];
  budget.spent = doc["spent"];
  budget.ok = budget.pushed = true;
  source(S_BUDGET).okAt = time(nullptr);
  source(S_BUDGET).error = "";
  if (changed) {
    saveBudget();
    for (int q = 0; q < 4; q++)
      if (strcmp(cfg.layout[q], "budget") == 0) quarterDirty[q] = true;
  }
  server.send(200, "text/plain", "ok");
}

// Saved layouts: {"op":"save","name":"Morning"} saves the current quarters ("id" overwrites one),
// {"op":"delete","id":3}, {"op":"apply","id":3}.
void handlePresets() {
  if (!sameOrigin()) return server.send(403, "text/plain", "wrong origin");
  JsonDocument doc;
  if (deserializeJson(doc, server.arg("plain"))) return server.send(400, "text/plain", "bad JSON");
  String op = doc["op"] | "";
  int id = doc["id"] | 0;
  JsonDocument out;
  if (op == "save") {
    String name = doc["name"] | "";
    name.trim();
    if (name.isEmpty()) return server.send(400, "text/plain", "needs a name");
    Preset *p = id ? findPreset(id) : nullptr;
    if (!p) {
      if (cfg.presetCount >= MAX_PRESETS) return server.send(400, "text/plain", "up to 8 saved layouts: delete one first");
      p = &cfg.presets[cfg.presetCount++];
      p->id = cfg.nextPresetId++;
    }
    strlcpy(p->name, name.c_str(), sizeof p->name);
    memcpy(p->layout, cfg.layout, sizeof p->layout);
    out["id"] = p->id;
  } else if (op == "delete") {
    int i = 0;
    while (i < cfg.presetCount && cfg.presets[i].id != id) i++;
    if (i == cfg.presetCount) return server.send(404, "text/plain", "no such layout");
    for (; i < cfg.presetCount - 1; i++) cfg.presets[i] = cfg.presets[i + 1];
    cfg.presetCount--;
    if (cfg.awayPreset == id) cfg.awayPreset = 0;
  } else if (op == "apply") {
    String msg;
    int code = doTap("layout/" + String(id), msg, false);
    out["message"] = msg;
    if (code != 200) return server.send(code, "text/plain", msg);
    return sendJson(out);
  } else {
    return server.send(400, "text/plain", "op must be save, delete or apply");
  }
  saveSettings();
  out["ok"] = true;
  sendJson(out);
}

// From the Rīts app after it reads a sticker: {"tag":"door"}. The phone page adds "from":"page".
void handleTap() {
  if (!sameOrigin()) return server.send(403, "text/plain", "wrong origin");
  JsonDocument doc;
  if (deserializeJson(doc, server.arg("plain"))) return server.send(400, "text/plain", "bad JSON");
  String msg;
  int code = doTap(doc["tag"] | "", msg, strcmp(doc["from"] | "", "page") != 0);
  JsonDocument out;
  out["ok"] = code == 200;
  out["message"] = msg;
  out["away"] = cfg.away;
  String body;
  serializeJson(out, body);
  server.sendHeader("Cache-Control", "no-store");
  server.send(code, "application/json", body);
}

// A sticker opened in a phone's browser: http://<board>/tap/door
void handleTapPage() {
  String msg;
  int code = doTap(server.uri().substring(5), msg);
  String esc = msg;
  esc.replace("&", "&amp;");
  esc.replace("<", "&lt;");
  String html = F("<!doctype html><html><head><meta charset=utf-8><meta name=viewport content='width=device-width,initial-scale=1'>"
                  "<title>Rīts</title><style>body{margin:0;min-height:100vh;display:grid;place-items:center;background:#f4f1ea;color:#1d1b18;"
                  "font:18px/1.5 system-ui,sans-serif;text-align:center;padding:24px;box-sizing:border-box}"
                  "@media(prefers-color-scheme:dark){body{background:#161513;color:#efebe3}}b{display:block;font-size:44px}a{color:inherit}</style></head><body><div>");
  html += code == 200 ? "<b>&#10003;</b>" : "<b>?</b>";
  html += "<p>" + esc + "</p><p><a href='/'>Open the display page</a></p></div></body></html>";
  server.sendHeader("Cache-Control", "no-store");
  server.send(code, "text/html; charset=utf-8", html);
}

void handleRefresh() {
  if (!sameOrigin()) return server.send(403, "text/plain", "wrong origin");
  refreshRequested = true;
  server.send(200, "text/plain", "ok");
}

String updateError;
bool updateAllowed;

void handleUpdateDone() {
  if (!updateAllowed) return server.send(403, "text/plain", "wrong origin");
  if (Update.hasError() || updateError.length()) return server.send(500, "text/plain", updateError.length() ? updateError : String("write failed"));
  server.client().setNoDelay(true);
  server.send(200, "text/plain", "ok, restarting");
  delay(300);
  ESP.restart();
}

void handleUpdateChunk() {
  HTTPUpload &up = server.upload();
  if (up.status == UPLOAD_FILE_START) {
    updateError = "";
    updateAllowed = sameOrigin();
    if (!updateAllowed) return;
    Serial.printf("Update: %s\n", up.filename.c_str());
    if (!Update.begin(UPDATE_SIZE_UNKNOWN, U_FLASH)) updateError = Update.errorString();
  } else if (!updateAllowed || updateError.length()) {
    if (up.status == UPLOAD_FILE_ABORTED) Update.abort();
  } else if (up.status == UPLOAD_FILE_WRITE) {
    if (Update.write(up.buf, up.currentSize) != up.currentSize) updateError = Update.errorString();
  } else if (up.status == UPLOAD_FILE_END) {
    if (!Update.end(true)) updateError = Update.errorString();
    else Serial.printf("Update OK: %u bytes\n", (unsigned)up.totalSize);
  } else if (up.status == UPLOAD_FILE_ABORTED) {
    Update.abort();
    updateError = "upload aborted";
  }
}

void startWebServer() {
  const char *headers[] = {"Origin"};
  server.collectHeaders(headers, 1);
  server.on("/", HTTP_GET, [] { server.send_P(200, "text/html; charset=utf-8", PAGE_HTML); });
  server.on("/api/state", HTTP_GET, handleState);
  server.on("/screen.bmp", HTTP_GET, handleScreen);
  server.on("/api/layout", HTTP_POST, handleLayout);
  server.on("/api/settings", HTTP_POST, handleSettings);
  server.on("/api/refresh", HTTP_POST, handleRefresh);
  server.on("/api/budget", HTTP_POST, handleBudget);
  server.on("/api/presets", HTTP_POST, handlePresets);
  server.on("/api/tap", HTTP_POST, handleTap);
  server.on("/update", HTTP_POST, handleUpdateDone, handleUpdateChunk);
  server.onNotFound([] {
    if (server.method() == HTTP_GET && server.uri().startsWith("/tap/")) return handleTapPage();
    server.send(404, "text/plain", "not found");
  });
  server.begin();
}
