# GlucoCube

**[Project page](https://vortecguy.github.io/glucocube/)** · [Download](../../releases/latest) · [Install guide](docs/INSTALL-SMART-WEATHER-CLOCK.md)

Open-source firmware that turns a **"Smart Weather Clock"** desk display into a glucose monitor. It shows the current value, the trend arrow, the change since the last reading, and a 3-hour graph. It reads either **Dexcom Share** directly (no server needed) or a **Nightscout** site, including **Gluroo Global Connect**. From Nightscout or Gluroo it also shows boluses, carbs, active carbs, insulin on board and a one-hour forecast.

<p>
<img src="docs/screens/02-rising.png" width="200" alt="169 mg/dL rising, with a 3-hour graph">
<img src="docs/screens/01-steady.png" width="200" alt="A steady in-range reading with the clock">
<img src="docs/screens/04-falling.png" width="200" alt="53 mg/dL falling fast, shown in red">
<img src="docs/screens/07-stale.png" width="200" alt="A 23-minute-old reading, grayed out and crossed through, with NO NEW BG">
</p>
<p>
<img src="docs/screens/20-gluroo-meal.png" width="200" alt="Gluroo: rising after a meal, 49 g active carbs and 7.5 u on board, forecast line and carb and insulin curves">
<img src="docs/screens/21-gluroo-correction.png" width="200" alt="Gluroo: coming down after a correction bolus, estimate 102">
<img src="docs/screens/22-gluroo-forecast-low.png" width="200" alt="Gluroo: a lot of insulin on board, the forecast runs low">
<img src="docs/screens/23-gluroo-stale.png" width="200" alt="Gluroo: no new reading for 23 minutes, value crossed out, carbs and insulin grayed, gap hatched">
</p>

> **Not a medical device.** GlucoCube is a hobby project. It is not approved or cleared by any regulator, and it is not affiliated with Dexcom, Gluroo, Nightscout or the clock's maker. It can show old, delayed or missing data. Never use it for treatment decisions or as your only alert. Keep using your Dexcom app and its alarms.

## The clock

The **"Smart Weather Clock"** (also sold as "Mini Clock") is an unbranded desk cube, about $11. It has a 1.54" 240×240 colour screen, an ESP8266 with 4 MB of flash, and USB-C for power. Its stock firmware shows the time, the weather and GIFs.

GlucoCube was tested on two TAPDRA "Mini Clock" units from [Walmart](https://www.walmart.com/ip/seort/5366534943?selectedSellerId=101340848). Their stock firmware has an **ElegantOTA** update page, which is how GlucoCube gets installed. The [install guide](docs/INSTALL-SMART-WEATHER-CLOCK.md) shows how to check that you have the same model.

## What it shows

- The latest value in its range colour: green in range, yellow low or high, red urgent. Values Dexcom reports as out of sensor range show as `LOW` or `HIGH`.
- The trend arrow (double arrows for fast changes) and the change since the previous reading.
- A 3-hour graph with your target range shaded.
- The time, and how old the reading is. Old data never looks current:
  - after 10 minutes the age turns orange;
  - after 15 minutes (adjustable) the value is gray and crossed out, the arrow is hidden, **NO NEW BG** shows how long it has been, and the empty stretch of the graph is hatched;
  - after an hour the value is not shown at all (`---`).

### With Nightscout or Gluroo

- **Boluses** hang from the top of the graph with their size; automatic ones are drawn smaller. **Carbs** sit at the bottom with their grams and food note.
- Under the value, a pill shows **active carbs | insulin on board**. IOB is always Gluroo's own figure: the clock never counts it, so the insulin duration is set in one place, Gluroo. The pill turns gray, with **IOB old**, when Gluroo's figure is more than 10 minutes old by Gluroo's own time. A Nightscout site that sends no IOB gets active carbs only, and no estimate or forecast.
- **est** is where BG ends up once the active carbs and insulin have acted: BG + active carbs × correction factor ÷ carb ratio − IOB × correction factor. You can check it by hand.
- The graph runs an hour past now with a dotted **forecast** line. Along the bottom, a pink area shows carbs being absorbed and a blue line shows insulin acting, including basal above or below your scheduled rate. The insulin follows a standard rapid-acting curve, scaled from now on so the insulin still to act equals Gluroo's IOB. Where carbs outpace insulin the gap is bright pink.
- Gluroo re-sends the last value with fresh timestamps while the phone is away from the sensor. GlucoCube spots these re-posts and ignores them, so a frozen value still counts as old.

> **The forecast and estimate depend on every carb being logged.** Unlogged snacks or drinks make them read low; exercise, illness and stress are not in them. They use the correction factor, carb ratio and basal schedule from the settings page: **enter your own** (the defaults are one person's pump profile). They are a picture, not a dosing tool.

The settings page has a daytime brightness and an optional night dimming schedule. Both apply as soon as you change them.

## Requirements

- 2.4 GHz WiFi, and one of:
- **Dexcom Share:** a Dexcom G6, G7 or ONE+ with **Share turned on** in the Dexcom app and at least one follower invited, plus the **sensor wearer's own Dexcom account** login (the one used in their Dexcom app). Follow app logins do not work.
- **Nightscout or Gluroo:** the site URL and an access token. In Gluroo: Menu > Settings > Global Connect (Nightscout). A Nightscout on your home network can use plain `http://`.

## Installing

Download `glucocube-<version>.bin.gz` from the [releases page](../../releases), or build it (see [Building](#building)). Then upload it through the clock's stock update page at `http://<clock's address>/update`.

The [install guide](docs/INSTALL-SMART-WEATHER-CLOCK.md) walks through every step with screenshots.

Before you start:

- There is **no way back to the stock firmware** unless you first back it up over a serial cable. The maker does not publish it.
- The USB-C port only supplies power. If an update ever goes wrong, recovery needs a 3.3 V USB-to-serial adapter wired to pads inside the case (see [Recovery](#recovery)).

## Setting up

1. On a phone, join the WiFi network **GlucoCube-Setup**. The settings page usually opens by itself. If it doesn't, open `http://192.168.4.1`.
2. Choose your WiFi network and enter its password.
3. Choose the glucose source. For Dexcom Share, enter the login and pick the account region (United States, or outside). For Nightscout or Gluroo, enter the URL and token, then your correction factor, carb ratio, carb absorption time and scheduled basal.
4. Choose units, clock format, time zone, brightness, glucose limits and when a reading counts as stale, then tap **Save and restart**.

Once the clock is on your WiFi, its screen shows its settings address, such as `http://192.168.1.50`. It also answers at `http://glucocube-<chip id>.local` on most networks. The chip ID is shown on the stock update page and in `/api/status`.

To move the clock to a different network, just change networks. After 3 minutes without WiFi, at start-up or later, it opens the **GlucoCube-Setup** hotspot again while it keeps retrying.

## Privacy and security

- Passwords are stored on the clock only. The settings page never sends saved passwords back to the browser.
- The connections to Dexcom and to Nightscout/Gluroo are encrypted, and server certificates are checked against the root certificates those services use (Google Trust Services for Dexcom; Amazon for Gluroo; Amazon, Starfield and Let's Encrypt for other Nightscout hosts).
- Anyone on your WiFi can open the settings page unless you set a **settings password** on it. Setting one is recommended.
- If Dexcom rejects the login (or Nightscout the token), GlucoCube stops trying until the settings change, so it cannot lock the account with repeated attempts.

## Building

Requires [PlatformIO](https://platformio.org/). To keep it inside the project: `python3 -m venv .venv && .venv/bin/pip install platformio`, then use `.venv/bin/pio` (git-ignored; `tools/check.sh` picks it up).

```sh
pio run                       # .pio/build/weather_clock/firmware.bin
gzip -9 -n -c .pio/build/weather_clock/firmware.bin > glucocube.bin.gz
```

The stock update page only has room for the compressed file. GlucoCube's own update page takes either file.

Tests and screen previews run on your computer with the firmware's own drawing code (macOS or Linux, C++17 compiler):

```sh
pio pkg install
make -C test/host test        # glucose model, Dexcom and Nightscout parsing, re-posts, basal, forecast, night dimming
make -C test/host preview     # renders every screen to test/host/build/*.png (PNG conversion uses macOS sips)
```

## Recovery

If the clock stops starting, flash it over the serial pads of its ESP-12 module. Use a 3.3 V adapter, and connect:

- adapter RX to TXD0, and adapter TX to RXD0
- GND to GND
- GPIO0 to GND while powering on

Then run:

```sh
esptool.py --chip esp8266 write_flash 0x0 firmware.bin
```

Power the board from USB or the adapter, not both at once. To keep the stock firmware, back it up before the first install (`esptool.py read_flash 0 0x400000 stock.bin`).

The wiring diagram, the test checklist and the full recovery playbook are in [docs/DEV-TEST-RECOVERY.md](docs/DEV-TEST-RECOVERY.md).

## Credits

- Pin map and stock-firmware notes from [smartclock-oss](https://github.com/michaeldale/smartclock-oss) and [smalltv-mod](https://github.com/giovi321/smalltv-mod).
- Inspired by [Nightscout Clock](https://github.com/ktomy/nightscout-clock) for the Ulanzi TC001.
- Built with Adafruit GFX, Adafruit ST7789, U8g2 for Adafruit GFX and ArduinoJson, on the ESP8266 Arduino core. Their copyrights and licenses, and those of the fonts, are in [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

## License

GlucoCube's own code is MIT licensed; see [LICENSE](LICENSE). Bundled third-party components keep their own licenses; see [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).
