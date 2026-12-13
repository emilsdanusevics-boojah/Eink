// Saved layouts, away mode and NFC stickers.
//
// A sticker holds rits://tap/<action> (read by the Rīts app, which passes it to POST /api/tap)
// or http://<board address>/tap/<action> (any phone: opens a small page in the browser).
//   layout/<id>   switch to a saved layout (also ends away mode)
//   door          the sticker at the front door: away when you leave, home when you're back
//   away, home    the same, but always one way
//   livemap       the whole screen becomes the live transport map for 10 minutes, redrawn every
//                 30 seconds (tap again to stop early)
#pragma once

// Copies a 4-quarter layout from JSON. Unknown modules (say, from newer firmware) become "empty".
bool layoutFromJson(JsonVariantConst arr, char out[4][12]) {
  if (!arr.is<JsonArrayConst>() || arr.size() != 4) return false;
  for (int i = 0; i < 4; i++) {
    const char *id = arr[i] | "";
    strlcpy(out[i], strcmp(moduleFor(id).id, id) == 0 ? id : "empty", 12);
  }
  return true;
}

// Switches quarters; only the ones that change are redrawn.
void applyLayout(const char l[4][12]) {
  for (int q = 0; q < 4; q++)
    if (strcmp(cfg.layout[q], l[q]) != 0) {
      strlcpy(cfg.layout[q], l[q], sizeof cfg.layout[q]);
      quarterDirty[q] = true;
    }
}

void setAway(bool on) {
  if (on == cfg.away) return;
  if (on) {
    memcpy(cfg.homeLayout, cfg.layout, sizeof cfg.layout);
    if (Preset *p = findPreset(cfg.awayPreset)) memcpy(cfg.layout, p->layout, sizeof cfg.layout);
    cfg.away = true;
    cfg.awaySince = time(nullptr);
    redrawRequested = true;
  } else {
    if (cfg.homeLayout[0][0]) memcpy(cfg.layout, cfg.homeLayout, sizeof cfg.layout);
    cfg.away = false;
    cfg.awaySince = 0;
    refreshRequested = true;  // the data is up to an hour old: fetch everything
  }
  saveSettings();
}

time_t sleepingUntil = 0;  // set just before the night sleep, for its badge

// One black pill in the middle of the screen, over the dividers; a second one goes below it.
void drawPill(int cy, const String &s) {
  text.setFont(u8g2_font_luBS10_te);
  int w = text.getUTF8Width(s.c_str()) + 24, h = 24;
  canvas.fillRoundRect(400 - w / 2 - 3, cy - h / 2 - 3, w + 6, h + 6, 15, WHITE);
  canvas.fillRoundRect(400 - w / 2, cy - h / 2, w, h, 12, BLACK);
  text.setForegroundColor(GxEPD_WHITE);
  text.setBackgroundColor(GxEPD_BLACK);
  drawText(400 - w / 2 + 12, cy + 5, s);
  text.setForegroundColor(GxEPD_BLACK);
  text.setBackgroundColor(GxEPD_WHITE);
}

// "Prom kopš 21:30" (away since), "Zema baterija: 15%", "Guļ līdz 05:00".
void drawAwayBadge() {
  int n = (cfg.away ? 1 : 0) + (isBatteryLow() ? 1 : 0) + (sleepingUntil ? 1 : 0);
  int cy = 240 - (n - 1) * 16;  // the stack is centred on the horizontal divider
  if (cfg.away) {
    time_t since = cfg.awaySince, t = time(nullptr);
    struct tm a, b;
    localtime_r(&since, &a);
    localtime_r(&t, &b);
    String when = (a.tm_yday == b.tm_yday && a.tm_year == b.tm_year) ? hhmm(since) : String(a.tm_mday) + "." + String(a.tm_mon + 1) + ".";
    drawPill(cy, "Prom kopš " + when);
    cy += 32;
  }
  if (isBatteryLow()) { drawPill(cy, "Zema baterija: " + String(battery.percent) + "% · uzlādē"); cy += 32; }
  if (sleepingUntil) drawPill(cy, "Nakts pauze līdz " + hhmm(sleepingUntil));
}

// ---------- live map ----------
const int LIVE_MAP_SECONDS = 600, LIVE_MAP_EVERY = 30;
time_t liveMapUntil = 0;  // not saved: a restart ends it
time_t liveMapLast = 0;   // 0 = not drawn yet (the first frame is a full refresh)

// The street map doubled to 768x416, with the vehicles and their trails on top.
void drawLiveMap() {
  const int S = 2, mx = 16, my = 52;
  auto xy = [&](float lat, float lon, int &x, int &y) { mapXY(0, 0, lat, lon, x, y); x = mx + x * S; y = my + y * S; };
  canvas.fillScreen(WHITE);
  text.setFont(u8g2_font_luBS18_te);
  drawText(16, 34, "Transports kartē");
  text.setFont(u8g2_font_luRS14_te);
  int left = max(0L, (long)(liveMapUntil - time(nullptr) + 59) / 60);
  drawRight(784, 34, hhmm(now.tm_hour, now.tm_min) + "  ·  tiešraide vēl " + left + " min");
  const int ROW = (MAP_W + 7) / 8;
  for (int r = 0; r < MAP_H; r++)
    for (int c = 0; c < MAP_W; c++)
      if (pgm_read_byte(&MAP_BITS[r * ROW + c / 8]) & (0x80 >> (c % 8))) canvas.fillRect(mx + c * S, my + r * S, S, S, BLACK);
  canvas.drawRect(mx, my, MAP_W * S, MAP_H * S, BLACK);
  text.setFont(u8g2_font_luRS12_te);
  label(mx + 28, my + 256, "Brīvības iela");
  label(mx + 280, my + 72, "Miera iela");
  for (const MapStop &st : MAP_STOPS) {
    int sx, sy;
    xy(st.lat, st.lon, sx, sy);
    canvas.fillCircle(sx, sy, 7, WHITE);
    canvas.drawCircle(sx, sy, 7, BLACK);
    canvas.drawCircle(sx, sy, 6, BLACK);
    canvas.drawCircle(sx, sy, 5, BLACK);
    text.setFont(u8g2_font_luBS12_te);
    label(sx + st.dx * 3 / 2, sy + st.dy * 3 / 2, st.label);
  }
  for (int i = 0; i < vehicleCount; i++)
    for (const Trail &tr : trails) {
      if (!tr.n || strcmp(tr.vehicle, vehicles[i].vehicle) != 0) continue;
      for (int k = 1; k < tr.n; k++) {
        int tx, ty;
        xy(tr.lat[k], tr.lon[k], tx, ty);
        canvas.fillCircle(tx, ty, k == 1 ? 4 : 3, BLACK);
      }
    }
  text.setFont(u8g2_font_luBS14_te);
  for (int i = 0; i < vehicleCount; i++) {
    const Vehicle &v = vehicles[i];
    int vx, vy;
    xy(v.lat, v.lon, vx, vy);
    drawMarker(vx, vy, v.kind, v.bearing);
    label(vx + 10, vy + 16, v.route);
  }
  // legend
  int lx = mx + 10, ly = my + 20;
  canvas.fillRect(mx + 1, my + 1, 300, 28, WHITE);
  canvas.drawLine(mx, my + 29, mx + 301, my + 29, BLACK);
  canvas.drawLine(mx + 301, my, mx + 301, my + 29, BLACK);
  text.setFont(u8g2_font_luRS10_te);
  drawMarker(lx + 4, ly - 5, TRAM, -1);
  drawText(lx + 15, ly, "tramvajs");
  drawMarker(lx + 100, ly - 5, TROL, -1);
  drawText(lx + 111, ly, "trolejbuss");
  drawMarker(lx + 200, ly - 5, BUS, -1);
  drawText(lx + 211, ly, "autobuss");
  if (!source(S_GPS).okAt) { text.setFont(u8g2_font_luRS14_te); label(mx + 250, my + 395, "nav datu par atrašanās vietām"); }
}

String lastTag, lastTagMsg;
unsigned long lastTagAt = 0;

// Does what a sticker says. Returns an HTTP status; msg is shown on the phone.
// sticker = false for buttons on the phone page, which shouldn't be ignored as a double read.
int doTap(String a, String &msg, bool sticker = true) {
  a.trim();
  a.toLowerCase();
  while (a.startsWith("/")) a.remove(0, 1);
  while (a.endsWith("/")) a.remove(a.length() - 1);
  // A phone can read the same sticker twice in one touch: don't let "door" flip back.
  if (sticker && a == lastTag && millis() - lastTagAt < 10000) { msg = lastTagMsg; return 200; }
  if (a == "door" || a == "away" || a == "home") {
    bool on = a == "door" ? !cfg.away : a == "away";
    bool changed = on != cfg.away;
    setAway(on);
    if (on) msg = String(changed ? "Away mode on." : "Already in away mode.") + " The display refreshes every " + cfg.awayRefreshMinutes + " minutes until you're back.";
    else msg = changed ? "Welcome home. The display is fetching fresh data." : "Already home.";
  } else if (a == "livemap") {
    if (liveMapUntil) {
      liveMapUntil = 0;  // the loop sees this and puts the quarters back
      redrawRequested = true;
      msg = "Live map off.";
    } else {
      liveMapUntil = time(nullptr) + LIVE_MAP_SECONDS;
      liveMapLast = 0;
      msg = "Live transport map for 10 minutes, every 30 seconds. Tap again to stop.";
    }
  } else if (a.startsWith("layout/")) {
    Preset *p = findPreset(a.substring(7).toInt());
    if (!p) { msg = "There's no saved layout " + a.substring(7) + " any more. Write this sticker again."; return 404; }
    bool wasAway = cfg.away;
    cfg.away = false;
    cfg.awaySince = 0;
    applyLayout(p->layout);
    saveSettings();
    if (wasAway) refreshRequested = true;
    msg = String("Layout: ") + p->name + (wasAway ? ". Away mode off." : ".");
  } else {
    msg = "This sticker isn't one the display knows (" + a + ").";
    return 400;
  }
  lastTag = a;
  lastTagMsg = msg;
  lastPhoneChange = time(nullptr);
  lastTagAt = millis();
  Serial.printf("Tap %s: %s\n", a.c_str(), msg.c_str());
  return 200;
}
