# GlucoCube

A fork of **[vortecguy/glucocube](https://github.com/vortecguy/glucocube)** ([project page](https://vortecguy.github.io/glucocube/)) that reads from **Nightscout or Nocturne** instead of Dexcom Share. See the [install guide](docs/INSTALL-SMART-WEATHER-CLOCK.md).

Open-source firmware that turns a **"Smart Weather Clock"** desk display into a Dexcom glucose monitor. It shows the current value, the trend arrow, the change since the last reading, and a 3-hour graph, read directly from **Dexcom Share**. No server, phone app or Nightscout site is needed.

<p>
<img src="docs/screens/02-rising.png" width="200" alt="169 mg/dL rising, with a 3-hour graph">
<img src="docs/screens/01-steady.png" width="200" alt="A steady in-range reading with the clock">
<img src="docs/screens/04-falling.png" width="200" alt="53 mg/dL falling fast, shown in red">
<img src="docs/screens/07-stale.png" width="200" alt="A 23-minute-old reading, grayed out and crossed through">
</p>

> **This fork reads from Nocturne or Nightscout, not Dexcom Share.** It requests `/api/v1/entries/sgv.json` over HTTPS with an API token that only needs `glucose.read`. In the settings page, enter the site address and token. Certificates must chain to a Let's Encrypt (ISRG) root; for another authority, add its root to `include/RootCAs.h`. Tested on a clock reading from a Nocturne site. The Dexcom setup text below, the install screenshots and the upstream project page still describe the original.

> **Not a medical device.** GlucoCube is a hobby project. It is not approved or cleared by any regulator, and it is not affiliated with Dexcom or the clock's maker. It can show old, delayed or missing data. Never use it for treatment decisions or as your only alert. Keep using your Dexcom app and its alarms.

## The clock

The **"Smart Weather Clock"** (also sold as "Mini Clock") is an unbranded desk cube, about $11. It has a 1.54" 240×240 colour screen, an ESP8266 with 4 MB of flash, and USB-C for power. Its stock firmware shows the time, the weather and GIFs.

GlucoCube was tested on two TAPDRA "Mini Clock" units from [Walmart](https://www.walmart.com/ip/seort/5366534943?selectedSellerId=101340848). Their stock firmware has an **ElegantOTA** update page, which is how GlucoCube gets installed. The [install guide](docs/INSTALL-SMART-WEATHER-CLOCK.md) shows how to check that you have the same model.

## What it shows

- The latest value in its range colour: green in range, yellow low or high, red urgent. Values Dexcom reports as out of sensor range show as `LOW` or `HIGH`.
- The trend arrow (double arrows for fast changes) and the change since the previous reading.
- A 3-hour graph with your target range shaded.
- The time, and how old the reading is. After 15 minutes the value turns gray and is crossed out, so an old number is never read as current.

The settings page has a daytime brightness and an optional night dimming schedule. Both apply as soon as you change them.

## Requirements

- A Dexcom G6, G7 or ONE+ with **Share turned on** in the Dexcom app, and at least one follower invited.
- The **sensor wearer's own Dexcom account** login (the one used in their Dexcom app). Follow app logins do not work.
- 2.4 GHz WiFi.

## Installing

Download `glucocube-<version>.bin.gz` from the [releases page](../../releases), or build it (see [Building](#building)). Then upload it through the clock's stock update page at `http://<clock's address>/update`.

The [install guide](docs/INSTALL-SMART-WEATHER-CLOCK.md) walks through every step with screenshots.

Before you start:

- There is **no way back to the stock firmware** unless you first back it up over a serial cable. The maker does not publish it.
- The USB-C port only supplies power. If an update ever goes wrong, recovery needs a 3.3 V USB-to-serial adapter wired to pads inside the case (see [Recovery](#recovery)).

## Setting up

1. On a phone, join the WiFi network **GlucoCube-Setup** (password `glucocube` unless you changed it; the clock shows it). The settings page usually opens by itself. If it doesn't, open `http://192.168.4.1`.
2. Choose your WiFi network and enter its password.
3. Enter the Dexcom Share login and pick the account region (United States, or outside).
4. Choose units, clock format, time zone, brightness and glucose limits, then tap **Save and restart**.

Once the clock is on your WiFi, its screen shows its settings address, such as `http://192.168.1.50`. It also answers at `http://glucocube-<chip id>.local` on most networks. The chip ID is shown on the stock update page and in `/api/status`.

To move the clock to a different network, just change networks. After 3 minutes without WiFi, at start-up or later, it opens the **GlucoCube-Setup** hotspot again while it keeps retrying.

## Privacy and security

- Passwords and the API token are stored on the clock only, unencrypted. The settings page never sends them back to the browser. Erase the clock before giving it away.
- The connection to your glucose site is encrypted. The server certificate is checked against the Let's Encrypt (ISRG) root certificates.
- Setup asks for a **settings password**, which the settings page and firmware updates then need on your WiFi. It travels unencrypted on that network.
- The **GlucoCube-Setup** hotspot needs its own password and does not ask for the settings password. The default, `glucocube`, is public: change it on the settings page.
- Firmware updates are not signed, so only upload files you trust.
- If the site refuses the token, GlucoCube stops trying until the settings change.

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
make -C test/host test        # glucose model, Dexcom parsing, night dimming window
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
