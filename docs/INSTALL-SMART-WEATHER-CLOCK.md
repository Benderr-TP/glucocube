# Installing GlucoCube on a "Smart Weather Clock"

This guide covers the unbranded ESP8266 desk clocks sold as **"Smart Weather Clock"** or **"Mini Clock"**. Each is a small cube with a 1.54" 240×240 colour screen, powered over USB-C. You can install GlucoCube on them from a browser, without opening the case.

It was tested on two units sold as the TAPDRA "Mini Clock", whose stock firmware has an **ElegantOTA** update page.

> **Not a medical device.** GlucoCube can show old, delayed or missing data. Keep using the Dexcom app and its alarms. Never use the clock for treatment decisions.

> **There is no way back to the stock firmware** unless you first save a copy of it over a serial cable (see [Recovery](#recovery)). The manufacturer does not publish it.

## What you need

- The clock, set up with its stock firmware and joined to your 2.4 GHz WiFi. Note the IP address it shows in the top-left corner of the screen.
- A computer on the same WiFi.
- The GlucoCube file for this clock: **`glucocube-<version>.bin.gz`** from the releases page. Use the compressed `.bin.gz` file. The stock update page only has room for about 550 KB, and the uncompressed `.bin` is bigger.
- The Dexcom account login of the person wearing the sensor (the login in their own Dexcom app, not a Follow account), with **Share** turned on in their app.

## Step 1: Check that you have the right clock

Open `http://<clock's IP>/` in a browser. The stock page is titled **Smart Weather Clock**, with a GIF picker and theme settings.

![The stock Smart Weather Clock settings page](img/install/01-stock-home.jpg)

Then open `http://<clock's IP>/update`. You should see the **ElegantOTA** page with a chip ID and an **ESP8266** badge.

![The stock ElegantOTA update page, with Firmware selected and an ESP8266 badge](img/install/02-stock-update-page.jpg)

If the badge reads ESP32, or the update page looks different, stop. You have a different model, and the steps here may not apply.

## Step 2: Upload GlucoCube

1. On the ElegantOTA page, leave **Firmware** selected.
2. Click **Choose File** and pick `glucocube-<version>.bin.gz`. The upload starts as soon as you pick the file.

   ![The upload in progress at 35 percent](img/install/03-uploading.jpg)

3. Wait for **OTA Success**. This takes about 15 seconds. Keep the clock plugged in until it restarts.

   ![ElegantOTA reporting OTA Success](img/install/04-ota-success.jpg)

The clock restarts into GlucoCube. It leaves your WiFi for now, because GlucoCube has no settings yet.

## Step 3: First setup

The screen shows **Welcome to GlucoCube**:

![The GlucoCube setup screen: join the GlucoCube-Setup WiFi and open http://192.168.4.1](screens/09-setup.png)

1. On your phone, join the WiFi network **GlucoCube-Setup**. The settings page usually opens by itself. If it doesn't, open `http://192.168.4.1`.
2. Choose your WiFi network and enter its password.
3. Choose the glucose source:
   - **Dexcom Share:** enter the sensor wearer's Dexcom login and choose the account region.
   - **Nightscout or Gluroo:** enter the URL and the access token. In Gluroo they are under Menu > Settings > Global Connect (Nightscout). Then enter the correction factor, carb ratio, carb absorption time and scheduled basal from your pump profile. They drive the active carbs, the estimate and the forecast, so **replace the defaults with your own**. There is no insulin duration to enter: insulin on board comes from Gluroo, so the duration is set there.
4. Check the display settings, the glucose limits and when a reading counts as stale, then tap **Save and restart**.

![GlucoCube settings: WiFi and glucose source](img/install/05-settings-top.jpg)

![GlucoCube settings: Nightscout / Gluroo, carbs, insulin and forecast](img/install/05b-settings-nightscout.jpg)

![GlucoCube settings: units, time zone, daytime brightness and night dimming](img/install/06-settings-display.jpg)

![GlucoCube settings: glucose limits, settings password, Save and restart](img/install/07-settings-bottom.jpg)

After about 30 seconds the clock joins your WiFi, sets its clock, and shows the latest reading. It shows its address on screen while it starts. It also answers at `http://glucocube-<chip id>.local` on most networks, for example `http://glucocube-57d9dd.local`.

**Set a settings password** in the last section of the page. Without one, anyone on your WiFi can open the settings or upload firmware.

## Step 4: Adjust the screen

### Brightness and night dimming

- **Daytime brightness** changes the screen as you drag the slider, and saves when you let go.
- **Night dimming** uses a second brightness level between a start and an end time, for example 10% from 10:00 PM to 6:00 AM. 0% turns the screen off at night. These settings also apply and save straight away, with no restart.

### Screen upside down

GlucoCube turns the screen the right way up for these clocks by default. If yours is still upside down, open this address once:

```
http://<clock's IP>/api/panel?rot=0&save=1
```

`rot` can be 0, 1, 2 or 3 (quarter turns). The screen shows a test pattern for a few seconds, and `save=1` keeps the setting.

### No buttons

These clocks have no touch pad or button. Everything is set from the settings page.

## Updating GlucoCube later

Open **Update firmware** at the bottom of the settings page, or `http://<clock's IP>/update`. Choose the new `.bin` or `.bin.gz` and click **Upload**. Your settings are kept.

![The GlucoCube firmware update page](img/install/08-glucocube-update-page.jpg)

## Checking on the clock

`http://<clock's IP>/api/status` shows what the clock is doing, with no passwords in it:

![The status page: version, board, WiFi, Dexcom connected, latest value, free memory](img/install/09-status.jpg)

| Field | Meaning |
|---|---|
| `dexcom` | `connected`, `login failed`, `cannot reach Dexcom`, or `unexpected Dexcom response` |
| `sgv`, `readingAgeSeconds` | The latest value and how old it is |
| `brightnessNow` | The brightness in use (day or night level) |
| `resetReason` | Why the clock last restarted. Anything other than a power-on or software restart means a crash |
| `dexcomLast` | Details of the last Dexcom request, useful when reporting a problem |
| `nsLast` | Details of the last Nightscout/Gluroo request: `http` status, `sslError`, and memory before and during it |
| `treatments`, `basals`, `activeCarbs` | What came from Nightscout/Gluroo: boluses and carbs, basal rates, and the carbs still being absorbed |
| `bgDevice` | The uploader Nightscout names for the newest reading (Gluroo always says `gluroo`) |
| `iob`, `iobAgeSeconds`, `iobFetchedSeconds` | Gluroo's insulin on board, how old it is by Gluroo's own time, and when the clock last fetched it |

The clock's web pages pause for up to 20 seconds while it fetches, every 5 minutes. If a page doesn't load, try again a moment later.

## Troubleshooting

| What you see | What to do |
|---|---|
| The number is gray and crossed out, **NO NEW BG** | No new reading for 15 minutes (the stale setting). Check the sensor and the phone running the Dexcom or Gluroo app. The clock catches up by itself. After an hour the value shows as `---`. |
| **Cannot reach Nightscout** | Check the URL. `/api/status` → `nsLast` shows the details: `http` 401 means the token is wrong; -1 with an `sslError` means the secure connection failed. |
| Pill shows **0g \| 0u**, no boluses or basal | Nightscout/Gluroo has no pump or meal data for the last 8 hours. Check that the pump is syncing in the Gluroo app. |
| **IOB old** next to the pill | Gluroo's insulin on board is more than 10 minutes old by Gluroo's own time, or the clock could not fetch it. The pill is gray and the forecast is hidden until a fresh figure arrives. Check that Gluroo is getting pump data. |
| Pill shows **carbs only**, no estimate or forecast | The Nightscout site sends no insulin on board. The clock does not count IOB itself. |
| **Dexcom login failed** | The username or password is wrong, or it's a Follow account. Fix it in the settings. The clock stops trying until the settings change, so it can't lock the account. |
| **Can't join WiFi** or **WiFi lost** | After 3 minutes without WiFi, the clock opens the **GlucoCube-Setup** hotspot again while it keeps retrying. Join it to fix the WiFi settings. It closes by itself when WiFi comes back. |
| Backlight on, screen blank | The panel needs different SPI settings. Try `http://<clock's IP>/api/panel?mode=3&label=1`, or `mode=0`, and watch for a numbered test pattern. Add `&save=1` to the one that works. |
| Colours look wrong in a photo | Phone cameras often blow out this screen: red can photograph as orange and dark green as bright green. Judge the colours by eye. |

## Recovery

The USB-C port only supplies power. If an update leaves the clock unable to start, it can only be reflashed over its serial pads with a 3.3 V USB-to-serial adapter. The wiring, the backup command and the recovery steps are in [DEV-TEST-RECOVERY.md](DEV-TEST-RECOVERY.md).

If you might ever want the stock firmware back, back it up over serial **before** Step 2:

```sh
esptool.py --chip esp8266 read_flash 0 0x400000 stock-backup.bin
```
