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

Settings → **Find on Wi-Fi** looks for the display (port 80) and the TV launcher (port 8765) on the phone's network.

## Budget on the e-ink display

With display firmware 1.1 or later, the app sends this month's total budget and what's spent to `POST http://<display>/api/budget` (`{"month":"2026-12","total":1500,"spent":886.78}`). Choose the **Budget left** quarter on the Display tab to show it.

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
