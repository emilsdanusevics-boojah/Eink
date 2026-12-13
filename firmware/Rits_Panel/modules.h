// The modules: each draws one 400x240 quarter of the screen into the canvas.
#pragma once
#include "season.h"

#define BLACK GxEPD_BLACK
#define WHITE GxEPD_WHITE
const int QW = 400, QH = 240;

// The whole screen in RAM (48 KB); also served to the phone as /screen.bmp. Made at the start of
// setup(), not here: before setup() runs, ESP32 core 2.0.x hasn't freed enough memory for it and
// the board restarts in a loop ("assert failed: vApplicationGetTimerTaskMemory").
GFXcanvas1 *canvasPtr = nullptr;
#define canvas (*canvasPtr)
U8G2_FOR_ADAFRUIT_GFX text;

const char *WEEKDAYS[] = {"Svētdiena", "Pirmdiena", "Otrdiena", "Trešdiena", "Ceturtdiena", "Piektdiena", "Sestdiena"};
const char *WD_SHORT[] = {"sv", "pr", "ot", "tr", "ce", "pk", "se"};
const char *MONTHS[] = {"janvāris", "februāris", "marts", "aprīlis", "maijs", "jūnijs",
                        "jūlijs", "augusts", "septembris", "oktobris", "novembris", "decembris"};
const char *MONTHS_GEN[] = {"janvārī", "februārī", "martā", "aprīlī", "maijā", "jūnijā",
                            "jūlijā", "augustā", "septembrī", "oktobrī", "novembrī", "decembrī"};

// ---------- drawing helpers ----------

String deg(float t) {
  int r = lround(t);
  if (r == 0) r = 0;  // no "-0"
  return String(r) + "°";
}
String num1(float v) {  // one decimal, with a decimal comma
  String s = String(v, 1);
  s.replace(".", ",");
  return s;
}
int textW(const String &s) { return text.getUTF8Width(s.c_str()); }
void drawText(int x, int y, const String &s) { text.drawUTF8(x, y, s.c_str()); }
void drawRight(int right, int y, const String &s) { text.drawUTF8(right - textW(s), y, s.c_str()); }
void drawCenter(int cx, int y, const String &s) { text.drawUTF8(cx - textW(s) / 2, y, s.c_str()); }

// White text on black: the font paints a background box behind each glyph, so swap both colours.
void drawInverted(int x, int y, const String &s) {
  text.setForegroundColor(WHITE);
  text.setBackgroundColor(BLACK);
  drawText(x, y, s);
  text.setForegroundColor(BLACK);
  text.setBackgroundColor(WHITE);
}

// Word-wraps s into a column; returns the baseline after the last line. Stops at maxY.
int drawWrapped(int x, int y, int width, int lineHeight, const String &s, int maxY = 9999) {
  String line, word;
  for (unsigned i = 0; i <= s.length(); i++) {
    char c = i < s.length() ? s[i] : ' ';
    if (c != ' ') { word += c; continue; }
    if (word.isEmpty()) continue;
    String tryLine = line.isEmpty() ? word : line + " " + word;
    if (textW(tryLine) > width && !line.isEmpty()) {
      if (y <= maxY) drawText(x, y, line);
      y += lineHeight;
      line = word;
    } else {
      line = tryLine;
    }
    word = "";
  }
  if (!line.isEmpty() && y <= maxY) drawText(x, y, line);
  return y + lineHeight;
}

void thickLine(int x0, int y0, int x1, int y1, int t = 3) {
  for (int d = -(t / 2); d <= t / 2; d++) canvas.drawLine(x0, y0 + d, x1, y1 + d, BLACK);
}

// 50% grey as a checkerboard
void fillGrey(int x, int y, int w, int h, int density = 2) {
  for (int j = 0; j < h; j++)
    for (int i = 0; i < w; i++)
      if (density == 2 ? ((i + j) % 2 == 0) : (i % 2 == 0 && j % 2 == 0)) canvas.drawPixel(x + i, y + j, BLACK);
}

// Module title with an optional note on the right, and a rule under it. Content starts at y + 46.
void header(int x, int y, const String &title, const String &right = "") {
  text.setFont(u8g2_font_luBS14_te);
  drawText(x + 12, y + 27, title);
  if (right.length()) {
    text.setFont(u8g2_font_luRS10_te);
    drawRight(x + 388, y + 27, right);
  }
  canvas.fillRect(x + 12, y + 35, 376, 2, BLACK);
}

void notLoaded(int x, int y, const String &what) {
  text.setFont(u8g2_font_luRS12_te);
  drawWrapped(x + 12, y + 72, 376, 22, what);
}

const char *describe(int code) {
  if (code == 0) return "Skaidrs";
  if (code == 1) return "Gandrīz skaidrs";
  if (code == 2) return "Daļēji mākoņains";
  if (code == 3) return "Apmācies";
  if (code == 45 || code == 48) return "Migla";
  if (code >= 51 && code <= 55) return "Smidzina";
  if (isFreezingRain(code)) return "Sasalstošs lietus";
  if (code >= 61 && code <= 65) return "Lietus";
  if (code >= 71 && code <= 77) return "Sniegs";
  if (code >= 80 && code <= 82) return "Lietusgāzes";
  if (code == 85 || code == 86) return "Sniegputenis";
  if (code >= 95) return "Pērkona negaiss";
  return "";
}

const char *wearFor(float feels) {
  if (feels <= -10) return "Ziemas jaka, cepure, šalle un cimdi";
  if (feels <= 0) return "Silta jaka, cepure un cimdi";
  if (feels <= 8) return "Jaka un šalle";
  if (feels <= 15) return "Viegla jaka vai džemperis";
  if (feels <= 22) return "Krekls ar garām piedurknēm";
  return "T-krekls un kas viegls";
}

int toMin(const char *hm) { return atoi(hm) * 60 + atoi(hm + 3); }
int TODAY(int hour) { return 24 + hour; }  // index into the hourly weather

// ---------- weather modules ----------

void mNow(int x, int y) {
  header(x, y, "Laiks tagad", w.ok ? "atjaunots " + hhmm(source(S_WEATHER).okAt) : "");
  if (!w.ok) return notLoaded(x, y, "Laikapstākļi vēl nav ielādēti.");
  String t = String(lround(w.temp) == 0 ? 0 : lround(w.temp));
  text.setFont(u8g2_font_logisoso62_tn);
  drawText(x + 12, y + 122, t);
  int tw = textW(t);
  text.setFont(u8g2_font_luBS14_te);
  drawText(x + 16 + tw, y + 74, "°C");
  int cx = x + max(tw + 66, 180);
  drawText(cx, y + 72, describe(w.code));
  text.setFont(u8g2_font_luRS12_te);
  drawText(cx, y + 96, "Sajūta kā " + deg(w.feels));
  drawText(cx, y + 120, "Vējš " + String(lround(w.wind)) + " m/s" + (w.gust >= w.wind + 3 ? ", brāzmās " + String(lround(w.gust)) : ""));

  // the next 12 hours, every 2 hours
  int top = y + 140;
  canvas.drawFastHLine(x + 12, top, 376, BLACK);
  int h0 = TODAY(now.tm_hour);
  for (int k = 0; k < 6; k++) {
    int i = h0 + 2 + k * 2, cx2 = x + 12 + 31 + k * 63;
    if (i >= 72) break;
    text.setFont(u8g2_font_luRS10_te);
    drawCenter(cx2, top + 20, two((now.tm_hour + 2 + k * 2) % 24));
    text.setFont(u8g2_font_luBS14_te);
    drawCenter(cx2, top + 44, deg(w.hTemp[i]));
    text.setFont(u8g2_font_luRS10_te);
    drawCenter(cx2, top + 64, w.hProb[i] >= 20 ? String(w.hProb[i]) + "%" : String(isSnow(w.hCode[i]) ? "sniegs" : ""));
  }
  text.setFont(u8g2_font_luRS10_te);
  drawText(x + 12, y + 230, "Šodien " + deg(w.dMin[1]) + " līdz " + deg(w.dMax[1]) + " · saule " + w.rise[1] + "-" + w.set[1]);
}

int adviceLines(String out[], int max) {
  int n = 0;
  auto add = [&](const String &s) { if (n < max) out[n++] = s; };
  add(wearFor(w.feels));
  int rainAt = -1, snowAt = -1;
  bool ice = isFreezingRain(w.code);
  int h0 = TODAY(now.tm_hour);
  for (int i = 0; i < 13 && h0 + i < 72; i++) {
    int k = h0 + i;
    bool wet = w.hRain[k] >= 0.2 || w.hProb[k] >= 60;
    if (!wet) continue;
    if (isSnow(w.hCode[k]) || w.hTemp[k] < 0.5) { if (snowAt < 0) snowAt = i; }
    else if (rainAt < 0) rainAt = i;
    if (isFreezingRain(w.hCode[k]) || (w.hTemp[k] > -2 && w.hTemp[k] < 1.5)) ice = true;
  }
  auto when = [&](int i) { return i == 0 ? String("tagad") : "ap " + two((now.tm_hour + i) % 24) + ":00"; };
  if (rainAt >= 0) add("Lietussargs: lietus " + when(rainAt));
  if (snowAt >= 0) add("Ziemas zābaki: sniegs " + when(snowAt));
  if (ice) add("Uzmanies, slidens!");
  if (w.wind >= 8) add("Stiprs vējš: kapuce, nevis lietussargs");
  int uv = lround(w.uv[1]);
  if (uv >= 6) add("Saules krēms un brilles (UV " + String(uv) + ")");
  else if (uv >= 3) add("Saules krēms (UV līdz " + String(uv) + ")");
  int nowMin = now.tm_hour * 60 + now.tm_min, rise = toMin(w.rise[1]), set = toMin(w.set[1]);
  if (nowMin < rise || nowMin > set) add("Atstarotājs: ārā ir tumšs");
  else if (set - nowMin <= 120) add("Atstarotājs: satumst " + String(w.set[1]));
  return n;
}

void mWear(int x, int y) {
  header(x, y, "Ko vilkt, ko ņemt līdzi");
  if (!w.ok) return notLoaded(x, y, "Laikapstākļi vēl nav ielādēti.");
  String advice[7];
  int n = adviceLines(advice, 7);
  text.setFont(u8g2_font_luRS12_te);
  for (int i = 0; i < n; i++) {
    int yy = y + 68 + i * 26;
    canvas.fillCircle(x + 17, yy - 5, 3, BLACK);
    drawText(x + 28, yy, advice[i]);
  }
}

// Temperature line with rain bars underneath, hour by hour from index i0.
void tempChart(int x0, int y0, int x1, int y1, int i0, int hours) {
  int top = y0 + 18, tempBottom = y1 - 46, rainTop = y1 - 40, rainBottom = y1 - 16;
  float lo = 99, hi = -99, rainMax = 0;
  for (int i = 0; i <= hours; i++) {
    lo = min(lo, w.hTemp[i0 + i]);
    hi = max(hi, w.hTemp[i0 + i]);
    rainMax = max(rainMax, w.hRain[i0 + i]);
  }
  if (hi - lo < 4) { float mid = (hi + lo) / 2; lo = mid - 2; hi = mid + 2; }
  float step = (x1 - x0) / (float)hours;
  auto px = [&](int i) { return x0 + (int)(i * step); };
  auto py = [&](float t) { return tempBottom - (int)((t - lo) / (hi - lo) * (tempBottom - top)); };
  float scale = max(rainMax, 2.0f);
  for (int i = 0; i < hours; i++) {
    float r = w.hRain[i0 + i];
    int h = (int)(r / scale * (rainBottom - rainTop));
    if (r >= 0.1 && h < 3) h = 3;
    if (h > 0) canvas.fillRect(px(i) + 3, rainBottom - h, (int)step - 6, h, BLACK);
  }
  canvas.drawLine(x0, rainBottom, x1, rainBottom, BLACK);
  for (int i = 0; i < hours; i++) thickLine(px(i), py(w.hTemp[i0 + i]), px(i + 1), py(w.hTemp[i0 + i + 1]));
  text.setFont(u8g2_font_luBS10_te);
  for (int i = 0; i <= hours; i += 3) {
    int xx = px(i), yy = py(w.hTemp[i0 + i]);
    canvas.fillCircle(xx, yy, 3, BLACK);
    String t = deg(w.hTemp[i0 + i]);
    drawText(constrain(xx - textW(t) / 2, x0, x1 - textW(t)), yy - 8, t);
  }
  text.setFont(u8g2_font_luRS08_te);
  for (int i = 0; i <= hours; i += 3) {
    String h = i == 0 ? String("tagad") : two((i0 + i) % 24);
    drawText(constrain(px(i) - textW(h) / 2, x0, x1 - textW(h)), rainBottom + 13, h);
  }
}

void mChart(int x, int y) {
  header(x, y, "Nākamās 12 stundas", "°C un mm");
  if (!w.ok) return notLoaded(x, y, "Laikapstākļi vēl nav ielādēti.");
  tempChart(x + 14, y + 42, x + 386, y + 236, TODAY(now.tm_hour), 12);
}

void mRain2h(int x, int y) {
  header(x, y, "Nokrišņi 2 stundās", "pa 15 minūtēm");
  if (!w.ok) return notLoaded(x, y, "Laikapstākļi vēl nav ielādēti.");
  int startMin = toMin(w.q15start);
  auto at = [&](int i) { int m = (startMin + i * 15) % 1440; return hhmm(m / 60, m % 60); };
  auto wet = [&](int i) { return w.q15[i] >= 0.05; };
  float peak = 0;
  int first = -1, dryAgain = -1;
  bool snow = false;
  for (int i = 0; i < 8; i++) {
    if (wet(i)) { if (first < 0) first = i; peak = max(peak, w.q15[i]); snow |= isSnow(w.q15code[i]); }
    else if (first >= 0 && dryAgain < 0) dryAgain = i;
  }
  String what = snow ? "sniegs" : "lietus";
  String strength = peak < 0.25 ? "neliels " : peak < 1 ? "mērens " : "stiprs ";
  String s;
  if (first < 0) s = "Nākamās 2 stundas būs sauss.";
  else if (first == 0) s = (snow ? "Snieg tagad" : "Līst tagad") + (dryAgain > 0 ? String(", beigsies ap ") + at(dryAgain) + "." : String(" un nebeigsies 2 stundu laikā."));
  else s = "Sauss līdz " + at(first) + ", tad " + strength + what + ".";
  text.setFont(u8g2_font_luBS14_te);
  int yy = drawWrapped(x + 12, y + 68, 376, 24, s);

  // bars
  int x0 = x + 14, x1 = x + 386, bottom = y + 214, top = max(yy, y + 110);
  float scale = max(peak, 1.0f);
  int bw = (x1 - x0) / 8;
  for (int i = 0; i < 8; i++) {
    int h = (int)(w.q15[i] / scale * (bottom - top));
    if (wet(i) && h < 4) h = 4;
    if (h > 0) {
      if (isSnow(w.q15code[i])) { canvas.drawRect(x0 + i * bw + 4, bottom - h, bw - 8, h, BLACK); fillGrey(x0 + i * bw + 5, bottom - h + 1, bw - 10, h - 2); }
      else canvas.fillRect(x0 + i * bw + 4, bottom - h, bw - 8, h, BLACK);
    }
  }
  canvas.drawFastHLine(x0, bottom, x1 - x0, BLACK);
  text.setFont(u8g2_font_luRS10_te);
  for (int i = 0; i <= 8; i += 2) {
    String l = i == 0 ? String("tagad") : at(i);
    drawText(constrain(x0 + i * bw - textW(l) / 2, x0, x1 - textW(l)), bottom + 17, l);
  }
  if (first < 0) { text.setFont(u8g2_font_luRS10_te); drawCenter((x0 + x1) / 2, bottom - 30, "bez nokrišņiem"); }
}

void mTomorrow(int x, int y) {
  bool today = now.tm_hour < 7;  // early in the morning, show this morning instead
  int i = (today ? 24 : 48) + 8;
  int wd = (now.tm_wday + (today ? 0 : 1)) % 7;
  header(x, y, today ? "Šorīt 08:00" : "Rīt 08:00", WEEKDAYS[wd]);
  if (!w.ok) return notLoaded(x, y, "Laikapstākļi vēl nav ielādēti.");
  String t = String(lround(w.hTemp[i]) == 0 ? 0 : lround(w.hTemp[i]));
  text.setFont(u8g2_font_logisoso50_tn);
  drawText(x + 12, y + 110, t);
  int tw = textW(t);
  text.setFont(u8g2_font_luBS14_te);
  drawText(x + 16 + tw, y + 70, "°C");
  int cx = x + max(tw + 66, 160);
  drawText(cx, y + 68, describe(w.hCode[i]));
  text.setFont(u8g2_font_luRS12_te);
  drawText(cx, y + 90, "Sajūta kā " + deg(w.hFeels[i]));
  drawText(cx, y + 112, "Vējš " + String(lround(w.hWind[i])) + " m/s");
  canvas.drawFastHLine(x + 12, y + 128, 376, BLACK);
  text.setFont(u8g2_font_luBS12_te);
  drawText(x + 12, y + 152, wearFor(w.hFeels[i]));
  text.setFont(u8g2_font_luRS12_te);
  int yy = y + 176;
  bool wetMorning = false;
  for (int k = i - 1; k <= i + 1; k++) wetMorning |= w.hProb[k] >= 50 || w.hRain[k] >= 0.2;
  if (wetMorning) { drawText(x + 12, yy, String(isSnow(w.hCode[i]) ? "Snigs: ziemas zābaki" : "Lietus: paņem lietussargu") + " (" + w.hProb[i] + "%)"); yy += 24; }
  else { drawText(x + 12, yy, "Nokrišņu iespēja " + String(w.hProb[i]) + "%"); yy += 24; }
  if (w.hTemp[i] > -2 && w.hTemp[i] < 1.5 && (w.hRain[i - 2] + w.hRain[i - 1] + w.hRain[i]) > 0.1) { drawText(x + 12, yy, "Iespējams slidens"); yy += 24; }
  int d = today ? 1 : 2;
  drawText(x + 12, min(yy, y + 224), "Visa diena: " + deg(w.dMin[d]) + " līdz " + deg(w.dMax[d]));
}

void mYesterday(int x, int y) {
  header(x, y, "Salīdzinot ar vakardienu");
  if (!w.ok) return notLoaded(x, y, "Laikapstākļi vēl nav ielādēti.");
  float diff = w.temp - w.hTemp[now.tm_hour];
  int d = lround(diff);
  String s = d == 0 ? String("Tikpat silts kā vakar šajā laikā") :
             String(abs(d)) + "° " + (d > 0 ? "siltāks" : "aukstāks") + " nekā vakar šajā laikā";
  text.setFont(u8g2_font_luBS14_te);
  drawWrapped(x + 12, y + 66, 376, 22, s);
  text.setFont(u8g2_font_luRS10_te);
  drawText(x + 12, y + 108, "Šodien " + deg(w.dMin[1]) + " līdz " + deg(w.dMax[1]) + ", vakar " + deg(w.dMin[0]) + " līdz " + deg(w.dMax[0]));

  // both days hour by hour: yesterday dotted, today solid
  int x0 = x + 16, x1 = x + 384, top = y + 124, bottom = y + 214;
  float lo = 99, hi = -99;
  for (int i = 0; i < 48; i++) { lo = min(lo, w.hTemp[i]); hi = max(hi, w.hTemp[i]); }
  if (hi - lo < 4) { float m = (hi + lo) / 2; lo = m - 2; hi = m + 2; }
  auto px = [&](int h) { return x0 + h * (x1 - x0) / 23; };
  auto py = [&](float t) { return bottom - (int)((t - lo) / (hi - lo) * (bottom - top)); };
  for (int h = 0; h < 23; h++) {
    int ax = px(h), ay = py(w.hTemp[h]), bx = px(h + 1), by = py(w.hTemp[h + 1]);
    for (int k = 0; k <= 10; k += 2) canvas.fillRect(ax + (bx - ax) * k / 10, ay + (by - ay) * k / 10, 2, 2, BLACK);
    thickLine(px(h), py(w.hTemp[24 + h]), px(h + 1), py(w.hTemp[25 + h]), h < now.tm_hour ? 3 : 1);
  }
  int nx = px(now.tm_hour);
  for (int yy = top; yy < bottom; yy += 4) canvas.drawPixel(nx, yy, BLACK);
  text.setFont(u8g2_font_luRS08_te);
  for (int h = 0; h <= 23; h += 6) drawText(px(h) - (h ? 6 : 0), bottom + 14, two(h));
  drawRight(x1, bottom + 14, "- šodien   ··· vakar");
}

// 0..10 for riding a bike at hour index i
int cycleScore(int i, String *why = nullptr) {
  float s = 10;
  auto reason = [&](const String &r) { if (why && why->length() < 80) *why += (why->isEmpty() ? "" : ", ") + r; };
  float rain = w.hRain[i];
  int prob = w.hProb[i];
  if (rain >= 1) { s -= 5; reason("lietus " + num1(rain) + " mm"); }
  else if (rain >= 0.2 || prob >= 60) { s -= 3; reason("lietus iespēja " + String(prob) + "%"); }
  else if (prob >= 30) { s -= 1; reason("var smidzināt"); }
  float wind = w.hWind[i];
  if (wind > 4) { s -= (wind - 4) * 0.7; reason("vējš " + String(lround(wind)) + " m/s"); }
  float f = w.hFeels[i];
  if (f < -5) { s -= 3; reason("sals " + deg(f)); }
  else if (f < 0) { s -= 2; reason("auksts " + deg(f)); }
  else if (f < 5) { s -= 1; reason("vēss " + deg(f)); }
  else if (f > 30) { s -= 2; reason("karsts " + deg(f)); }
  if (isSnow(w.hCode[i]) || isFreezingRain(w.hCode[i]) || (w.hTemp[i] > -2 && w.hTemp[i] < 1.5 && w.hRain[max(i - 3, 0)] + w.hRain[max(i - 1, 0)] > 0.2)) { s -= 3; reason("slidens"); }
  int hour = i % 24, m = hour * 60 + 30, rise = toMin(w.rise[1]), set = toMin(w.set[1]);
  if (m < rise || m > set) { s -= 1; reason("tumšs"); }
  return constrain((int)lround(s), 0, 10);
}

void mCycling(int x, int y) {
  header(x, y, "Ar riteni?", "0 = nebrauc, 10 = lieliski");
  if (!w.ok) return notLoaded(x, y, "Laikapstākļi vēl nav ielādēti.");
  int i0 = TODAY(now.tm_hour);
  String why;
  int s = cycleScore(i0, &why);
  text.setFont(u8g2_font_logisoso50_tn);
  String n = String(s);
  drawText(x + 12, y + 108, n);
  int nw = textW(n);
  text.setFont(u8g2_font_luBS14_te);
  drawText(x + 18 + nw, y + 108, "/10");
  int cx = x + max(nw + 74, 140);
  drawText(cx, y + 70, s >= 8 ? "Lieliski braukt" : s >= 6 ? "Var braukt" : s >= 4 ? "Pacietīsi" : "Labāk ar transportu");
  text.setFont(u8g2_font_luRS10_te);
  drawWrapped(cx, y + 92, x + 388 - cx, 16, why.isEmpty() ? String("nekas netraucē") : why, y + 124);

  // the next 12 hours
  int best = i0, bestS = -1;
  int x0 = x + 14, bottom = y + 210, bw = 31;
  for (int k = 0; k < 12 && i0 + k < 72; k++) {
    int sc = cycleScore(i0 + k);
    if (sc > bestS) { bestS = sc; best = i0 + k; }
    int h = sc * 6;
    canvas.fillRect(x0 + k * bw + 3, bottom - h, bw - 6, max(h, 1), BLACK);
    text.setFont(u8g2_font_luRS08_te);
    if (k % 2 == 0) drawCenter(x0 + k * bw + bw / 2, bottom + 13, two((i0 + k) % 24));
  }
  canvas.drawFastHLine(x0, bottom, 12 * bw, BLACK);
  text.setFont(u8g2_font_luBS10_te);
  drawText(x + 12, y + 140, "Labākais laiks: " + two(best % 24) + ":00 (" + bestS + "/10)");
}

// ---------- air, pollen, warnings ----------

void mAir(int x, int y) {
  header(x, y, "Gaisa kvalitāte", "Eiropas AQI");
  if (!air.ok) return notLoaded(x, y, "Dati par gaisu vēl nav ielādēti.");
  const char *labels[] = {"Labs", "Pieņemams", "Vidējs", "Slikts", "Ļoti slikts", "Ārkārtīgi slikts"};
  int level = constrain(air.aqi / 20, 0, 5);
  text.setFont(u8g2_font_logisoso50_tn);
  String n = String(air.aqi);
  drawText(x + 12, y + 108, n);
  int cx = x + 30 + textW(n);
  text.setFont(u8g2_font_luBS18_te);
  drawText(cx, y + 76, labels[level]);
  text.setFont(u8g2_font_luRS10_te);
  drawText(cx, y + 104, "PM2,5 " + String(lround(air.pm25)) + " · PM10 " + String(lround(air.pm10)) + " µg/m³");
  // scale 0..120 in six bands, a marker at today's value
  int x0 = x + 14, x1 = x + 386, by = y + 124, bh = 14, seg = (x1 - x0) / 6;
  for (int k = 0; k < 6; k++) {
    canvas.drawRect(x0 + k * seg, by, seg - 2, bh, BLACK);
    if (k >= 3) fillGrey(x0 + k * seg + 1, by + 1, seg - 4, bh - 2, k == 3 ? 4 : 2);
    if (k == 5) canvas.fillRect(x0 + k * seg, by, seg - 2, bh, BLACK);
  }
  int mx = x0 + constrain(air.aqi, 0, 119) * (x1 - x0) / 120;
  canvas.fillTriangle(mx, by - 2, mx - 7, by - 12, mx + 7, by - 12, BLACK);
  text.setFont(u8g2_font_luBS12_te);
  String advice = air.aqi <= 40 ? "Labs brīdis izvēdināt dzīvokli" : air.aqi <= 60 ? "Vēdini īsi" : "Turi logus aizvērtus";
  drawText(x + 12, y + 166, advice);
  // the cleanest hour still to come today
  int bestH = -1;
  for (int h = now.tm_hour; h < 24; h++)
    if (air.hourAqi[h] >= 0 && (bestH < 0 || air.hourAqi[h] < air.hourAqi[bestH])) bestH = h;
  text.setFont(u8g2_font_luRS10_te);
  if (bestH > now.tm_hour && air.hourAqi[bestH] + 5 < air.aqi)
    drawText(x + 12, y + 190, "Tīrākais gaiss šodien ap " + two(bestH) + ":00 (AQI " + air.hourAqi[bestH] + ")");
  drawText(x + 12, y + 228, "Avots: CAMS, Copernicus (Open-Meteo)");
}

void mPollen(int x, int y) {
  header(x, y, "Ziedputekšņi", "šodienas maksimums");
  if (!air.ok) return notLoaded(x, y, "Dati par ziedputekšņiem vēl nav ielādēti.");
  const char *names[5] = {"Alksnis", "Bērzs", "Zāles", "Vībotne", "Ambrozija"};
  const float mid[5] = {10, 10, 5, 5, 5}, high[5] = {100, 100, 50, 20, 20};  // grains/m3
  bool any = false;
  for (int k = 0; k < 5; k++) any |= air.pollenMax[k] >= 1;
  for (int k = 0; k < 5; k++) {
    int yy = y + 66 + k * 26;
    float v = air.pollenMax[k];
    text.setFont(u8g2_font_luRS12_te);
    drawText(x + 12, yy, names[k]);
    int bx = x + 120, bw = 170;
    canvas.drawRect(bx, yy - 12, bw, 14, BLACK);
    int fill = v < 1 ? 0 : (int)(bw * min(1.0, log10(v + 1) / 3.0));
    canvas.fillRect(bx, yy - 12, fill, 14, BLACK);
    text.setFont(u8g2_font_luBS10_te);
    drawText(x + 300, yy, v < 1 ? "nav" : v < mid[k] ? "zems" : v < high[k] ? "vidējs" : "augsts");
  }
  text.setFont(u8g2_font_luRS10_te);
  if (!any) drawWrapped(x + 12, y + 210, 376, 16, "Šodien nekas nezied. Sezona: alksnis feb-apr, bērzs apr-mai, zāles jūn-jūl.");
  else drawText(x + 12, y + 210, "Skala: graudi/m³, logaritmiski līdz 1000");
}

void mWarnings(int x, int y) {
  header(x, y, "Brīdinājumi Rīgā", "LVĢMC");
  if (!source(S_WARN).okAt) return notLoaded(x, y, "Brīdinājumi vēl nav ielādēti.");
  if (warningCount == 0) {
    text.setFont(u8g2_font_luBS18_te);
    drawText(x + 12, y + 100, "Brīdinājumu nav");
    text.setFont(u8g2_font_luRS12_te);
    drawWrapped(x + 12, y + 132, 376, 20, "Rīgai šobrīd nav spēkā neviena meteoroloģiskā brīdinājuma.");
    return;
  }
  time_t t = time(nullptr);
  for (int i = 0; i < warningCount; i++) {
    const Warning &wn = warnings[i];
    int yy = y + 50 + i * 46;
    const char *lvl = wn.level == 'r' ? "SARKANS" : wn.level == 'o' ? "ORANŽS" : "DZELTENS";
    text.setFont(u8g2_font_luBS10_te);
    int bw = textW(lvl) + 12;
    if (wn.level == 'y') { canvas.drawRect(x + 12, yy, bw, 20, BLACK); canvas.drawRect(x + 13, yy + 1, bw - 2, 18, BLACK); drawText(x + 18, yy + 15, lvl); }
    else { canvas.fillRect(x + 12, yy, bw, 20, BLACK); if (wn.level == 'r') canvas.drawRect(x + 9, yy - 3, bw + 6, 26, BLACK); drawInverted(x + 18, yy + 15, lvl); }
    text.setFont(u8g2_font_luBS14_te);
    drawText(x + 24 + bw, yy + 16, wn.type);
    struct tm a, b;
    localtime_r(&wn.onset, &a);
    localtime_r(&wn.expires, &b);
    auto when = [&](const struct tm &m) { return (m.tm_yday == now.tm_yday ? String("") : String(WD_SHORT[m.tm_wday]) + " ") + hhmm(m.tm_hour, m.tm_min); };
    text.setFont(u8g2_font_luRS10_te);
    drawText(x + 24 + bw, yy + 36, (wn.onset > t ? "no " + when(a) + " " : String("")) + "līdz " + when(b));
  }
}

// ---------- transport ----------

int drawBadge(int x, int baseline, char kind, const char *route) {
  text.setFont(u8g2_font_luBS12_te);
  int tw = textW(route), bw = max(tw + 12, 26), bh = 20, by = baseline - 15;
  if (kind == TRAM) canvas.fillRect(x, by, bw, bh, BLACK);
  else if (kind == TROL) canvas.fillRoundRect(x, by, bw, bh, bh / 2, BLACK);
  else { canvas.drawRoundRect(x, by, bw, bh, bh / 2, BLACK); canvas.drawRoundRect(x + 1, by + 1, bw - 2, bh - 2, bh / 2 - 1, BLACK); }
  if (kind != BUS) drawInverted(x + (bw - tw) / 2, baseline, route);
  else drawText(x + (bw - tw) / 2, baseline, route);
  return bw;
}

String clockOf(const Departure &d) { return hhmm(d.secs / 3600 % 24, d.secs / 60 % 60); }

void transitHeader(int x, int y, const String &title) {
  String right = hhmm(now.tm_hour, now.tm_min);
  if (source(S_DEPS).okAt && time(nullptr) - source(S_DEPS).okAt > 180) right = "dati no " + hhmm(source(S_DEPS).okAt);
  header(x, y, title, right);
}

void mDepartures(int x, int y) {
  transitHeader(x, y, "Atiet");
  for (int g = 0; g < GROUP_COUNT; g++) {
    int top = y + 40 + g * 49;
    text.setFont(u8g2_font_luBS10_te);
    drawText(x + 12, top + 13, GROUPS[g].title);
    int idx[MAX_DEPARTURES];
    int n = groupDepartures(g, idx, MAX_DEPARTURES);
    int xx = x + 12, base = top + 38;
    if (n == 0) {
      text.setFont(u8g2_font_luRS12_te);
      drawText(xx, base, source(S_DEPS).okAt ? "nav tuvāko reisu" : "nav datu");
    }
    for (int k = 0; k < n; k++) {
      const Departure &d = deps[idx[k]];
      String when = clockOf(d);
      text.setFont(u8g2_font_luBS12_te);
      int need = max(textW(d.route) + 12, 26) + 5 + textW(when) + 14;
      if (xx + need > x + 390) break;
      xx += drawBadge(xx, base, d.kind, d.route) + 5;
      text.setFont(u8g2_font_luBS12_te);
      drawText(xx, base, when);
      xx += textW(when) + 14;
    }
  }
}

void mLeaveBy(int x, int y) {
  transitHeader(x, y, "Kad iziet");
  for (int g = 0; g < GROUP_COUNT; g++) {
    int top = y + 40 + g * 49;
    text.setFont(u8g2_font_luBS10_te);
    drawText(x + 12, top + 13, String(GROUPS[g].title) + " (" + cfg.walk[g] + " min kājām)");
    int idx[MAX_DEPARTURES];
    int n = groupDepartures(g, idx, MAX_DEPARTURES);
    int base = top + 38, shown = 0, xx = x + 12;
    for (int k = 0; k < n && shown < 2; k++) {
      const Departure &d = deps[idx[k]];
      int leaveIn = secondsUntil(d) / 60 - cfg.walk[g];
      if (leaveIn < 0) continue;
      if (shown == 0) {
        xx += drawBadge(xx, base, d.kind, d.route) + 6;
        text.setFont(u8g2_font_luRS12_te);
        drawText(xx, base, clockOf(d) + ", izej");
        xx += textW(clockOf(d) + ", izej") + 6;
        text.setFont(u8g2_font_luBS14_te);
        String l = leaveIn == 0 ? String("tagad!") : "pēc " + String(leaveIn) + " min";
        drawText(xx, base, l);
        xx += textW(l) + 14;
      } else {
        text.setFont(u8g2_font_luRS10_te);
        String s = "nākamais " + String(d.route) + " " + clockOf(d);
        if (xx + textW(s) <= x + 390) drawText(xx, base, s);
      }
      shown++;
    }
    if (shown == 0) {
      text.setFont(u8g2_font_luRS12_te);
      drawText(x + 12, base, source(S_DEPS).okAt ? "nav reisa, uz kuru paspēt" : "nav datu");
    }
  }
}

void mapXY(int mx, int my, float lat, float lon, int &x, int &y) {
  x = mx + (int)((lon - MAP_LON0) / (MAP_LON1 - MAP_LON0) * MAP_W);
  y = my + (int)((MAP_LAT1 - lat) / (MAP_LAT1 - MAP_LAT0) * MAP_H);
}

void drawMarker(int x, int y, char kind, int bearing) {
  if (bearing >= 0) {
    float a = bearing * PI / 180;
    canvas.drawLine(x, y, x + (int)(13 * sin(a)), y - (int)(13 * cos(a)), BLACK);
    canvas.drawLine(x + 1, y, x + 1 + (int)(13 * sin(a)), y - (int)(13 * cos(a)), BLACK);
  }
  if (kind == TRAM) { canvas.fillRect(x - 6, y - 6, 13, 13, WHITE); canvas.fillRect(x - 5, y - 5, 11, 11, BLACK); }
  else if (kind == TROL) { canvas.fillCircle(x, y, 7, WHITE); canvas.fillCircle(x, y, 6, BLACK); }
  else { canvas.fillCircle(x, y, 7, WHITE); canvas.fillCircle(x, y, 6, BLACK); canvas.fillCircle(x, y, 3, WHITE); }
}

void label(int x, int y, const String &s) {
  canvas.fillRect(x - 1, y - 10, textW(s) + 2, 13, WHITE);
  drawText(x, y, s);
}

void mMap(int x, int y) {
  int mx = x + 8, my = y + 26;
  text.setFont(u8g2_font_luBS12_te);
  drawText(x + 12, y + 19, "Transports kartē");
  text.setFont(u8g2_font_luRS10_te);
  drawRight(x + 390, y + 19, hhmm(now.tm_hour, now.tm_min));
  canvas.drawBitmap(mx, my, MAP_BITS, MAP_W, MAP_H, BLACK);
  canvas.drawRect(mx, my, MAP_W, MAP_H, BLACK);
  text.setFont(u8g2_font_luRS08_te);
  label(mx + 14, my + 128, "Brīvības iela");
  label(mx + 140, my + 36, "Miera iela");
  for (const MapStop &s : MAP_STOPS) {
    int sx, sy;
    mapXY(mx, my, s.lat, s.lon, sx, sy);
    canvas.fillCircle(sx, sy, 4, WHITE);
    canvas.drawCircle(sx, sy, 4, BLACK);
    canvas.drawCircle(sx, sy, 3, BLACK);
    text.setFont(u8g2_font_luBS08_te);
    label(sx + s.dx, sy + s.dy, s.label);
  }
  for (int i = 0; i < vehicleCount; i++)
    for (const Trail &tr : trails) {
      if (!tr.n || strcmp(tr.vehicle, vehicles[i].vehicle) != 0) continue;
      for (int k = 1; k < tr.n; k++) {
        int tx, ty;
        mapXY(mx, my, tr.lat[k], tr.lon[k], tx, ty);
        canvas.fillCircle(tx, ty, k == 1 ? 3 : 2, BLACK);
      }
    }
  text.setFont(u8g2_font_luBS10_te);
  for (int i = 0; i < vehicleCount; i++) {
    const Vehicle &v = vehicles[i];
    int vx, vy;
    mapXY(mx, my, v.lat, v.lon, vx, vy);
    drawMarker(vx, vy, v.kind, v.bearing);
    label(vx + 9, vy + 13, v.route);
  }
  int ly = my + 14, lx = mx + 8;
  canvas.fillRect(mx + 1, my + 1, 220, 19, WHITE);
  canvas.drawLine(mx, my + 20, mx + 221, my + 20, BLACK);
  canvas.drawLine(mx + 221, my, mx + 221, my + 20, BLACK);
  text.setFont(u8g2_font_luRS08_te);
  drawMarker(lx + 4, ly - 4, TRAM, -1);
  drawText(lx + 14, ly, "tramvajs");
  drawMarker(lx + 76, ly - 4, TROL, -1);
  drawText(lx + 86, ly, "trolejbuss");
  drawMarker(lx + 152, ly - 4, BUS, -1);
  drawText(lx + 162, ly, "autobuss");
  if (!source(S_GPS).okAt) { text.setFont(u8g2_font_luRS10_te); label(mx + 120, my + 200, "nav datu par atrašanās vietām"); }
}

// ---------- electricity ----------

void mPower(int x, int y) {
  header(x, y, "Elektrības cena", "Nord Pool LV, bez PVN");
  if (!price.ok) return notLoaded(x, y, "Cenas vēl nav ielādētas.");
  int nowI = (int)((time(nullptr) - price.start) / 3600);
  nowI = constrain(nowI, 0, price.hours - 1);
  // the cheapest 3 hours in a row from now on
  int best = -1;
  float bestAvg = 1e9;
  for (int i = nowI; i + 3 <= price.hours; i++) {
    float a = (price.hour[i] + price.hour[i + 1] + price.hour[i + 2]) / 3;
    if (a < bestAvg) { bestAvg = a; best = i; }
  }
  text.setFont(u8g2_font_luBS14_te);
  drawText(x + 12, y + 64, "Tagad " + num1(price.hour[nowI] / 10) + " c/kWh");
  text.setFont(u8g2_font_luRS12_te);
  if (best >= 0) {
    String day = best >= 24 ? "rīt " : "";
    String s = "Lētāk: " + day + two(best % 24) + ":00-" + two((best + 3) % 24) + ":00 (" + num1(bestAvg / 10) + " c)";
    drawText(x + 12, y + 88, s);
  }
  // bars: from now to the end of the data, at most 36 hours
  int i0 = max(0, nowI - 2), n = min(price.hours - i0, 36);
  float lo = 0, hi = 1;
  for (int k = 0; k < n; k++) { lo = min(lo, price.hour[i0 + k]); hi = max(hi, price.hour[i0 + k]); }
  int x0 = x + 14, x1 = x + 386, top = y + 102, bottom = y + 210;
  float bw = (x1 - x0) / (float)n;
  int zero = bottom - (int)((0 - lo) / (hi - lo) * (bottom - top));
  for (int k = 0; k < n; k++) {
    int i = i0 + k, bx = x0 + (int)(k * bw), w2 = max(1, (int)bw - 2);
    int py = bottom - (int)((price.hour[i] - lo) / (hi - lo) * (bottom - top));
    int ya = min(py, zero), h = max(1, abs(zero - py));
    if (i < nowI) fillGrey(bx, ya, w2, h, 4);
    else if (best >= 0 && i >= best && i < best + 3) { canvas.drawRect(bx, ya, w2, h, BLACK); }
    else canvas.fillRect(bx, ya, w2, h, BLACK);
    if (i == nowI) canvas.fillTriangle(bx + w2 / 2, ya - 3, bx + w2 / 2 - 5, ya - 11, bx + w2 / 2 + 5, ya - 11, BLACK);
    text.setFont(u8g2_font_luRS08_te);
    if (i % 6 == 0) drawText(bx, bottom + 13, two(i % 24));
    if (i % 24 == 0 && i > 0) { for (int yy = top; yy < bottom; yy += 3) canvas.drawPixel(bx - 1, yy, BLACK); drawText(bx + 2, top + 8, "rīt"); }
  }
  canvas.drawFastHLine(x0, zero, x1 - x0, BLACK);
  text.setFont(u8g2_font_luRS08_te);
  drawRight(x1, bottom + 26, price.hours > 24 ? "ar rītdienu" : "rītdienas cenas ap 14:00");
  drawText(x0, bottom + 26, "tukšie stabiņi: lētākās stundas");
}

// ---------- planes ----------

void mPlanes(int x, int y) {
  header(x, y, "Lidmašīnas virs Rīgas", source(S_PLANES).okAt ? String(planeCount) + " gaisā, " + hhmm(source(S_PLANES).okAt) : "");
  int cx = x + 110, cy = y + 140, r = 92;
  float s = r / PLANE_KM;
  auto toXY = [&](float lat, float lon, int &px, int &py) {
    float dx, dy;
    kmFromHome(lat, lon, dx, dy);
    px = cx + (int)(dx * s);
    py = cy - (int)(dy * s);
  };
  // the coast and borders inside the circle
  for (int i = 0; i < LV_BORDER_N; i++) {
    int ax, ay, bx, by;
    toXY(LV_BORDER[i][1], LV_BORDER[i][0], ax, ay);
    toXY(LV_BORDER[(i + 1) % LV_BORDER_N][1], LV_BORDER[(i + 1) % LV_BORDER_N][0], bx, by);
    if (hypot(ax - cx, ay - cy) < r && hypot(bx - cx, by - cy) < r) canvas.drawLine(ax, ay, bx, by, BLACK);
  }
  canvas.drawCircle(cx, cy, r, BLACK);
  for (int a = 0; a < 360; a += 6) canvas.drawPixel(cx + (int)(r / 2 * cos(a * PI / 180)), cy + (int)(r / 2 * sin(a * PI / 180)), BLACK);
  text.setFont(u8g2_font_luRS08_te);
  drawText(cx + r / 2 + 2, cy - 2, "25 km");
  drawCenter(cx, cy - r + 11, "Z");
  canvas.fillCircle(cx, cy, 3, BLACK);
  int ax, ay;
  toXY(56.9236, 23.9711, ax, ay);  // Riga airport
  canvas.drawRect(ax - 3, ay - 3, 7, 7, BLACK);
  drawText(ax - 24, ay + 4, "RIX");
  toXY(56.95, 24.11, ax, ay);
  drawText(ax + 5, ay - 4, "Rīga");
  if (!source(S_PLANES).okAt) {
    text.setFont(u8g2_font_luRS10_te);
    drawWrapped(x + 216, y + 70, 172, 16, "Dati vēl nav ielādēti (OpenSky).");
    return;
  }
  for (int i = planeCount - 1; i >= 0; i--) {
    const Plane &p = planes[i];
    int px, py;
    toXY(p.lat, p.lon, px, py);
    float a = p.track * PI / 180;
    int tx = px + (int)(9 * sin(a)), ty = py - (int)(9 * cos(a));
    int lx = px + (int)(6 * sin(a + 2.5)), ly = py - (int)(6 * cos(a + 2.5));
    int rx = px + (int)(6 * sin(a - 2.5)), ry = py - (int)(6 * cos(a - 2.5));
    canvas.fillTriangle(tx, ty, lx, ly, rx, ry, BLACK);
    if (i < 6) { text.setFont(u8g2_font_luRS08_te); drawText(px + 6, py + 12, String(i + 1)); }
  }
  if (planeCount == 0) {
    text.setFont(u8g2_font_luRS12_te);
    drawWrapped(x + 216, y + 76, 172, 20, "Šobrīd neviena lidmašīna 50 km apkārtnē.");
    return;
  }
  for (int i = 0; i < planeCount && i < 6; i++) {
    const Plane &p = planes[i];
    int yy = y + 62 + i * 30;
    text.setFont(u8g2_font_luBS10_te);
    drawText(x + 216, yy, String(i + 1) + ". " + p.call);
    text.setFont(u8g2_font_luRS08_te);
    String alt = p.alt > 0 ? String((int)(lround(p.alt / 100) * 100)) + " m" : String("");
    String v = p.vrate > 2 ? " kāpj" : p.vrate < -2 ? " laižas" : "";
    drawText(x + 216, yy + 13, alt + v + ", " + String(lround(p.km)) + " km");
  }
}

// ---------- rain map ----------

bool insideLatvia(float lon, float lat) {
  bool c = false;
  for (int i = 0, j = LV_BORDER_N - 1; i < LV_BORDER_N; j = i++) {
    float xi = LV_BORDER[i][0], yi = LV_BORDER[i][1], xj = LV_BORDER[j][0], yj = LV_BORDER[j][1];
    if ((yi > lat) != (yj > lat) && lon < xi + (lat - yi) * (xj - xi) / (yj - yi)) c = !c;
  }
  return c;
}

void mRainMap(int x, int y) {
  header(x, y, "Nokrišņi Latvijā", rainMapOk ? "tagad, " + hhmm(source(S_RAINMAP).okAt) : "");
  const float LON0 = 20.95, LON1 = 28.3, LAT0 = 55.62, LAT1 = 58.12;
  const int mw = 300, mh = 188, mx = x + 10, my = y + 44;
  auto toXY = [&](float lon, float lat, int &px, int &py) {
    px = mx + (int)((lon - LON0) / (LON1 - LON0) * mw);
    py = my + (int)((LAT1 - lat) / (LAT1 - LAT0) * mh);
  };
  static const uint8_t BAYER[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};
  if (rainMapOk) {
    for (int by = 0; by < mh; by += 3)
      for (int bx = 0; bx < mw; bx += 3) {
        float lon = LON0 + (bx + 1.5) / mw * (LON1 - LON0), lat = LAT1 - (by + 1.5) / mh * (LAT1 - LAT0);
        if (!insideLatvia(lon, lat)) continue;
        // inverse-distance weighting of the nearby points
        float sw = 0, sr = 0, ss = 0;
        for (int i = 0; i < RAIN_GRID_N; i++) {
          float dx = (RAIN_GRID[i][1] - lon) * 0.55, dy = RAIN_GRID[i][0] - lat, d2 = dx * dx + dy * dy;
          if (d2 > 0.25) continue;
          float wgt = 1 / (d2 + 0.002);
          sw += wgt;
          sr += wgt * rainAt[i];
          ss += wgt * (snowAt[i] ? 1 : 0);
        }
        if (sw == 0) continue;
        float r = sr / sw;
        bool snow = ss / sw > 0.5;
        int level = r < 0.03 ? 0 : r < 0.25 ? 4 : r < 1 ? 8 : 13;  // of 16 dots
        if (!level) continue;
        for (int j = 0; j < 3; j++)
          for (int i = 0; i < 3; i++) {
            int px = bx + i, py = by + j;
            bool on = snow ? ((px + py) % (level >= 8 ? 3 : 5) == 0) : BAYER[py & 3][px & 3] < level;
            if (on) canvas.drawPixel(mx + px, my + py, BLACK);
          }
      }
  }
  for (int i = 0; i < LV_BORDER_N; i++) {
    int ax, ay, bx, by;
    toXY(LV_BORDER[i][0], LV_BORDER[i][1], ax, ay);
    toXY(LV_BORDER[(i + 1) % LV_BORDER_N][0], LV_BORDER[(i + 1) % LV_BORDER_N][1], bx, by);
    canvas.drawLine(ax, ay, bx, by, BLACK);
    canvas.drawLine(ax + 1, ay, bx + 1, by, BLACK);
  }
  int rx, ry;
  toXY(24.11, 56.95, rx, ry);
  canvas.fillCircle(rx, ry, 4, BLACK);
  text.setFont(u8g2_font_luBS10_te);
  label(rx + 7, ry + 4, "Rīga");
  // legend
  int lx = x + 318, ly = y + 60;
  text.setFont(u8g2_font_luRS10_te);
  const char *names[4] = {"vājš", "mērens", "stiprs", "sniegs"};
  const int levels[4] = {4, 8, 13, 8};
  for (int k = 0; k < 4; k++) {
    int yy = ly + k * 30;
    canvas.drawRect(lx, yy, 18, 18, BLACK);
    for (int j = 1; j < 17; j++)
      for (int i = 1; i < 17; i++)
        if (k == 3 ? ((i + j) % 3 == 0) : BAYER[j & 3][i & 3] < levels[k]) canvas.drawPixel(lx + i, yy + j, BLACK);
    drawText(lx + 24, yy + 14, names[k]);
  }
  if (!rainMapOk) { text.setFont(u8g2_font_luRS10_te); drawText(x + 60, y + 150, "Dati vēl nav ielādēti."); }
  else {
    int wet = 0;
    for (int i = 0; i < RAIN_GRID_N; i++) wet += rainAt[i] >= 0.03;
    text.setFont(u8g2_font_luRS08_te);
    drawWrapped(lx, y + 194, 72, 12, wet == 0 ? "Visur sauss" : "Līst " + String(wet * 100 / RAIN_GRID_N) + "% vietu");
  }
}

// ---------- home ----------

void mToday(int x, int y) {
  text.setFont(u8g2_font_luBS24_te);
  drawText(x + 12, y + 44, WEEKDAYS[now.tm_wday]);
  text.setFont(u8g2_font_luBS18_te);
  drawText(x + 12, y + 76, String(now.tm_mday) + ". " + MONTHS[now.tm_mon] + " " + (now.tm_year + 1900));
  // ISO week number
  auto weeksIn = [](int yr) {
    auto p = [](int v) { return (v + v / 4 - v / 100 + v / 400) % 7; };
    return 52 + (p(yr) == 4 || p(yr - 1) == 3);
  };
  int year = now.tm_year + 1900, wday = now.tm_wday == 0 ? 7 : now.tm_wday;
  int week = (now.tm_yday + 1 - wday + 10) / 7;
  if (week < 1) week = weeksIn(year - 1);
  else if (week > weeksIn(year)) week = 1;
  text.setFont(u8g2_font_luRS12_te);
  drawRight(x + 388, y + 44, String(week) + ". nedēļa");
  canvas.fillRect(x + 12, y + 88, 376, 2, BLACK);
  String names = nameDaysFor(now.tm_mon + 1, now.tm_mday);
  text.setFont(u8g2_font_luRS10_te);
  drawText(x + 12, y + 112, "Vārda dienu svin");
  text.setFont(u8g2_font_luBS14_te);
  drawWrapped(x + 12, y + 136, 376, 22, names.isEmpty() ? String("neviens") : names, y + 182);
  if (w.ok) {
    int len = toMin(w.set[1]) - toMin(w.rise[1]);
    text.setFont(u8g2_font_luRS12_te);
    drawText(x + 12, y + 226, "Saule " + String(w.rise[1]) + "-" + w.set[1] + " · diena " + len / 60 + " h " + len % 60 + " min");
  }
}

void mSeason(int x, int y) {
  header(x, y, "Sezonā " + String(MONTHS_GEN[now.tm_mon]));
  const SeasonMonth &s = SEASON[now.tm_mon];
  int yy = y + 62;
  auto block = [&](const char *title, const char *list) {
    text.setFont(u8g2_font_luBS10_te);
    drawText(x + 12, yy, title);
    text.setFont(u8g2_font_luRS12_te);
    yy = drawWrapped(x + 12, yy + 20, 376, 19, list, y + 232) + 6;
  };
  block("Dārzeņi", s.veg);
  block("Augļi un ogas", s.fruit);
  if (yy < y + 210) block("Vēl", s.other);
}

void mJobs(int x, int y) {
  header(x, y, "Apkope un termiņi");
  if (cfg.jobCount == 0) return notLoaded(x, y, "Pievieno darbus telefona lapā: katla apkope, filtra maiņa, auto serviss...");
  int order[MAX_JOBS];
  for (int i = 0; i < cfg.jobCount; i++) order[i] = i;
  for (int a = 1; a < cfg.jobCount; a++)
    for (int b = a; b > 0 && strcmp(cfg.jobs[order[b]].date, cfg.jobs[order[b - 1]].date) < 0; b--) { int t = order[b]; order[b] = order[b - 1]; order[b - 1] = t; }
  for (int k = 0; k < cfg.jobCount && k < 6; k++) {
    const Job &j = cfg.jobs[order[k]];
    int yy = y + 66 + k * 29, d = daysUntil(j.date);
    String when = d < 0 ? "nokavēts " + String(-d) + " d." : d == 0 ? String("šodien") : d == 1 ? String("rīt") : d < 60 ? "pēc " + String(d) + " d." : "pēc " + String(d / 30) + " mēn.";
    text.setFont(u8g2_font_luBS12_te);
    int ww = textW(when);
    if (d <= 0) { canvas.fillRect(x + 388 - ww - 8, yy - 16, ww + 8, 21, BLACK); drawInverted(x + 384 - ww, yy, when); }
    else if (d <= 14) { canvas.drawRect(x + 388 - ww - 8, yy - 16, ww + 8, 21, BLACK); drawText(x + 384 - ww, yy, when); }
    else { text.setFont(u8g2_font_luRS12_te); drawRight(x + 384, yy, when); }
    text.setFont(u8g2_font_luRS12_te);
    String name = j.name;
    while (textW(name) > 376 - ww - 70 && name.length() > 3) name.remove(name.length() - 1);
    drawText(x + 12, yy, name);
  }
}

// QR code: the ESP32 core has one built in.
#ifndef HOST_PREVIEW
#include <qrcode.h>
#endif
int qrX, qrY, qrBox, qrScale;
void qrDraw(esp_qrcode_handle_t q) {
  int n = esp_qrcode_get_size(q);
  qrScale = max(1, qrBox / (n + 2));
  int ox = qrX + (qrBox - n * qrScale) / 2, oy = qrY + (qrBox - n * qrScale) / 2;
  for (int j = 0; j < n; j++)
    for (int i = 0; i < n; i++)
      if (esp_qrcode_get_module(q, i, j)) canvas.fillRect(ox + i * qrScale, oy + j * qrScale, qrScale, qrScale, BLACK);
}
bool drawQr(int x, int y, int box, const String &payload) {
  qrX = x; qrY = y; qrBox = box;
  esp_qrcode_config_t c = ESP_QRCODE_CONFIG_DEFAULT();
  c.display_func = qrDraw;
  c.max_qrcode_version = 10;
  c.qrcode_ecc_level = ESP_QRCODE_ECC_MED;
  return esp_qrcode_generate(&c, payload.c_str()) == 0;
}

String wifiEscape(const char *s) {
  String o;
  for (; *s; s++) {
    if (strchr("\\;,:\"", *s)) o += '\\';
    o += *s;
  }
  return o;
}

void mGuestWifi(int x, int y) {
  if (!cfg.guestSsid[0]) {
    header(x, y, "Viesu Wi-Fi");
    return notLoaded(x, y, "Ieraksti viesu tīkla nosaukumu un paroli telefona lapā.");
  }
  String payload = String("WIFI:T:") + (cfg.guestPass[0] ? "WPA" : "nopass") + ";S:" + wifiEscape(cfg.guestSsid) + ";P:" + wifiEscape(cfg.guestPass) + ";;";
  drawQr(x + 8, y + 8, 224, payload);
  int tx = x + 240;
  text.setFont(u8g2_font_luBS18_te);
  drawText(tx, y + 44, "Viesu Wi-Fi");
  text.setFont(u8g2_font_luRS10_te);
  drawText(tx, y + 80, "Tīkls");
  text.setFont(u8g2_font_luBS12_te);
  drawWrapped(tx, y + 100, 150, 18, cfg.guestSsid, y + 130);
  if (cfg.guestPass[0]) {
    text.setFont(u8g2_font_luRS10_te);
    drawText(tx, y + 140, "Parole");
    text.setFont(u8g2_font_luBS12_te);
    String p = cfg.guestPass;
    int yy = y + 160;
    while (p.length() && yy < y + 200) {  // break long passwords by characters
      int k = p.length();
      while (k > 1 && textW(p.substring(0, k)) > 150) k--;
      drawText(tx, yy, p.substring(0, k));
      p = p.substring(k);
      yy += 18;
    }
  }
  text.setFont(u8g2_font_luRS10_te);
  drawWrapped(tx, y + 214, 150, 14, "Notēmē kameru uz koda");
}

void mBudget(int x, int y) {
  int daysInMonth = (int)(daysFromCivil(now.tm_year + 1900 + (now.tm_mon == 11), (now.tm_mon + 1) % 12 + 1, 1) -
                          daysFromCivil(now.tm_year + 1900, now.tm_mon + 1, 1));
  int left = daysInMonth - now.tm_mday + 1;
  header(x, y, "Budžets: " + String(MONTHS[now.tm_mon]), "vēl " + String(left) + (left == 1 ? " diena" : " dienas"));
  char thisMonth[8];
  snprintf(thisMonth, sizeof thisMonth, "%04d-%02d", now.tm_year + 1900, now.tm_mon + 1);
  if (!budget.ok && !cfg.budgetUrl[0]) return notLoaded(x, y, "Atver Rīts lietotni telefonā: tā atsūtīs budžetu. Vai ieliec Google Sheet saiti telefona lapā.");
  if (!budget.ok) return notLoaded(x, y, "Tabula vēl nav ielādēta: " + source(S_BUDGET).error);
  if (strcmp(budget.month, thisMonth) != 0) return notLoaded(x, y, "Jauns mēnesis: atver Rīts lietotni, lai atjauninātu budžetu.");
  float rest = budget.total - budget.spent;
  text.setFont(u8g2_font_logisoso50_tn);
  String n = String(lround(rest));
  drawText(x + 12, y + 108, n);
  int nw = textW(n);
  text.setFont(u8g2_font_luBS18_te);
  drawText(x + 20 + nw, y + 108, "€");
  text.setFont(u8g2_font_luRS12_te);
  drawText(x + 50 + nw, y + 80, rest >= 0 ? "atlikuši" : "pārtērēti");
  drawText(x + 50 + nw, y + 104, "no " + String(lround(budget.total)) + " €");
  int bx = x + 12, by = y + 126, bw = 376, bh = 22;
  canvas.drawRect(bx, by, bw, bh, BLACK);
  float frac = budget.total > 0 ? constrain(budget.spent / budget.total, 0.0f, 1.0f) : 1;
  canvas.fillRect(bx, by, (int)(bw * frac), bh, BLACK);
  int dayX = bx + bw * (now.tm_mday - 1) / daysInMonth;  // where spending "should" be today
  canvas.fillTriangle(dayX, by + bh + 2, dayX - 6, by + bh + 10, dayX + 6, by + bh + 10, BLACK);
  text.setFont(u8g2_font_luRS10_te);
  drawText(bx, by + bh + 24, "Iztērēti " + String(lround(budget.spent)) + " € (" + String(lround(frac * 100)) + "%), trīsstūris: šodienas vieta mēnesī");
  text.setFont(u8g2_font_luBS12_te);
  if (rest > 0) drawText(bx, y + 222, "Var tērēt ~" + String(lround(rest / left)) + " € dienā");
  else drawText(bx, y + 222, "Budžets ir izsmelts");
}

void mEmpty(int, int) {}

// ---------- the list the phone chooses from ----------

struct Module { const char *id, *group, *name, *desc; uint16_t sources; bool live; void (*draw)(int, int); };
const Module MODULES[] = {
  {"now", "Weather", "Weather now", "Temperature, feels-like, wind and the next 12 hours", S_WEATHER, false, mNow},
  {"wear", "Weather", "What to wear", "Clothes, umbrella, boots, ice, sunscreen, reflector", S_WEATHER, false, mWear},
  {"chart", "Weather", "Next 12 hours", "Temperature line with rain bars", S_WEATHER, false, mChart},
  {"rain2h", "Weather", "Rain in the next 2 hours", "15-minute steps: \"Dry until 08:45, then light rain\"", S_WEATHER, false, mRain2h},
  {"tomorrow", "Weather", "Tomorrow at 08:00", "Temperature and what to wear for the morning", S_WEATHER, false, mTomorrow},
  {"yesterday", "Weather", "Compared with yesterday", "\"3° colder than yesterday\" with both days charted", S_WEATHER, false, mYesterday},
  {"warnings", "Weather", "Weather warnings", "Official warnings for Riga (LVGMC via Meteoalarm)", S_WARN, false, mWarnings},
  {"rainmap", "Weather", "Rain map of Latvia", "Where it is raining or snowing right now", S_RAINMAP, false, mRainMap},
  {"air", "Air", "Air quality", "European AQI, PM2.5, when to air the flat", S_AIR, false, mAir},
  {"pollen", "Air", "Pollen", "Alder, birch, grass, mugwort, ragweed", S_AIR, false, mPollen},
  {"cycling", "Outside", "Cycling score", "Wind, rain, cold and dark in one number", S_WEATHER, false, mCycling},
  {"departures", "Transport", "Departures", "Clock times from your four stops", S_DEPS, true, mDepartures},
  {"leaveby", "Transport", "Leave-by", "When to walk out to catch the next one", S_DEPS, true, mLeaveBy},
  {"map", "Transport", "Live transit map", "Buses, trolleybuses and tram 11 near home", S_DEPS | S_GPS, true, mMap},
  {"planes", "Outside", "Planes over Riga", "Aircraft within 50 km, with height", S_PLANES, false, mPlanes},
  {"power", "Home", "Cheapest electricity", "Nord Pool price today and tomorrow", S_PRICE, false, mPower},
  {"budget", "Home", "Budget left", "Sent by the Rits phone app, or from a Google Sheet", S_BUDGET, false, mBudget},
  {"jobs", "Home", "Maintenance dates", "Boiler check, filters, car service", 0, false, mJobs},
  {"guestwifi", "Home", "Guest Wi-Fi QR", "Guests scan to join", 0, false, mGuestWifi},
  {"today", "Calendar", "Date and name days", "Weekday, week number, name days, daylight", S_WEATHER, false, mToday},
  {"season", "Calendar", "In season now", "Latvian vegetables, fruit and berries this month", 0, false, mSeason},
  {"empty", "Other", "Empty", "Leave this quarter blank", 0, false, mEmpty},
};
const int MODULE_COUNT = sizeof(MODULES) / sizeof(MODULES[0]);

const Module &moduleFor(const char *id) {
  for (const Module &m : MODULES)
    if (strcmp(m.id, id) == 0) return m;
  return MODULES[MODULE_COUNT - 1];
}

const int QX[4] = {0, 400, 0, 400}, QY[4] = {0, 0, 240, 240};

void drawQuarter(int q) {
  canvas.fillRect(QX[q], QY[q], QW, QH, WHITE);
  moduleFor(cfg.layout[q]).draw(QX[q], QY[q]);
}

void drawAwayBadge();

void drawDividers() {
  canvas.drawFastVLine(399, 8, 464, BLACK);
  canvas.drawFastHLine(8, 239, 784, BLACK);
  drawAwayBadge();
}

void drawAll() {
  canvas.fillScreen(WHITE);
  for (int q = 0; q < 4; q++) drawQuarter(q);
  drawDividers();
}

void drawMessage(const String &title, const String &detail) {
  canvas.fillScreen(WHITE);
  text.setFont(u8g2_font_luBS24_te);
  drawText(40, 200, title);
  text.setFont(u8g2_font_luRS14_te);
  drawWrapped(40, 240, 720, 26, detail);
}
