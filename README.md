# Rīts

One Android app for the home: the e-ink wall display, the TV launcher ([TV_launchers](https://github.com/emilsdanusevics-boojah/TV_launchers)) and a budget built from bank statements.

## Tabs

- **Home:** this month's budget, a live picture of the e-ink display with a Refresh button, and the TV: switch launcher, start and stop kitchen timers.
- **Budget:** import statements, see where the money went, set monthly budgets.
  - **Revolut:** the CSV or Excel statement. Only completed transactions count; top-ups, currency exchanges and savings moves count as transfers, not spending.
  - **Citadele:** the XML statement (FiDAViSta or ISO 20022 camt.053) is read automatically. For a CSV or Excel export the app asks once which column is the date, payee and amount, then remembers.
  - Overlapping statements are fine: transactions already imported are skipped, even across formats.
  - Categories come from built-in rules for common Latvian payees, plus your own: change a transaction's category and tick "Do the same for everything containing…".
  - Everything stays on the phone, in the app's private files. Settings can save and restore a backup.
- **Display:** the e-ink display's own control page (choose the four quarters, refresh, settings, firmware update).
- **TV:** the TV launcher's own phone page (port 8765).

## Night pause and battery warnings

Settings → **Night pause**: the display doesn't update between these hours (01:00–05:00 by default). With **Sleep during the pause** it also switches its Wi-Fi off until the morning, to save battery. It shows "Nakts pauze līdz 05:00" before it goes, and the app and phone page can't reach it until then.

Settings → **Warnings** (on by default): the app checks the display every 30 minutes in the background and notifies you when:
- its battery is low (needs a battery sensor, below), at most once every 12 hours;
- it hasn't answered for 45 minutes while your phone is on the same Wi-Fi. This is the only warning a USB power bank can give, because the display can't measure a power bank.

**Battery sensor** (firmware 1.3, display page → Settings → Battery): for a LiPo or 18650 cell that powers the board through a charger/boost module. Wire two equal resistors (100 kΩ) from the battery's + to GND, with the middle to a free ADC pin (GPIO 35 by default; 32–36 or 39 also work). Choose that pin on the page. Below the warning level (20%), the display shows "Zema baterija" in the middle and the app notifies you. Nearly empty (3.45 V), it shows "Baterija gandrīz tukša" and switches off. It checks every 30 minutes and starts again once the battery is charged (above 3.65 V).

## NFC stickers

Stickers switch the display. The app writes them: Display tab → **NFC stickers** → **Write**, then hold a sticker to the back of the phone. Each holds a `rits://tap/…` link. Tapping one with an unlocked phone that has the app sends it to the display, shows ✓ for two seconds and goes back to whatever was on screen.

- **Front door:** away mode on when you leave, off when you're back. While away, the display refreshes less often (every hour by default), has no live transport updates, shows "Prom kopš 21:30" in the middle, and can switch to a saved layout. Coming back puts your usual quarters back and fetches fresh data.
- **Live transport map:** the whole screen becomes the transport map for 10 minutes, redrawn every 30 seconds without flashing. Tap again to stop early.
- **A saved layout** ("Morning", "Guests"…): save the current quarters under **Saved layouts** on the Display tab, then write a sticker for it.

Phones without the app can use `http://<display address>/tap/door` (and so on) instead: copy it from the display's page in a browser and write it with an app like NFC Tools. Tapping then opens a small page in the browser. Give the display a fixed address in the router so these keep working. Ordinary stickers don't work on metal; use on-metal tags there.

Settings → **Find on Wi-Fi** looks for the display (port 80) and the TV launcher (port 8765) on the phone's network.

## Budget on the e-ink display

With display firmware 1.1 or later (1.2 for NFC stickers, 1.3 for battery and night sleep), the app sends this month's total budget and what's spent to `POST http://<display>/api/budget` (`{"month":"2026-12","total":1500,"spent":886.78}`). Choose the **Budget left** quarter on the Display tab to show it.

## How it's built

A single `WebView` (`src/com/rits/home/MainActivity.java`) shows `assets/app/index.html`. The Display and TV tabs embed the devices' pages in iframes. The page reaches the devices for Home through the `Native` bridge (plain HTTP on the home network, so no CORS problems), and stores the budget through it in the app's files.

The page also runs in a desktop browser for testing, with `localStorage` instead of the bridge. `samples/` has made-up statements in each format.

## Build

Like the TV launcher, without Gradle (Debian/Ubuntu packages: `aapt dalvik-exchange apksigner zipalign android-sdk-platform-23 openjdk`):

```sh
./build.sh     # -> Rits.apk
```

`build.sh` creates `release.keystore` if there isn't one. Keep it outside the repository (it's ignored here): Android only installs an update signed with the same key as the installed app.

## Install

Open `Rits.apk` on the phone and allow installs from that source. Requires Android 8.0 or later.

## Display firmware

`firmware/Rits_Panel/` is the firmware for the e-ink display: a Waveshare 7.5" V2 (800×480, black and white) on the Waveshare ESP32 e-Paper driver board. The screen is split into four quarters, and each one shows a module you choose on the phone page: weather, rain, departures, electricity prices, budget and more.

**First upload (USB, Arduino IDE):**

1. Install the board support: **esp32** by Espressif (Boards Manager).
2. Install the libraries: **GxEPD2**, **U8g2_for_Adafruit_GFX**, **ArduinoJson** (7.x), **Adafruit GFX Library**.
3. Open `firmware/Rits_Panel/Rits_Panel.ino` and set `WIFI_SSID` and `WIFI_PASS` near the top. Don't commit your real Wi-Fi details: this repository is public.
4. Board: **ESP32 Dev Module**. Partition Scheme: **Minimal SPIFFS (1.9MB APP with OTA/190KB SPIFFS)**. Choose the port, then Upload.

**After that, over Wi-Fi:** open `http://rits.local/` (or the IP address on the boot screen) for the control page. Use **Export compiled binary** in the Arduino IDE, then upload the `.bin` under **Firmware update**. The display also appears as the network port **rits** in the Arduino IDE.

Settings (layout, saved layouts, refresh times, quiet hours, guest Wi-Fi, budget sheet, away mode) are saved on the board, so updates keep them.

The board's API, for the app or your own scripts: `GET /api/state`, `POST /api/layout`, `/api/settings`, `/api/refresh`, `/api/budget`, `/api/presets` (`{"op":"save","name":"Morning"}`, `delete`, `apply`), `/api/tap` (`{"tag":"door"}`, `"away"`, `"home"`, `"livemap"`, `"layout/3"`), and `GET /tap/<tag>` for stickers opened in a browser.
