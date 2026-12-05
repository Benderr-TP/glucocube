#!/usr/bin/env python3
"""Builds docs/index.html, the project page published with GitHub Pages.

Every screen on the page is drawn by the firmware's own rendering code (run
`make -C test/host preview` first). The page is a single file with the screens embedded,
and it loads nothing from other sites.

    make -C test/host preview && python3 tools/site.py
"""
import base64
import json
import pathlib
import re

ROOT = pathlib.Path(__file__).resolve().parent.parent
BUILD = ROOT / "test" / "host" / "build"
OUT = ROOT / "docs" / "index.html"
REPO_URL = "https://github.com/vortecguy/glucocube"
DEVICE_URL = "https://www.walmart.com/ip/seort/5366534943?selectedSellerId=101340848"

SCENARIOS = [
    ("steady", "Steady, in range", "112 mg/dL, flat", "01-steady"),
    ("rising", "Rising after a meal", "169 mg/dL, rising slowly", "02-rising"),
    ("high", "Urgent high", "270 mg/dL, rising fast", "03-urgent-high"),
    ("falling", "Falling fast", "53 mg/dL, falling fast", "04-falling"),
    ("low", "Below sensor range", "Dexcom reports LOW", "05-urgent-low-LOW"),
    ("mmol", "mmol/L units", "9.4 mmol/L, rising slowly", "06-mmol"),
    ("stale", "Reading is old", "23 min without a new reading: crossed out, NO NEW BG", "07-stale"),
    ("gluroo-meal", "Gluroo: after a meal", "Rising, 49 g active carbs and 7.5 u on board, heading for 258", "20-gluroo-meal-rising"),
    ("gluroo-correction", "Gluroo: correction working", "Coming down after a 2.8 u correction, heading for 102", "18-ns-correction"),
    ("gluroo-low", "Gluroo: forecast low", "Lots of insulin on board: the forecast runs below range", "21-gluroo-forecast-low"),
    ("gluroo-stale", "Gluroo: no new readings", "Crossed out, carbs and insulin grayed, gap hatched, no forecast", "23-gluroo-stale"),
    ("gone", "No data for an hour", "Too old to show: the value becomes ---", "24-gluroo-no-data-75min"),
    ("setup", "First start", "Setup hotspot instructions", "09-setup"),
    ("error", "Login problem", "Dexcom rejected the login", "10-error"),
    ("waiting", "Waiting for data", "Online, no reading yet", "11-waiting"),
]


def version():
    m = re.search(r'GLUCOCUBE_VERSION=\\"([^\\"]+)\\"', (ROOT / "platformio.ini").read_text())
    return m.group(1) if m else "?"


def data_uri(name):
    return "data:image/png;base64," + base64.b64encode((BUILD / f"{name}.png").read_bytes()).decode()


def main():
    images = {s[3]: data_uri(s[3]) for s in SCENARIOS}
    scenarios = [{"id": i, "name": n, "detail": d, "img": g} for i, n, d, g in SCENARIOS]
    html = (TEMPLATE.replace("__REPO_URL__", REPO_URL)
            .replace("__DEVICE_URL__", DEVICE_URL)
            .replace("__VERSION__", version())
            .replace("__IMAGES__", json.dumps(images))
            .replace("__SCENARIOS__", json.dumps(scenarios)))
    OUT.write_text(html)
    print(f"wrote {OUT.relative_to(ROOT)} ({len(html) // 1024} KB)")


TEMPLATE = r"""<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>GlucoCube: Dexcom glucose on a Smart Weather Clock</title>
<meta name="description" content="Open-source firmware that turns an $11 ESP8266 Smart Weather Clock into a glucose display for Dexcom Share, Nightscout or Gluroo.">
<style>
:root {
  --bg: #eef2f3; --surface: #ffffff; --fg: #142026; --muted: #56656d; --line: #d3dde1;
  --accent: #117a52; --accent-ink: #ffffff;
  --shell: #1b1d20; --shell-hi: #2c3035; --shell-lo: #0e0f11; --glass: #050607;
  --font-display: ui-rounded, "SF Pro Rounded", "Segoe UI", system-ui, sans-serif;
  --font-body: system-ui, -apple-system, "Segoe UI", Roboto, sans-serif;
  --font-mono: ui-monospace, "SF Mono", Menlo, Consolas, monospace;
  color-scheme: light;
}
@media (prefers-color-scheme: dark) {
  :root { --bg: #0d1214; --surface: #151c1f; --fg: #e3eaed; --muted: #93a3ab; --line: #253137; --accent: #3ccf8e; --accent-ink: #062014; color-scheme: dark; }
}
* { box-sizing: border-box; }
body { margin: 0; background: var(--bg); color: var(--fg); font-family: var(--font-body); line-height: 1.55; }
a { color: var(--accent); }
.wrap { max-width: 1080px; margin: 0 auto; padding: 40px max(16px, env(safe-area-inset-left, 0px)) 64px; display: grid; gap: 52px; }
h1, h2, h3 { font-family: var(--font-display); margin: 0; text-wrap: balance; letter-spacing: -0.01em; }
h1 { font-size: clamp(2rem, 5vw, 3.1rem); line-height: 1.1; }
h2 { font-size: 1.35rem; }
h3 { font-size: 1.02rem; }
p { margin: 0; max-width: 68ch; }
.eyebrow { font: 600 .72rem/1 var(--font-mono); letter-spacing: .12em; text-transform: uppercase; color: var(--accent); }
header { display: grid; gap: 14px; }
.lede { color: var(--muted); font-size: 1.08rem; }
.actions { display: flex; flex-wrap: wrap; gap: 10px; align-items: center; }
.btn { font: 600 .92rem var(--font-body); border-radius: 9px; padding: 10px 15px; cursor: pointer; border: 1px solid var(--line);
  background: var(--surface); color: var(--fg); text-decoration: none; display: inline-flex; align-items: center; gap: 8px; }
.btn.primary { background: var(--accent); border-color: var(--accent); color: var(--accent-ink); }
.btn:focus-visible, .chip:focus-visible, .seg button:focus-visible { outline: 2px solid var(--accent); outline-offset: 2px; }
.tag { font: .8rem var(--font-mono); color: var(--muted); }

.showroom { display: grid; grid-template-columns: minmax(0, 1fr) minmax(0, 1fr); gap: 36px; align-items: center; }
@media (max-width: 820px) { .showroom { grid-template-columns: 1fr; } }
.stage { display: grid; place-items: center; padding: 24px 0 8px; }
.scene { --s: min(330px, 68vw); width: var(--s); height: var(--s); perspective: 1600px; margin: calc(var(--s) * .12) 0 calc(var(--s) * .06); }
.cube { position: relative; width: 100%; height: 100%; transform-style: preserve-3d; transform: rotateX(-14deg) rotateY(22deg); }
.face { position: absolute; inset: 0; border-radius: 5%; backface-visibility: hidden; }
.front { transform: translateZ(calc(var(--s) / 2)); background: linear-gradient(160deg, var(--shell-hi), var(--shell) 45%, var(--shell-lo)); display: grid; place-items: center; }
.top { transform: rotateX(90deg) translateZ(calc(var(--s) / 2)); background: linear-gradient(0deg, #383c42, #24272b); }
.side { transform: rotateY(-90deg) translateZ(calc(var(--s) / 2)); background: linear-gradient(90deg, #0f1012, #1c1f22); }
.shadow { position: absolute; left: 8%; right: 8%; bottom: calc(var(--s) * -.12); height: calc(var(--s) * .14);
  background: radial-gradient(ellipse at center, rgba(0,0,0,.35), transparent 70%); filter: blur(6px); transform: translateZ(calc(var(--s) * -.1)); }
.glass { width: 74%; aspect-ratio: 1; background: var(--glass); border-radius: 3%; display: grid; place-items: center;
  box-shadow: inset 0 0 0 1px rgba(255,255,255,.06), inset 0 2px 10px rgba(0,0,0,.8); overflow: hidden; position: relative; }
.glass img { width: 88%; aspect-ratio: 1; image-rendering: pixelated; transition: filter .35s; }
.glass::after { content: ""; position: absolute; inset: 0; background: linear-gradient(135deg, rgba(255,255,255,.07), transparent 40%); pointer-events: none; }

.panel { display: grid; gap: 18px; align-content: start; }
.now { display: grid; gap: 4px; padding: 14px 16px; background: var(--surface); border: 1px solid var(--line); border-radius: 12px; }
.now b { font-family: var(--font-display); font-size: 1.15rem; }
.now span { color: var(--muted); font-size: .92rem; }
.chips { display: flex; flex-wrap: wrap; gap: 8px; }
.chip { font: 500 .88rem var(--font-body); color: var(--fg); background: var(--surface); border: 1px solid var(--line); border-radius: 999px; padding: 7px 13px; cursor: pointer; }
.chip[aria-pressed="true"] { background: var(--accent); color: var(--accent-ink); border-color: var(--accent); }
.seg { display: inline-flex; border: 1px solid var(--line); border-radius: 10px; overflow: hidden; background: var(--surface); justify-self: start; }
.seg button { font: 600 .88rem var(--font-body); border: 0; background: none; color: var(--fg); padding: 9px 14px; cursor: pointer; }
.seg button[aria-pressed="true"] { background: var(--accent); color: var(--accent-ink); }
.hint { font-size: .85rem; color: var(--muted); }

.features { display: grid; grid-template-columns: repeat(auto-fit, minmax(290px, 1fr)); gap: 16px; }
.card { display: grid; gap: 8px; align-content: start; padding: 18px; background: var(--surface); border: 1px solid var(--line); border-radius: 12px; }
.card p { color: var(--muted); font-size: .94rem; }

.steps { counter-reset: step; display: grid; grid-template-columns: repeat(auto-fit, minmax(240px, 1fr)); gap: 16px; padding: 0; margin: 0; list-style: none; }
.steps li { counter-increment: step; display: grid; gap: 8px; align-content: start; padding: 18px; background: var(--surface); border: 1px solid var(--line); border-radius: 12px; }
.steps li::before { content: counter(step); font: 700 1.1rem var(--font-display); width: 2rem; height: 2rem; border-radius: 50%; display: grid; place-items: center; background: var(--accent); color: var(--accent-ink); }
.steps p { color: var(--muted); font-size: .94rem; }
code { font: .86em var(--font-mono); background: color-mix(in srgb, var(--line) 50%, transparent); padding: 1px 5px; border-radius: 5px; }

.sheet { display: grid; gap: 14px; }
.grid { display: grid; grid-template-columns: repeat(auto-fill, minmax(165px, 1fr)); gap: 16px; }
.grid figure { margin: 0; display: grid; gap: 7px; cursor: pointer; }
.grid img { width: 100%; aspect-ratio: 1; image-rendering: pixelated; border-radius: 8px; background: #000; box-shadow: 0 0 0 1px var(--line); }
.grid figure:hover img, .grid figure:focus-visible img { box-shadow: 0 0 0 2px var(--accent); }
.grid figure:focus-visible { outline: none; }
.grid figcaption { font-size: .85rem; color: var(--muted); }
.grid figcaption b { color: var(--fg); font-weight: 600; }

.hardware { display: grid; grid-template-columns: minmax(0, 1.2fr) minmax(0, 1fr); gap: 24px; align-items: start; }
@media (max-width: 820px) { .hardware { grid-template-columns: 1fr; } }
.specs { display: grid; grid-template-columns: max-content 1fr; gap: 6px 16px; margin: 0; font-size: .94rem; }
.specs dt { color: var(--muted); }
.specs dd { margin: 0; }
footer { display: grid; gap: 12px; border-top: 1px solid var(--line); padding-top: 18px; }
.disclaimer { font-size: .88rem; color: var(--muted); }
@media (prefers-reduced-motion: reduce) { * { transition: none !important; } }
</style>
</head>
<body>
<main class="wrap">
  <header>
    <div class="eyebrow">GlucoCube · open-source firmware</div>
    <h1>Glucose on an $11 desk clock</h1>
    <p class="lede">GlucoCube turns the ESP8266 "Smart Weather Clock" into a glucose display: the current value in its range colour, the trend arrow, the change since the last reading, and a 3-hour graph. It reads Dexcom Share directly, with no server needed, or a Nightscout site such as Gluroo Global Connect, which adds boluses, carbs, insulin on board and a one-hour forecast.</p>
    <div class="actions">
      <a class="btn primary" href="__REPO_URL__/releases/latest">Download v__VERSION__</a>
      <a class="btn" href="__REPO_URL__/blob/main/docs/INSTALL-SMART-WEATHER-CLOCK.md">Install guide</a>
      <a class="btn" href="__REPO_URL__">Source on GitHub</a>
      <span class="tag">MIT license · tested on two units</span>
    </div>
  </header>

  <section class="showroom" aria-label="Interactive preview">
    <div class="stage">
      <div class="scene"><div class="cube">
        <div class="shadow"></div>
        <div class="face side"></div>
        <div class="face top"></div>
        <div class="face front"><div class="glass"><img id="screen" alt=""></div></div>
      </div></div>
    </div>
    <div class="panel">
      <div class="now" aria-live="polite"><b id="nowName"></b><span id="nowDetail"></span></div>
      <div class="chips" id="chips" role="group" aria-label="Situation"></div>
      <div class="seg" role="group" aria-label="Time of day">
        <button type="button" id="day" aria-pressed="true">Daytime</button>
        <button type="button" id="night" aria-pressed="false">Night dimming</button>
      </div>
      <p class="hint">Every screen here is drawn by GlucoCube's own firmware code, run on a computer and shown pixel for pixel. The readings are made-up examples.</p>
    </div>
  </section>

  <section class="features" aria-label="Features">
    <div class="card"><h3>Reads Dexcom Share directly</h3><p>Logs in with the sensor wearer's Dexcom account over an encrypted, certificate-checked connection, and picks up each new reading within about a minute. No server needed.</p></div>
    <div class="card"><h3>Nightscout and Gluroo</h3><p>Boluses and carbs on the graph, an active carbs | insulin on board pill with Gluroo's own IOB (the insulin duration is set in Gluroo, not on the clock), and where BG is heading: a dotted one-hour forecast and an estimate, from carbs being absorbed minus insulin acting. It is only as good as the logged carbs.</p></div>
    <div class="card"><h3>Never shows an old number as current</h3><p>After 15 minutes without a new reading the value is crossed out, the arrow hidden and NO NEW BG shown; after an hour it is not shown at all. Gluroo's re-posted old values are recognised and ignored.</p></div>
    <div class="card"><h3>Night dimming</h3><p>Set a daytime brightness and a dimmer night level with start and end times. Sliders change the screen as you drag them; no restart needed.</p></div>
    <div class="card"><h3>Set up from a phone</h3><p>The clock opens a setup hotspot with a settings page on first start, and again after 3 minutes without WiFi, so a new router is easy to fix.</p></div>
    <div class="card"><h3>Updates from the browser</h3><p>Install new versions from the clock's own update page. Each clock answers at its own <code>glucocube-&lt;id&gt;.local</code> address.</p></div>
    <div class="card"><h3>Stays on your network</h3><p>Passwords are stored only on the clock and are never shown back in the browser. The settings page can be password-protected, and a rejected Dexcom login stops retries so the account can't be locked.</p></div>
  </section>

  <section aria-labelledby="installH" style="display:grid;gap:16px">
    <h2 id="installH">Install in three steps</h2>
    <ol class="steps">
      <li><h3>Check the clock</h3><p>Open <code>http://&lt;clock's address&gt;/update</code>. The stock firmware shows an ElegantOTA page with an ESP8266 badge.</p></li>
      <li><h3>Upload GlucoCube</h3><p>Pick <code>glucocube-__VERSION__.bin.gz</code> from the <a href="__REPO_URL__/releases/latest">latest release</a>. It installs in about 15 seconds.</p></li>
      <li><h3>Set it up</h3><p>Join the <b>GlucoCube-Setup</b> WiFi on your phone, enter your WiFi and either your Dexcom Share login or your Nightscout/Gluroo URL and token, and save.</p></li>
    </ol>
    <p class="hint">The <a href="__REPO_URL__/blob/main/docs/INSTALL-SMART-WEATHER-CLOCK.md">install guide</a> has screenshots of every step. The stock firmware can't be restored unless you back it up over serial first.</p>
  </section>

  <section class="sheet" aria-labelledby="sheetH">
    <h2 id="sheetH">Every screen</h2>
    <div class="grid" id="grid"></div>
  </section>

  <section class="hardware" aria-labelledby="hwH">
    <div style="display:grid;gap:12px">
      <h2 id="hwH">The clock</h2>
      <p>The "Smart Weather Clock", also sold as "Mini Clock", is an unbranded desk cube that normally shows the time, weather and GIFs. GlucoCube was tested on two TAPDRA "Mini Clock" units from Walmart, about $11 each.</p>
      <div class="actions"><a class="btn" href="__DEVICE_URL__" target="_blank" rel="noopener">The unit we tested on</a></div>
      <p class="hint">Clones sold under other names can use different chips or wiring. Check the stock update page before you flash, as the install guide shows.</p>
    </div>
    <dl class="specs card">
      <dt>Chip</dt><dd>ESP8266 (ESP-12), 4 MB flash</dd>
      <dt>Screen</dt><dd>1.54" 240 × 240 IPS, ST7789</dd>
      <dt>Power</dt><dd>USB-C, power only</dd>
      <dt>Buttons</dt><dd>None; everything is set from the browser</dd>
      <dt>Stock updater</dt><dd>ElegantOTA, takes the compressed image</dd>
    </dl>
  </section>

  <footer>
    <p class="disclaimer"><b>Not a medical device.</b> GlucoCube is a hobby project, not approved or cleared by any regulator, and not affiliated with Dexcom, Gluroo, Nightscout or the clock's maker. It can show old, delayed or missing data, and its forecast and estimate miss anything not logged. Never use it for treatment decisions or as your only alert; keep using your CGM app and its alarms.</p>
    <p class="disclaimer">On the real panel, colours are brighter than in photos: phone cameras often turn the red into orange and the dark green band into bright green.</p>
    <div class="actions"><a href="__REPO_URL__">GitHub</a><a href="__REPO_URL__/blob/main/THIRD_PARTY_NOTICES.md">Third-party notices</a><span class="tag">v__VERSION__</span></div>
  </footer>
</main>

<script>
(() => {
  const IMAGES = __IMAGES__;
  const SCENARIOS = __SCENARIOS__;
  let current = SCENARIOS[1], night = false;
  const $ = id => document.getElementById(id);

  function render() {
    $("screen").src = IMAGES[current.img];
    $("screen").alt = `${current.name}: ${current.detail}`;
    $("screen").style.filter = night ? "brightness(.35)" : "none";
    $("nowName").textContent = current.name;
    $("nowDetail").textContent = current.detail;
    $("day").setAttribute("aria-pressed", String(!night));
    $("night").setAttribute("aria-pressed", String(night));
    document.querySelectorAll(".chip").forEach(c => c.setAttribute("aria-pressed", String(c.dataset.id === current.id)));
  }
  function pick(id) { current = SCENARIOS.find(s => s.id === id); render(); }

  for (const s of SCENARIOS) {
    const b = document.createElement("button");
    b.type = "button"; b.className = "chip"; b.dataset.id = s.id; b.textContent = s.name;
    b.addEventListener("click", () => pick(s.id));
    $("chips").appendChild(b);

    const f = document.createElement("figure");
    f.tabIndex = 0;
    f.innerHTML = `<img alt=""><figcaption><b></b><br></figcaption>`;
    f.querySelector("img").src = IMAGES[s.img];
    f.querySelector("img").alt = `${s.name}: ${s.detail}`;
    f.querySelector("b").textContent = s.name;
    f.querySelector("figcaption").append(s.detail);
    const go = () => { pick(s.id); document.querySelector(".showroom").scrollIntoView({ behavior: "smooth", block: "center" }); };
    f.addEventListener("click", go);
    f.addEventListener("keydown", e => { if (e.key === "Enter" || e.key === " ") { e.preventDefault(); go(); } });
    $("grid").appendChild(f);
  }
  $("day").addEventListener("click", () => { night = false; render(); });
  $("night").addEventListener("click", () => { night = true; render(); });
  render();
})();
</script>
</body>
</html>
"""

if __name__ == "__main__":
    main()
