// The device's web pages. Plain HTML, CSS and JS with nothing loaded from the internet, because the
// setup page is used from a phone joined to the device's own hotspot.
#pragma once

static const char PAGE_SETTINGS[] PROGMEM = R"HTML(<!doctype html>
<html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>GlucoCube settings</title>
<style>
:root{--bg:#0f1316;--card:#171d21;--fg:#e8edf0;--muted:#94a2ab;--line:#2a343b;--accent:#38c172;--warn:#f0b429}
@media (prefers-color-scheme:light){:root{--bg:#f2f5f7;--card:#fff;--fg:#162026;--muted:#5c6b74;--line:#d6dee3;--accent:#198754;--warn:#a86b00}}
*{box-sizing:border-box}body{margin:0;background:var(--bg);color:var(--fg);font:15px/1.45 system-ui,-apple-system,sans-serif}
main{max-width:560px;margin:0 auto;padding:20px 16px 48px;display:grid;gap:16px}
h1{font-size:1.4rem;margin:0}h2{font-size:1rem;margin:0 0 4px}p{margin:0;color:var(--muted)}
section{background:var(--card);border:1px solid var(--line);border-radius:10px;padding:16px;display:grid;gap:12px}
label{display:grid;gap:4px;font-weight:600;font-size:.9rem}small{font-weight:400;color:var(--muted)}
input,select{font:inherit;color:var(--fg);background:var(--bg);border:1px solid var(--line);border-radius:7px;padding:9px 10px;width:100%}
.row{display:grid;grid-template-columns:1fr 1fr;gap:12px}
button{font:600 1rem system-ui,sans-serif;border:0;border-radius:8px;padding:12px;background:var(--accent);color:#fff;cursor:pointer}
button:focus-visible,input:focus-visible,select:focus-visible{outline:2px solid var(--accent);outline-offset:1px}
#status{font-size:.9rem;color:var(--muted)}#msg{font-weight:600}#msg.err{color:var(--warn)}
a{color:var(--accent)}
</style></head><body><main>
<header><h1>GlucoCube</h1><p id="status">Loading…</p></header>
<form id="f">
<section><h2>WiFi</h2>
<label>Network name<input id="ssid" name="ssid" list="nets" autocomplete="off" required><datalist id="nets"></datalist>
<small>2.4 GHz networks only.</small></label>
<label>Password<input id="wifipw" name="wifipw" type="password" autocomplete="new-password"><small id="wifipwHint"></small></label>
</section>
<section><h2>Glucose site</h2>
<p>A Nocturne or Nightscout site. Create an API token there that can only read glucose.</p>
<label>Site address<input id="site" name="site" placeholder="https://example.com" autocomplete="off" autocapitalize="none" spellcheck="false"></label>
<label>API token<input id="token" name="token" type="password" autocomplete="new-password"><small id="tokenHint"></small></label>
</section>
<section><h2>Display</h2>
<div class="row"><label>Units<select id="units" name="units"><option value="0">mg/dL</option><option value="1">mmol/L</option></select></label>
<label>Clock<select id="h24" name="h24"><option value="0">12-hour</option><option value="1">24-hour</option></select></label></div>
<label>Time zone<select id="tz" name="tz">
<option value="EST5EDT,M3.2.0,M11.1.0">US Eastern</option><option value="CST6CDT,M3.2.0,M11.1.0">US Central</option>
<option value="MST7MDT,M3.2.0,M11.1.0">US Mountain</option><option value="MST7">US Arizona</option>
<option value="PST8PDT,M3.2.0,M11.1.0">US Pacific</option><option value="AKST9AKDT,M3.2.0,M11.1.0">US Alaska</option>
<option value="HST10">US Hawaii</option><option value="GMT0BST,M3.5.0/1,M10.5.0">UK, Ireland</option>
<option value="CET-1CEST,M3.5.0,M10.5.0/3">Central Europe</option><option value="AEST-10AEDT,M10.1.0,M4.1.0/3">Australia Eastern</option>
<option value="UTC0">UTC</option></select></label>
<label>Daytime brightness <small id="brightOut"></small><input id="bright" name="bright" type="range" min="5" max="100" step="5"></label>
</section>
<section><h2>Night dimming</h2>
<label style="display:flex;gap:8px;align-items:center;font-weight:400"><input type="checkbox" id="ndim" name="ndim" value="1" style="width:auto">Dim the screen at night</label>
<div class="row"><label>Night starts<input id="nstart" name="nstart" type="time" value="22:00"></label>
<label>Night ends<input id="nend" name="nend" type="time" value="06:00"></label></div>
<label>Night brightness <small id="nbrightOut"></small><input id="nbright" name="nbright" type="range" min="0" max="100" step="5"></label>
<p>0% turns the screen off at night. Uses the time zone above; the daytime brightness applies the rest of the day. Brightness changes apply and are saved right away.</p>
</section>
<section><h2>Glucose limits <small>(mg/dL)</small></h2>
<div class="row"><label>Urgent low<input id="ulow" name="ulow" type="number" min="40" max="100"></label>
<label>Low<input id="low" name="low" type="number" min="50" max="150"></label>
<label>High<input id="high" name="high" type="number" min="120" max="300"></label>
<label>Urgent high<input id="uhigh" name="uhigh" type="number" min="150" max="400"></label></div>
</section>
<section><h2>Settings password</h2>
<p>Required, at least 10 characters. This page and firmware updates ask for user <b>admin</b> and this password.</p>
<label>New password<input id="adminpw" name="adminpw" type="password" minlength="10" maxlength="64" autocomplete="new-password"><small id="adminHint"></small></label>
</section>
<section><h2>Setup hotspot password</h2>
<p>Needed to join <b>GlucoCube-Setup</b>, which opens when the clock cannot reach your WiFi. Each clock makes its own and shows it on its screen.</p>
<label>New password<input id="appw" name="appw" type="password" minlength="8" maxlength="16" autocomplete="new-password"><small id="appwHint"></small></label>
</section>
<button type="submit">Save and restart</button><p id="msg" role="status"></p>
</form>
<p><a href="/update">Update firmware</a></p>
<p><button type="button" id="erase">Erase all settings</button></p>
</main><script>
const $=id=>document.getElementById(id)
const keepHint="Saved. Leave empty to keep it."
async function load(){
  try{
    const s=await (await fetch("/api/settings")).json()
    for(const k of ["ssid","site","units","h24","tz","bright","nstart","nend","nbright","ulow","low","high","uhigh"]) if(k in s) $(k).value=s[k]
    $("ndim").checked=!!s.ndim
    $("nbrightOut").textContent=$("nbright").value+"%"
    $("wifipwHint").textContent=s.hasWifiPassword?keepHint+" Changing the network clears it.":""
    $("tokenHint").textContent=s.hasToken?keepHint+" Changing the site clears it.":""
    $("adminHint").textContent=s.hasAdminPassword?"A password is set. Leave empty to keep it.":"No password set."
    $("adminpw").required=!s.hasAdminPassword
    $("brightOut").textContent=$("bright").value+"%"
    $("appwHint").textContent="Leave empty to keep the current one."
    const st=await (await fetch("/api/status")).json()
    $("status").textContent=`${st.board} · v${st.version} · ${st.wifi} · Site: ${st.source}`
  }catch(e){$("status").textContent="Could not load settings."}
  try{
    const nets=await (await fetch("/api/scan")).json()
    $("nets").replaceChildren(...nets.map(n=>{const o=document.createElement("option");o.value=n;return o}))
  }catch(e){}
}
// Brightness acts at once: the screen follows the slider while dragging, and the brightness
// settings are stored when a control is released, without a restart.
let busy=false,next=null
function send(q){if(busy){next=q;return}busy=true
  fetch("/api/brightness",{method:"POST",body:new URLSearchParams(q)}).catch(()=>{}).finally(()=>{busy=false;if(next){const n=next;next=null;send(n)}})}
function storeBrightness(){
  send(new URLSearchParams({bright:$("bright").value,ndim:$("ndim").checked?1:0,nstart:$("nstart").value,
    nend:$("nend").value,nbright:$("nbright").value,save:1}).toString())
  $("msg").className="";$("msg").textContent="Brightness saved."}
for(const [id,out] of [["bright","brightOut"],["nbright","nbrightOut"]]){
  $(id).addEventListener("input",()=>{$(out).textContent=$(id).value+"%";send("preview="+$(id).value)})
  $(id).addEventListener("change",storeBrightness)}
for(const id of ["ndim","nstart","nend"]) $(id).addEventListener("change",storeBrightness)
$("f").addEventListener("submit",async e=>{
  e.preventDefault()
  const l=["ulow","low","high","uhigh"].map(k=>+$(k).value)
  if(!(l[0]<l[1]&&l[1]<l[2]&&l[2]<l[3])){$("msg").className="err";$("msg").textContent="Limits must go up: urgent low < low < high < urgent high.";return}
  $("msg").className="";$("msg").textContent="Saving…"
  const r=await fetch("/api/save",{method:"POST",body:new URLSearchParams(new FormData($("f")))})
  $("msg").className=r.ok?"":"err"
  $("msg").textContent=r.ok?"Saved. GlucoCube is restarting; this page stops responding while it joins your WiFi.":"Could not save: "+await r.text()
})
$("erase").addEventListener("click",async()=>{
  if(!confirm("Erase WiFi, site, token and passwords? The clock restarts in setup mode."))return
  const r=await fetch("/api/reset",{method:"POST",body:new URLSearchParams({confirm:"erase"})})
  $("msg").className=r.ok?"":"err"
  $("msg").textContent=r.ok?"Erased. Join GlucoCube-Setup with the password on the clock's screen to set it up again.":"Could not erase: "+await r.text()
})
load()
</script></body></html>)HTML";

static const char PAGE_UPDATE[] PROGMEM = R"HTML(<!doctype html>
<html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>GlucoCube update</title>
<style>body{margin:0;background:#0f1316;color:#e8edf0;font:15px/1.45 system-ui,sans-serif}
main{max-width:560px;margin:0 auto;padding:20px 16px;display:grid;gap:14px}
input,button{font:inherit}button{font-weight:600;border:0;border-radius:8px;padding:12px;background:#38c172;color:#fff}
p{color:#94a2ab;margin:0}a{color:#38c172}</style></head><body><main>
<h1>Update firmware</h1>
<p>Choose a GlucoCube <b>firmware.bin</b> built for this board. Keep the device powered until it restarts.</p>
<form id="f"><input id="file" type="file" accept=".bin,.gz" required> <button>Upload</button></form>
<p id="msg" role="status"></p><p><a href="/">Back to settings</a></p>
</main><script>
document.getElementById("f").addEventListener("submit",e=>{
  e.preventDefault();const m=document.getElementById("msg"),fd=new FormData()
  fd.append("firmware",document.getElementById("file").files[0])
  const x=new XMLHttpRequest();x.open("POST","/update")
  x.upload.onprogress=p=>{m.textContent="Uploading "+Math.round(p.loaded*100/p.total)+"%"}
  x.onload=()=>{m.textContent=x.status==200?"Done. Restarting…":"Update failed: "+x.responseText}
  x.onerror=()=>{m.textContent="Upload interrupted."};x.send(fd)})
</script></body></html>)HTML";
