// Fetching and parsing the data the modules show. Each source remembers when it last worked.
#pragma once
#include "geo.h"

struct tm now;
int secondsToday() { return now.tm_hour * 3600 + now.tm_min * 60 + now.tm_sec; }
String two(int n) { return (n < 10 ? "0" : "") + String(n); }
String hhmm(int h, int m) { return two(h) + ":" + two(m); }
String hhmm(time_t t) { struct tm x; localtime_r(&t, &x); return hhmm(x.tm_hour, x.tm_min); }
String isoDate(const struct tm &t) { return String(t.tm_year + 1900) + "-" + two(t.tm_mon + 1) + "-" + two(t.tm_mday); }

// Days since 1970-01-01 for a calendar date (proleptic Gregorian).
long daysFromCivil(int y, int m, int d) {
  y -= m <= 2;
  long era = (y >= 0 ? y : y - 399) / 400;
  long yoe = y - era * 400;
  long doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  long doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  return era * 146097 + doe - 719468;
}

// "2026-12-13T05:00:00+00:00" (or "...Z", or no zone = UTC) -> time_t
time_t isoToTime(const char *s) {
  int Y, M, D, h = 0, m = 0, sec = 0;
  if (sscanf(s, "%d-%d-%dT%d:%d:%d", &Y, &M, &D, &h, &m, &sec) < 3) return 0;
  long t = daysFromCivil(Y, M, D) * 86400L + h * 3600L + m * 60L + sec;
  const char *z = strlen(s) > 19 ? s + 19 : "";
  if (*z == '+' || *z == '-') {
    int zh = 0, zm = 0;
    sscanf(z + 1, "%d:%d", &zh, &zm);
    t -= (*z == '+' ? 1 : -1) * (zh * 3600L + zm * 60L);
  }
  return (time_t)t;
}

// Whole days from today to a "YYYY-MM-DD" date (negative = in the past).
int daysUntil(const char *date) {
  int Y, M, D;
  if (sscanf(date, "%d-%d-%d", &Y, &M, &D) != 3) return 9999;
  return daysFromCivil(Y, M, D) - daysFromCivil(now.tm_year + 1900, now.tm_mon + 1, now.tm_mday);
}

// ---------- the sources ----------

enum Source : uint16_t {
  S_WEATHER = 1, S_AIR = 2, S_WARN = 4, S_DEPS = 8, S_GPS = 16,
  S_PRICE = 32, S_PLANES = 64, S_RAINMAP = 128, S_BUDGET = 256,
};
struct SourceState { Source id; const char *name; int maxAgeMin; time_t okAt, triedAt; String error; };
SourceState SOURCES[] = {
  {S_WEATHER, "Weather (Open-Meteo)", 15, 0, 0, ""},
  {S_AIR, "Air and pollen (Open-Meteo)", 30, 0, 0, ""},
  {S_WARN, "Warnings (Meteoalarm / LVGMC)", 15, 0, 0, ""},
  {S_DEPS, "Departures (saraksti.lv)", 0, 0, 0, ""},
  {S_GPS, "Vehicle positions (Rigas Satiksme)", 0, 0, 0, ""},
  {S_PRICE, "Electricity price (Elering, Nord Pool LV)", 60, 0, 0, ""},
  {S_PLANES, "Planes (OpenSky Network)", 15, 0, 0, ""},
  {S_RAINMAP, "Rain map (Open-Meteo)", 30, 0, 0, ""},
  {S_BUDGET, "Budget (Rits app or Google Sheet)", 60, 0, 0, ""},
};
const int SOURCE_COUNT = sizeof(SOURCES) / sizeof(SOURCES[0]);
SourceState &source(Source id) {
  for (auto &s : SOURCES)
    if (s.id == id) return s;
  return SOURCES[0];
}

// GET a reply into a String (handles chunked replies). Fills err on failure.
bool fetchText(const String &url, String &body, String &err, bool saraksti = false) {
  WiFiClientSecure client;
  client.setInsecure();  // public data; skip certificate pinning
  HTTPClient http;
  http.setTimeout(12000);
  http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);  // Google Sheets redirects
  if (!http.begin(client, url)) { err = "bad URL"; return false; }
  if (saraksti) http.addHeader("Origin-Custom", "saraksti.lv");  // the departures feed rejects requests without it
  int status = http.GET();
  if (status != 200) {
    err = status < 0 ? String("no connection (") + status + ")" : String("HTTP ") + status;
    Serial.printf("%s from %s\n", err.c_str(), url.c_str());
    http.end();
    return false;
  }
  body = http.getString();
  http.end();
  return true;
}

// ---------- weather: Open-Meteo forecast with yesterday, the next 2 hours in 15-minute steps ----------

struct Weather {
  bool ok = false;
  float temp, feels, wind, gust;
  int code;
  bool isDay;
  float dMax[3], dMin[3], uv[3];  // yesterday, today, tomorrow
  char rise[3][6], set[3][6];     // "HH:MM"
  // hourly, index 0 = yesterday 00:00, 24 = today 00:00, 48 = tomorrow 00:00
  float hTemp[72], hFeels[72], hRain[72], hWind[72];
  uint8_t hProb[72], hCode[72];
  float q15[8];  // mm in each of the next eight 15-minute slots
  uint8_t q15code[8];
  char q15start[6];
} w;

bool isSnow(int code) { return (code >= 71 && code <= 77) || code == 85 || code == 86; }
bool isFreezingRain(int code) { return code == 56 || code == 57 || code == 66 || code == 67; }

bool fetchWeather(String &err) {
  String url = "https://api.open-meteo.com/v1/forecast?latitude=" + String(LAT, 3) + "&longitude=" + String(LON, 3) +
               "&current=temperature_2m,apparent_temperature,weather_code,wind_speed_10m,wind_gusts_10m,is_day"
               "&hourly=temperature_2m,apparent_temperature,precipitation,precipitation_probability,weather_code,wind_speed_10m"
               "&daily=temperature_2m_max,temperature_2m_min,sunrise,sunset,uv_index_max"
               "&minutely_15=precipitation,weather_code&forecast_minutely_15=8&past_minutely_15=0"
               "&past_days=1&forecast_days=2&timezone=Europe%2FRiga&wind_speed_unit=ms";
  String body;
  if (!fetchText(url, body, err)) return false;
  JsonDocument doc;
  if (DeserializationError e = deserializeJson(doc, body)) { err = String("JSON ") + e.c_str(); return false; }
  if (!doc["hourly"]["time"].is<JsonArray>() || doc["hourly"]["time"].size() < 72) { err = "unexpected reply"; return false; }
  JsonObject c = doc["current"];
  w.temp = c["temperature_2m"];
  w.feels = c["apparent_temperature"];
  w.wind = c["wind_speed_10m"];
  w.gust = c["wind_gusts_10m"];
  w.code = c["weather_code"];
  w.isDay = c["is_day"] | 1;
  JsonObject d = doc["daily"];
  for (int i = 0; i < 3; i++) {
    w.dMax[i] = d["temperature_2m_max"][i] | 0.0f;
    w.dMin[i] = d["temperature_2m_min"][i] | 0.0f;
    w.uv[i] = d["uv_index_max"][i] | 0.0f;
    strlcpy(w.rise[i], (d["sunrise"][i] | "0000-00-00T00:00") + 11, 6);
    strlcpy(w.set[i], (d["sunset"][i] | "0000-00-00T00:00") + 11, 6);
  }
  JsonObject h = doc["hourly"];
  for (int i = 0; i < 72; i++) {
    w.hTemp[i] = h["temperature_2m"][i] | 0.0f;
    w.hFeels[i] = h["apparent_temperature"][i] | 0.0f;
    w.hRain[i] = h["precipitation"][i] | 0.0f;
    w.hWind[i] = h["wind_speed_10m"][i] | 0.0f;
    w.hProb[i] = h["precipitation_probability"][i] | 0;
    w.hCode[i] = h["weather_code"][i] | 0;
  }
  JsonObject q = doc["minutely_15"];
  for (int i = 0; i < 8; i++) {
    w.q15[i] = q["precipitation"][i] | 0.0f;
    w.q15code[i] = q["weather_code"][i] | 0;
  }
  strlcpy(w.q15start, (q["time"][0] | "0000-00-00T00:00") + 11, 6);
  w.ok = true;
  return true;
}

// ---------- air quality and pollen ----------

const char *POLLEN_KEYS[5] = {"alder_pollen", "birch_pollen", "grass_pollen", "mugwort_pollen", "ragweed_pollen"};
struct Air {
  bool ok = false;
  int aqi;
  float pm25, pm10;
  float pollenNow[5], pollenMax[5];  // grains/m3: now, and today's peak
  int hourAqi[24];                   // today, by hour (-1 = no value)
} air;

bool fetchAir(String &err) {
  String url = "https://air-quality-api.open-meteo.com/v1/air-quality?latitude=" + String(LAT, 3) + "&longitude=" + String(LON, 3) +
               "&current=european_aqi,pm2_5,pm10";
  String hourly = "&hourly=european_aqi";
  for (const char *k : POLLEN_KEYS) { url += String(",") + k; hourly += String(",") + k; }
  url += hourly + "&forecast_days=1&timezone=Europe%2FRiga";
  String body;
  if (!fetchText(url, body, err)) return false;
  JsonDocument doc;
  if (DeserializationError e = deserializeJson(doc, body)) { err = String("JSON ") + e.c_str(); return false; }
  JsonObject c = doc["current"];
  air.aqi = c["european_aqi"] | -1;
  air.pm25 = c["pm2_5"] | -1.0f;
  air.pm10 = c["pm10"] | -1.0f;
  for (int k = 0; k < 5; k++) {
    air.pollenNow[k] = c[POLLEN_KEYS[k]] | 0.0f;
    air.pollenMax[k] = 0;
    for (int i = 0; i < 24; i++) air.pollenMax[k] = max(air.pollenMax[k], doc["hourly"][POLLEN_KEYS[k]][i] | 0.0f);
  }
  for (int i = 0; i < 24; i++) air.hourAqi[i] = doc["hourly"]["european_aqi"][i] | -1;
  air.ok = true;
  return true;
}

// ---------- weather warnings for Riga (Meteoalarm's copy of LVĢMC's warnings) ----------

struct Warning { char level; char type[24]; time_t onset, expires; };  // level 'y', 'o', 'r'
const int MAX_WARNINGS = 4;
Warning warnings[MAX_WARNINGS];
int warningCount = 0;

const char *warningType(String e) {
  e.toLowerCase();
  if (e.indexOf("thunder") >= 0) return "Pērkona negaiss";
  if (e.indexOf("wind") >= 0) return "Stiprs vējš";
  if (e.indexOf("snow") >= 0 || e.indexOf("ice") >= 0) return "Sniegs vai apledojums";
  if (e.indexOf("fog") >= 0) return "Migla";
  if (e.indexOf("high") >= 0 && e.indexOf("temp") >= 0) return "Karstums";
  if (e.indexOf("low") >= 0 && e.indexOf("temp") >= 0) return "Stiprs sals";
  if (e.indexOf("coastal") >= 0) return "Vētra piekrastē";
  if (e.indexOf("fire") >= 0) return "Ugunsbīstamība";
  if (e.indexOf("flood") >= 0) return "Plūdi";
  if (e.indexOf("rain") >= 0) return "Stiprs lietus";
  return "Brīdinājums";
}

// The feed is ~400 KB of XML for all of Latvia, one tag per line, so it is read line by line.
bool fetchWarnings(String &err) {
  WiFiClientSecure client;
  client.setInsecure();
  HTTPClient http;
  http.setTimeout(12000);
  http.useHTTP10(true);  // no chunked transfer, so the stream is the file itself
  if (!http.begin(client, "https://feeds.meteoalarm.org/feeds/meteoalarm-legacy-atom-latvia")) { err = "bad URL"; return false; }
  int status = http.GET();
  if (status != 200) {
    err = status < 0 ? String("no connection (") + status + ")" : String("HTTP ") + status;
    http.end();
    return false;
  }
  WiFiClient *stream = http.getStreamPtr();
  Warning found[MAX_WARNINGS];
  int n = 0;
  String area, event, severity, line;
  time_t onset = 0, expires = 0, t = time(nullptr);
  int entries = 0;
  auto tagValue = [&](const char *tag, String &out) {
    int a = line.indexOf(tag);
    if (a < 0) return false;
    a += strlen(tag);
    int b = line.indexOf('<', a);
    out = line.substring(a, b < 0 ? line.length() : b);
    return true;
  };
  unsigned long deadline = millis() + 30000;
  while ((stream->connected() || stream->available()) && millis() < deadline) {
    int ch = stream->read();
    if (ch < 0) { delay(2); continue; }
    if (ch != '\n') { if (line.length() < 300) line += (char)ch; continue; }
    String v;
    if (line.indexOf("<entry>") >= 0) { area = event = ""; onset = expires = 0; }
    else if (tagValue("<cap:areaDesc>", v)) area = v;
    else if (tagValue("<cap:event>", v)) event = v;
    else if (tagValue("<cap:onset>", v)) onset = isoToTime(v.c_str());
    else if (tagValue("<cap:expires>", v)) expires = isoToTime(v.c_str());
    else if (line.indexOf("</entry>") >= 0) {
      entries++;
      String e = event;
      e.toLowerCase();
      if (area == "Riga" && expires > t && n < MAX_WARNINGS && e.indexOf("green") < 0) {
        Warning x;
        x.level = e.indexOf("red") >= 0 ? 'r' : e.indexOf("orange") >= 0 ? 'o' : 'y';
        strlcpy(x.type, warningType(event), sizeof x.type);
        x.onset = onset;
        x.expires = expires;
        bool dup = false;
        for (int i = 0; i < n; i++)
          if (strcmp(found[i].type, x.type) == 0 && found[i].level == x.level && found[i].expires == x.expires) dup = true;
        if (!dup) found[n++] = x;
      }
    }
    line = "";
  }
  http.end();
  if (entries == 0) { err = "empty feed"; return false; }
  memcpy(warnings, found, sizeof(Warning) * n);
  warningCount = n;
  return true;
}

// ---------- departures and vehicles (Rīgas Satiksme) ----------

enum Kind : char { BUS = 'b', TROL = 't', TRAM = 'r' };
struct Departure { char kind; char route[5]; char vehicle[10]; int secs; int group; };
const int MAX_DEPARTURES = 48;
Departure deps[MAX_DEPARTURES];
int depCount = 0;

// Reply lines:  stop,0269  then  trol,17,a-b,49267,31836,Centrālā stacija
// (kind, route, direction, seconds after midnight, vehicle, destination)
bool fetchDepartures(String &err) {
  String ids;
  for (int g = 0; g < GROUP_COUNT; g++)
    for (const char *s : GROUPS[g].stops)
      if (*s) ids += (ids.isEmpty() ? "" : ",") + String(s);
  String url = "https://saraksti.lv/gpsdata.ashx?stopid=" + ids + "&time=" + String((unsigned long long)time(nullptr) * 1000ULL);
  String body;
  if (!fetchText(url, body, err, true)) return false;
  depCount = 0;
  int group = -1, start = 0;
  while (start < (int)body.length()) {
    int end = body.indexOf('\n', start);
    if (end < 0) end = body.length();
    String line = body.substring(start, end);
    line.trim();
    start = end + 1;
    if (line.isEmpty()) continue;
    String col[6];
    int c = 0, from = 0;
    while (c < 5) {
      int comma = line.indexOf(',', from);
      if (comma < 0) break;
      col[c++] = line.substring(from, comma);
      from = comma + 1;
    }
    col[c++] = line.substring(from);
    if (col[0] == "stop") {
      group = -1;
      for (int g = 0; g < GROUP_COUNT; g++)
        for (const char *s : GROUPS[g].stops)
          if (*s && col[1] == s) group = g;
      continue;
    }
    if (group < 0 || c < 6 || depCount >= MAX_DEPARTURES) continue;
    Departure &d = deps[depCount++];
    d.kind = col[0] == "tram" ? TRAM : col[0] == "trol" ? TROL : BUS;
    strlcpy(d.route, col[1].c_str(), sizeof d.route);
    d.secs = col[3].toInt() % 86400;
    String vehicle = col[4];
    if (vehicle.endsWith("Z")) vehicle.remove(vehicle.length() - 1);  // "Z" marks a low-floor tram
    strlcpy(d.vehicle, vehicle.c_str(), sizeof d.vehicle);
    d.group = group;
  }
  return true;
}

// Seconds until a departure (negative if it has left).
int secondsUntil(const Departure &d) {
  int diff = d.secs - secondsToday();
  if (diff < -43200) diff += 86400;
  if (diff > 43200) diff -= 86400;
  return diff;
}

// A group's departures that have not left, soonest first. Returns how many.
int groupDepartures(int g, int idx[], int max) {
  int n = 0;
  for (int i = 0; i < depCount && n < max; i++)
    if (deps[i].group == g && secondsUntil(deps[i]) >= 0) idx[n++] = i;
  for (int a = 1; a < n; a++)
    for (int b = a; b > 0 && secondsUntil(deps[idx[b]]) < secondsUntil(deps[idx[b - 1]]); b--) { int t = idx[b]; idx[b] = idx[b - 1]; idx[b - 1] = t; }
  return n;
}

struct Vehicle { char kind; char route[5]; char vehicle[10]; float lat, lon; int bearing; };
const int MAX_VEHICLES = 24;
Vehicle vehicles[MAX_VEHICLES];
int vehicleCount = 0;
struct Trail { char vehicle[10]; float lat[3], lon[3]; int n; time_t seen; };
Trail trails[MAX_VEHICLES];

bool onMap(float lat, float lon) { return lat > MAP_LAT0 && lat < MAP_LAT1 && lon > MAP_LON0 && lon < MAP_LON1; }

// Vehicle positions for the whole city (~60 KB), read as a stream; only those inside the map are kept:
// first the ones whose vehicle id is one of the coming departures, otherwise by route number.
//   kind(1 trolleybus, 2 bus, 3 tram), route, lon*1e6, lat*1e6, speed, bearing, ..., vehicle id, ...
bool fetchVehicles(String &err) {
  WiFiClientSecure client;
  client.setInsecure();
  HTTPClient http;
  http.setTimeout(10000);
  http.useHTTP10(true);
  if (!http.begin(client, "https://saraksti.rigassatiksme.lv/gps.txt")) { err = "bad URL"; return false; }
  http.addHeader("Origin-Custom", "saraksti.lv");
  int status = http.GET();
  if (status != 200) {
    err = status < 0 ? String("no connection (") + status + ")" : String("HTTP ") + status;
    http.end();
    return false;
  }
  WiFiClient *stream = http.getStreamPtr();
  static Vehicle byId[MAX_VEHICLES], byRoute[MAX_VEHICLES];
  int nId = 0, nRoute = 0, lines = 0;
  char line[200];
  int len = 0;
  unsigned long deadline = millis() + 15000;
  auto handle = [&](char *s) {
    lines++;
    char *f[10];
    int n = 0;
    f[n++] = s;
    for (char *p = s; *p && n < 10; p++)
      if (*p == ',') { *p = 0; f[n++] = p + 1; }
    if (n < 6) return;
    float lon = atol(f[2]) / 1e6, lat = atol(f[3]) / 1e6;
    if (!onMap(lat, lon)) return;
    Vehicle v;
    v.lat = lat;
    v.lon = lon;
    v.bearing = atoi(f[5]);
    for (int i = 0; i < depCount; i++) {
      const Departure &d = deps[i];
      if ((n > 6 && strcmp(f[6], d.vehicle) == 0) || (n > 7 && strcmp(f[7], d.vehicle) == 0)) {
        if (nId < MAX_VEHICLES) {
          v.kind = d.kind;
          strlcpy(v.route, d.route, sizeof v.route);
          strlcpy(v.vehicle, d.vehicle, sizeof v.vehicle);
          byId[nId++] = v;
        }
        return;
      }
    }
    char kind = f[0][0] == '3' ? TRAM : f[0][0] == '1' ? TROL : BUS;
    for (int i = 0; i < depCount; i++) {
      if (deps[i].kind == kind && strcmp(deps[i].route, f[1]) == 0 && nRoute < MAX_VEHICLES) {
        v.kind = kind;
        strlcpy(v.route, f[1], sizeof v.route);
        strlcpy(v.vehicle, n > 7 ? f[7] : f[1], sizeof v.vehicle);
        byRoute[nRoute++] = v;
        return;
      }
    }
  };
  while ((stream->connected() || stream->available()) && millis() < deadline) {
    int c = stream->read();
    if (c < 0) { delay(2); continue; }
    if (c == '\n' || c == '\r') {
      if (len) { line[len] = 0; handle(line); len = 0; }
    } else if (len < (int)sizeof line - 1) {
      line[len++] = (char)c;
    }
  }
  if (len) { line[len] = 0; handle(line); }
  http.end();
  if (nId > 0) { memcpy(vehicles, byId, sizeof(Vehicle) * nId); vehicleCount = nId; }
  else { memcpy(vehicles, byRoute, sizeof(Vehicle) * nRoute); vehicleCount = nRoute; }
  if (lines == 0) { err = "empty reply"; return false; }

  // remember the last few positions of each vehicle, to draw where it came from
  time_t t = time(nullptr);
  for (int i = 0; i < vehicleCount; i++) {
    Vehicle &v = vehicles[i];
    Trail *tr = nullptr;
    for (Trail &x : trails)
      if (x.n && strcmp(x.vehicle, v.vehicle) == 0) tr = &x;
    if (!tr) {
      tr = &trails[0];
      for (Trail &x : trails)
        if (x.seen < tr->seen) tr = &x;
      strlcpy(tr->vehicle, v.vehicle, sizeof tr->vehicle);
      tr->n = 0;
    }
    if (tr->n == 0 || fabs(tr->lat[0] - v.lat) > 1e-5 || fabs(tr->lon[0] - v.lon) > 1e-5) {
      for (int k = 2; k > 0; k--) { tr->lat[k] = tr->lat[k - 1]; tr->lon[k] = tr->lon[k - 1]; }
      tr->lat[0] = v.lat;
      tr->lon[0] = v.lon;
      if (tr->n < 3) tr->n++;
    }
    tr->seen = t;
  }
  return true;
}

// ---------- electricity: Nord Pool day-ahead price for Latvia, via Elering's public API ----------

struct Prices { bool ok = false; time_t start; float hour[48]; int hours; } price;  // EUR/MWh, from today 00:00

bool fetchPrices(String &err) {
  struct tm midnight = now;
  midnight.tm_hour = midnight.tm_min = midnight.tm_sec = 0;
  midnight.tm_isdst = -1;
  time_t start = mktime(&midnight), end = start + 48 * 3600;
  auto iso = [](time_t t) {
    struct tm u;
    gmtime_r(&t, &u);
    char b[40];
    snprintf(b, sizeof b, "%04d-%02d-%02dT%02d%%3A%02d%%3A00.000Z", u.tm_year + 1900, u.tm_mon + 1, u.tm_mday, u.tm_hour, u.tm_min);
    return String(b);
  };
  String body;
  if (!fetchText("https://dashboard.elering.ee/api/nps/price?start=" + iso(start) + "&end=" + iso(end - 1), body, err)) return false;
  JsonDocument filter;
  filter["data"]["lv"] = true;
  JsonDocument doc;
  if (DeserializationError e = deserializeJson(doc, body, DeserializationOption::Filter(filter))) { err = String("JSON ") + e.c_str(); return false; }
  float sum[48] = {0};
  int cnt[48] = {0};
  for (JsonObject p : doc["data"]["lv"].as<JsonArray>()) {
    long i = ((long)(p["timestamp"] | 0L) - (long)start) / 3600;
    if (i < 0 || i >= 48) continue;
    sum[i] += p["price"] | 0.0f;
    cnt[i]++;
  }
  price.hours = 0;
  for (int i = 0; i < 48; i++)
    if (cnt[i]) price.hours = i + 1;
  if (price.hours < 1) { err = "no prices"; return false; }
  for (int i = 0; i < price.hours; i++)  // an hour missing: use the one before (or after)
    price.hour[i] = cnt[i] ? sum[i] / cnt[i] : i > 0 ? price.hour[i - 1] : NAN;
  for (int i = price.hours - 1; i >= 0; i--)
    if (isnan(price.hour[i])) price.hour[i] = price.hour[i + 1];
  price.start = start;
  price.ok = true;
  return true;
}

// ---------- planes over Riga (OpenSky Network, anonymous: 400 requests a day) ----------

struct Plane { char call[9]; char country[16]; float lat, lon, alt, vrate; int track; float km; };
const int MAX_PLANES = 12;
Plane planes[MAX_PLANES];
int planeCount = 0;
const float PLANE_KM = 50;  // radius shown

float kmFromHome(float lat, float lon, float &dx, float &dy) {
  dx = (lon - LON) * 111.32 * cos(LAT * PI / 180);
  dy = (lat - LAT) * 110.57;
  return sqrt(dx * dx + dy * dy);
}

bool fetchPlanes(String &err) {
  String url = "https://opensky-network.org/api/states/all?lamin=" + String(LAT - 0.46, 2) + "&lomin=" + String(LON - 0.84, 2) +
               "&lamax=" + String(LAT + 0.46, 2) + "&lomax=" + String(LON + 0.84, 2);
  String body;
  if (!fetchText(url, body, err)) return false;
  JsonDocument doc;
  if (DeserializationError e = deserializeJson(doc, body)) { err = String("JSON ") + e.c_str(); return false; }
  planeCount = 0;
  for (JsonArray s : doc["states"].as<JsonArray>()) {
    if (s[8] | false) continue;  // on the ground
    if (s[5].isNull() || s[6].isNull()) continue;
    Plane p;
    String call = s[1] | "";
    call.trim();
    strlcpy(p.call, call.isEmpty() ? (s[0] | "?") : call.c_str(), sizeof p.call);
    strlcpy(p.country, s[2] | "", sizeof p.country);
    p.lon = s[5];
    p.lat = s[6];
    p.alt = s[7] | (s[13] | 0.0f);
    p.vrate = s[11] | 0.0f;
    p.track = s[10] | 0;
    float dx, dy;
    p.km = kmFromHome(p.lat, p.lon, dx, dy);
    if (p.km > PLANE_KM) continue;
    // keep the nearest
    if (planeCount < MAX_PLANES) planes[planeCount++] = p;
    else {
      int far = 0;
      for (int i = 1; i < planeCount; i++)
        if (planes[i].km > planes[far].km) far = i;
      if (p.km < planes[far].km) planes[far] = p;
    }
  }
  for (int a = 1; a < planeCount; a++)
    for (int b = a; b > 0 && planes[b].km < planes[b - 1].km; b--) { Plane t = planes[b]; planes[b] = planes[b - 1]; planes[b - 1] = t; }
  return true;
}

// ---------- rain over Latvia: current precipitation at points across the country ----------

float rainAt[RAIN_GRID_N];  // mm in the last 15 minutes
bool snowAt[RAIN_GRID_N];
bool rainMapOk = false;

bool fetchRainMap(String &err) {
  String lats, lons;
  for (int i = 0; i < RAIN_GRID_N; i++) {
    lats += (i ? "," : "") + String(RAIN_GRID[i][0], 2);
    lons += (i ? "," : "") + String(RAIN_GRID[i][1], 2);
  }
  String body;
  if (!fetchText("https://api.open-meteo.com/v1/forecast?latitude=" + lats + "&longitude=" + lons +
                     "&current=precipitation,weather_code&timezone=Europe%2FRiga", body, err))
    return false;
  JsonDocument filter;
  filter[0]["current"]["precipitation"] = true;
  filter[0]["current"]["weather_code"] = true;
  JsonDocument doc;
  if (DeserializationError e = deserializeJson(doc, body, DeserializationOption::Filter(filter))) { err = String("JSON ") + e.c_str(); return false; }
  if (doc.size() != (size_t)RAIN_GRID_N) { err = "unexpected reply"; return false; }
  for (int i = 0; i < RAIN_GRID_N; i++) {
    rainAt[i] = doc[i]["current"]["precipitation"] | 0.0f;
    snowAt[i] = isSnow(doc[i]["current"]["weather_code"] | 0);
  }
  rainMapOk = true;
  return true;
}

// ---------- budget from a published Google Sheet (CSV): A1 = this month's budget, B1 = spent ----------

struct Budget { bool ok = false; bool pushed = false; float total, spent; char month[8] = ""; } budget;

bool fetchBudget(String &err) {
  if (!cfg.budgetUrl[0]) {  // no sheet: the Rīts phone app sends the numbers instead (POST /api/budget)
    if (budget.pushed) return true;
    err = "open the Rits app, or set a sheet link";
    return false;
  }
  String body;
  if (!fetchText(cfg.budgetUrl, body, err)) return false;
  // first two numbers in the CSV; "1 234,50 €" and "1234.50" both work
  float num[2];
  int found = 0;
  String field;
  bool quoted = false;
  auto take = [&]() {
    String s;
    for (unsigned i = 0; i < field.length(); i++) {
      char c = field[i];
      if (isdigit(c) || c == '-') s += c;
      else if (c == ',' || c == '.') s += '.';
    }
    if (s.length() && found < 2 && (isdigit(s[0]) || (s.length() > 1 && isdigit(s[1])))) num[found++] = s.toFloat();
    field = "";
  };
  for (unsigned i = 0; i < body.length() && found < 2; i++) {
    char c = body[i];
    if (c == '"') quoted = !quoted;
    else if ((c == ',' || c == '\n' || c == '\r') && !quoted) take();
    else field += c;
  }
  if (found < 2) take();
  if (found < 2) { err = "need two numbers (A1 budget, B1 spent)"; return false; }
  budget.total = num[0];
  budget.spent = num[1];
  budget.ok = true;
  budget.pushed = false;
  snprintf(budget.month, sizeof budget.month, "%04d-%02d", now.tm_year + 1900, now.tm_mon + 1);
  return true;
}
