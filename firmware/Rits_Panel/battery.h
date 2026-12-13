// Battery level, for a single-cell LiPo or 18650 measured through a voltage divider:
//   battery + ── 100 kΩ ──┬── 100 kΩ ── GND
//                         └── ADC pin (GPIO 35 by default; any of 32–36, 39)
// Off until a pin is chosen on the phone page. A USB power bank can't be measured this way;
// the Rīts app instead warns when the display stops answering.
#pragma once

struct BatteryState { bool ok = false; float volts = 0; int percent = 0; } battery;

// Resting voltage to charge for a LiPo cell (rough: the voltage sags under Wi-Fi load).
int lipoPercent(float v) {
  static const float V[] = {3.30, 3.50, 3.60, 3.70, 3.75, 3.80, 3.85, 3.90, 4.00, 4.10, 4.20};
  static const int P[] = {0, 3, 10, 22, 32, 42, 52, 62, 78, 90, 100};
  if (v <= V[0]) return 0;
  for (int i = 1; i < 11; i++)
    if (v <= V[i]) return P[i - 1] + (int)((v - V[i - 1]) / (V[i] - V[i - 1]) * (P[i] - P[i - 1]));
  return 100;
}

void readBattery() {
  if (!cfg.batteryPin) { battery.ok = false; return; }
#ifndef HOST_PREVIEW
  uint32_t mv = 0;
  for (int i = 0; i < 16; i++) mv += analogReadMilliVolts(cfg.batteryPin);
  float v = mv / 16 / 1000.0f * cfg.batteryRatio;
#else
  float v = getenv("BATV") ? atof(getenv("BATV")) : 3.9;
#endif
  if (v < 2.5f || v > 4.6f) { battery.ok = false; battery.volts = v; return; }  // nothing connected, or wrong pin/ratio
  battery.volts = battery.ok ? battery.volts * 0.7f + v * 0.3f : v;  // smooth out Wi-Fi dips
  battery.ok = true;
  battery.percent = lipoPercent(battery.volts);
}

bool isBatteryLow() { return battery.ok && battery.percent <= cfg.batteryLow; }
bool isBatteryEmpty(float below = 3.45f) { return battery.ok && battery.volts < below; }

void drawBatteryIcon(int x, int y, int w, int h, int percent) {
  canvas.drawRect(x, y, w, h, BLACK);
  canvas.drawRect(x + 1, y + 1, w - 2, h - 2, BLACK);
  canvas.fillRect(x + w, y + h / 4, max(3, w / 14), h / 2, BLACK);
  canvas.fillRect(x + 4, y + 4, (w - 8) * constrain(percent, 0, 100) / 100, h - 8, BLACK);
}

// Shown before the board sleeps with an empty battery; e-paper keeps it with no power at all.
void drawBatteryEmpty() {
  canvas.fillScreen(WHITE);
  drawBatteryIcon(300, 120, 200, 90, 3);
  text.setFont(u8g2_font_luBS24_te);
  drawCenter(400, 280, "Baterija gandrīz tukša");
  text.setFont(u8g2_font_luRS14_te);
  drawCenter(400, 320, "Pievieno lādētāju. Ekrāns atsāksies pats.");
  text.setFont(u8g2_font_luRS10_te);
  drawCenter(400, 360, String(battery.volts, 2) + " V");
}
