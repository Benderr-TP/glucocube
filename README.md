# GlucoCube

Open-source firmware that turns a cheap **"Smart Weather Clock"** desk cube into a glucose display that reads from **[Nocturne](https://github.com/nightscout/nocturne) or [Nightscout](https://github.com/nightscout/cgm-remote-monitor)**.

This is a fork of [vortecguy/glucocube](https://github.com/vortecguy/glucocube), which reads from Dexcom Share. This fork replaces Dexcom Share with your own glucose site and hardens the clock's WiFi setup and settings page.

<p>
<img src="docs/screens/02-rising.png" width="200" alt="169 mg/dL rising, with a 3-hour graph">
<img src="docs/screens/01-steady.png" width="200" alt="A steady in-range reading with the clock">
<img src="docs/screens/04-falling.png" width="200" alt="53 mg/dL falling fast, shown in red">
<img src="docs/screens/07-stale.png" width="200" alt="A 23-minute-old reading, grayed out and crossed through">
</p>

> **Not a medical device.** GlucoCube is a hobby project. It is not approved or cleared by any regulator, and it is not affiliated with Dexcom, Nightscout, Nocturne or the clock's maker. It can show old, delayed or missing data. Never use it for treatment decisions or as your only alert. Keep using your CGM app and its alarms.

## What it shows

- The latest value in its range colour: green in range, yellow low or high, red urgent. Values outside the sensor's range (39 and below, 401 and above) show as `LOW` or `HIGH`.
- The trend arrow (double arrows for fast changes) and the change since the previous reading.
- A 3-hour graph with your target range shaded.
- The time, and how old the reading is. After 15 minutes the value turns gray and is crossed out.
- Readings stamped more than 5 minutes in the future are ignored, so a wrong uploader clock cannot make an old number look current.

## What you need

- The clock: an unbranded desk cube with a 1.54" 240×240 colour screen, an ESP8266 with 4 MB of flash, and USB-C for power. It has no buttons.
- A Nocturne or Nightscout site served over **HTTPS** with a **Let's Encrypt** certificate. For another certificate authority, add its root to `include/RootCAs.h`.
- An API token that can only read glucose. In Nocturne, grant `glucose.read` only, and consider limiting it to the last 24 hours.
- 2.4 GHz WiFi.

For Nightscout, create a subject with the `readable` role in its admin tools and use that subject's access token, not your `API_SECRET`.

The clock requests `/api/v1/entries/sgv.json`. A Nocturne token (starting `noc_`) is sent as `Authorization: Bearer`; any other token is sent in the `api-secret` header, which is how Nightscout accepts access tokens.

Tested on the clock with Nocturne, and with Nightscout 15.0.9 using a `readable` access token and made-up readings.

## Installing

There are no prebuilt downloads for this fork, so [build it](#building) first:

```sh
gzip -9 -n -c .pio/build/weather_clock/firmware.bin > glucocube.bin.gz
```

> **Back up the stock firmware first** if you might want it back. That needs a serial cable (see [Recovery](#recovery)). The USB-C port only supplies power, so a failed install can only be fixed over serial too.

Then upload through the clock's stock update page. These clocks ship with different stock firmware:

| Stock firmware | How to upload |
|---|---|
| **ElegantOTA** page at `http://<clock's IP>/update` | Choose `glucocube.bin.gz`. See the [install guide](docs/INSTALL-SMART-WEATHER-CLOCK.md). |
| **JUZIPi "SD PRO"** (tested with v1.1.8): the update form is on its main page | The file name must start with `SDP` and end in `.bin`. Rename `glucocube.bin.gz` to `SDP_glucocube.bin`; the compressed content is accepted. The maker publishes [its stock firmware](https://github.com/JUZIPi-tech/SD_PRO). |

## Setting up

The clock shows **Welcome to GlucoCube** and the steps to follow.

1. On a phone, join the WiFi network **GlucoCube-Setup** with the password on the screen (`glucocube` until you change it). The settings page usually opens by itself. If it doesn't, open `http://192.168.4.1`.
2. Choose your WiFi network and enter its password.
3. Enter your site address (`https://example.com`, with no path) and the API token.
4. Choose a **settings password** (required) and your own **hotspot password** (8 to 16 characters).
5. Set the units, clock format, time zone, brightness and glucose limits, then tap **Save and restart**.

Once on your WiFi, the clock shows its address while it starts. It also answers at `http://glucocube-<chip id>.local` on most networks. Sign in with user `admin` and your settings password.

## Using it

- **Settings:** open the clock's address. Brightness and night dimming apply as soon as you change them; other changes restart the clock. Changing the WiFi name or the site clears the saved WiFi password or token, so enter the new one.
- **Updates:** use **Update firmware** at the bottom of the settings page, with a `.bin` or `.bin.gz`. Your settings are kept.
- **Starting over:** **Erase all settings** at the bottom of the settings page returns the clock to first-time setup.
- **WiFi trouble:** while offline, the clock tries to rejoin every minute. After 3 minutes it also opens **GlucoCube-Setup** so you can fix the settings, and closes it when WiFi returns. It pauses the retries while a device is connected to the hotspot.
- **Token refused:** the clock stops asking until you save the settings again or restart it.

## Privacy and security

- Passwords and the API token are stored on the clock only, unencrypted. The settings page never sends them back to the browser. Erase the clock before giving it away.
- The connection to your glucose site is encrypted and checked against the Let's Encrypt (ISRG) root certificates.
- The settings page and firmware updates need the settings password on your WiFi. It travels unencrypted on that network. After a wrong password, the clock pauses before checking another.
- The clock refuses requests that come from other web pages or arrive under another host name. Reach it by IP address or its `.local` name.
- The **GlucoCube-Setup** hotspot uses its own WiFi password and does not ask for the settings password. The default, `glucocube`, is public: **change it**.
- Firmware updates are not signed, so only upload files you trust.

## Status and tools

All of these need the settings password.

| Request | Use |
|---|---|
| `GET /api/status` | Version, WiFi, site connection, latest value and age, memory, restart reason and details of the last request |
| `GET /api/panel` | The screen wiring in use |
| `POST /api/panel` | Try other screen settings (for example `?rot=0`), and keep them with `save=1` |
| `POST /api/inputs` | Sample spare pins, to look for a button on a different clone |
| `POST /api/reset?confirm=erase` | Erase all settings |

For example: `curl -u admin -X POST "http://<clock's IP>/api/panel?rot=0&save=1"`.

## Building

Requires [PlatformIO](https://platformio.org/). To keep it inside the project: `python3 -m venv .venv && .venv/bin/pip install platformio`, then use `.venv/bin/pio` (git-ignored).

```sh
.venv/bin/pio run             # .pio/build/weather_clock/firmware.bin
tools/check.sh                # tests, screen previews, firmware build and safety checks
```

The tests and screen previews run on your computer with the firmware's own drawing code (C++17 compiler; the PNG conversion uses macOS `sips`).

## Recovery

If the clock stops starting, flash it over the serial pads of its ESP-12 module. Use a **3.3 V** adapter, and connect:

- adapter RX to TXD0, and adapter TX to RXD0
- GND to GND
- GPIO0 to GND while powering on

Then run:

```sh
esptool.py --chip esp8266 write_flash 0x0 .pio/build/weather_clock/firmware.bin
```

Power the board from USB or the adapter, not both at once. To back up the stock firmware before the first install, run `tools/flash-backup.sh <serial port> <output file>`. The backup contains your WiFi password, so keep it private.

The wiring diagram, test checklist and full recovery steps are in [docs/DEV-TEST-RECOVERY.md](docs/DEV-TEST-RECOVERY.md).

## Credits

- [vortecguy/glucocube](https://github.com/vortecguy/glucocube), the project this is forked from.
- Pin map and stock-firmware notes from [smartclock-oss](https://github.com/michaeldale/smartclock-oss) and [smalltv-mod](https://github.com/giovi321/smalltv-mod).
- Inspired by [Nightscout Clock](https://github.com/ktomy/nightscout-clock) for the Ulanzi TC001.
- Built with Adafruit GFX, Adafruit ST7789, U8g2 for Adafruit GFX and ArduinoJson, on the ESP8266 Arduino core. Their copyrights and licenses, and those of the fonts, are in [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

## License

GlucoCube's own code is MIT licensed; see [LICENSE](LICENSE). Bundled third-party components keep their own licenses; see [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).
