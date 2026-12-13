// The phone page, served by the board itself at http://rits.local/ (or its IP address).
#pragma once

const char PAGE_HTML[] PROGMEM = R"rawliteral(<!doctype html>
<html lang="en"><head>
<meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1,viewport-fit=cover">
<meta name="theme-color" content="#f4f1ea" media="(prefers-color-scheme: light)">
<meta name="theme-color" content="#161513" media="(prefers-color-scheme: dark)">
<title>Rīts display</title>
<style>
:root{--bg:#f4f1ea;--card:#fffdf8;--ink:#1d1b18;--muted:#6b665d;--line:#e2ddd2;--accent:#1d1b18;--accent-ink:#fffdf8;--chip:#efeae0;--ok:#2f7d4f;--bad:#b3412e;--sel:#d9a441}
@media (prefers-color-scheme:dark){:root{--bg:#161513;--card:#201f1c;--ink:#efebe3;--muted:#a39d92;--line:#34322d;--accent:#efebe3;--accent-ink:#161513;--chip:#2b2a26;--ok:#6cc08b;--bad:#ea7a63;--sel:#e0b25a}}
*{box-sizing:border-box}
body{margin:0;background:var(--bg);color:var(--ink);font:16px/1.45 -apple-system,BlinkMacSystemFont,"Segoe UI",Roboto,sans-serif;-webkit-tap-highlight-color:transparent}
main{max-width:560px;margin:0 auto;padding:16px 16px calc(32px + env(safe-area-inset-bottom))}
header{display:flex;align-items:center;justify-content:space-between;margin:4px 0 14px}
h1{font-size:22px;margin:0;letter-spacing:-.01em}
h2{font-size:17px;margin:0 0 12px}
.pill{font-size:13px;padding:4px 10px;border-radius:99px;background:var(--chip);color:var(--muted)}
.pill.ok::before,.pill.bad::before{content:"";display:inline-block;width:8px;height:8px;border-radius:50%;margin-right:6px;vertical-align:1px;background:var(--ok)}
.pill.bad::before{background:var(--bad)}
.card{background:var(--card);border:1px solid var(--line);border-radius:16px;padding:16px;margin-bottom:14px}
.screen{position:relative;aspect-ratio:5/3;border-radius:10px;overflow:hidden;background:#fff;border:1px solid var(--line)}
.screen img{position:absolute;inset:0;width:100%;height:100%;image-rendering:auto;filter:contrast(1.05)}
.grid{position:absolute;inset:0;display:grid;grid-template-columns:1fr 1fr;grid-template-rows:1fr 1fr}
.q{all:unset;cursor:pointer;position:relative;display:flex;align-items:flex-end;justify-content:center;padding:6px}
.q span{font-size:11px;font-weight:600;background:rgba(29,27,24,.82);color:#fff;padding:3px 9px;border-radius:99px;max-width:95%;white-space:nowrap;overflow:hidden;text-overflow:ellipsis}
.q:focus-visible{outline:3px solid var(--sel);outline-offset:-3px}
.q:active{background:rgba(217,164,65,.25)}
.hint{color:var(--muted);font-size:14px;margin:10px 0 12px}
button{font:inherit}
.primary{width:100%;border:0;border-radius:12px;padding:14px;background:var(--accent);color:var(--accent-ink);font-weight:600;font-size:16px;cursor:pointer}
.primary:disabled{opacity:.5}
.secondary{border:1px solid var(--line);background:var(--chip);color:var(--ink);border-radius:10px;padding:9px 14px;cursor:pointer}
.muted{color:var(--muted);font-size:13px;margin:10px 0 0}
label{display:block;font-size:14px;color:var(--muted);margin:12px 0 5px}
input,select{width:100%;font:inherit;color:var(--ink);background:var(--bg);border:1px solid var(--line);border-radius:10px;padding:10px 12px;min-height:44px}
.row{display:grid;grid-template-columns:1fr 1fr;gap:10px}
.walk{display:grid;grid-template-columns:1fr 84px;gap:8px;align-items:center;margin-top:8px}
.walk span{font-size:15px}
.check{display:flex;align-items:center;gap:10px;color:var(--ink);font-size:15px;margin-top:14px}
.check input{width:22px;height:22px;min-height:0;margin:0;flex:none}
.job{display:grid;grid-template-columns:1fr 150px 44px;gap:8px;margin-top:8px}
.job button{border:1px solid var(--line);background:var(--chip);color:var(--ink);border-radius:10px;cursor:pointer;font-size:20px;line-height:1}
details{border-top:1px solid var(--line);padding:12px 0 2px}
details:first-of-type{border-top:0;padding-top:0}
summary{cursor:pointer;font-weight:600;list-style:none;display:flex;justify-content:space-between}
summary::after{content:"+";color:var(--muted)}
details[open] summary::after{content:"\2212"}
.help{font-size:13px;color:var(--muted);margin:6px 0 0}
.bar{height:10px;background:var(--chip);border-radius:99px;overflow:hidden;margin-top:12px;display:none}
.bar i{display:block;height:100%;width:0;background:var(--accent);transition:width .2s}
table{width:100%;border-collapse:collapse;font-size:14px}
td{padding:7px 0;border-top:1px solid var(--line);vertical-align:top}
td:last-child{text-align:right;color:var(--muted);white-space:nowrap;padding-left:10px}
.dot{display:inline-block;width:8px;height:8px;border-radius:50%;margin-right:8px;background:var(--line)}
.dot.ok{background:var(--ok)}.dot.bad{background:var(--bad)}
dialog{border:0;padding:0;border-radius:18px 18px 0 0;width:100%;max-width:560px;margin:auto auto 0;max-height:82vh;background:var(--card);color:var(--ink)}
dialog::backdrop{background:rgba(0,0,0,.45)}
.sheet-head{position:sticky;top:0;background:var(--card);padding:14px 16px 10px;border-bottom:1px solid var(--line);display:flex;justify-content:space-between;align-items:center}
.sheet-head b{font-size:17px}
.sheet-body{padding:4px 16px calc(16px + env(safe-area-inset-bottom))}
.grp{font-size:12px;text-transform:uppercase;letter-spacing:.06em;color:var(--muted);margin:16px 0 6px}
.opt{all:unset;box-sizing:border-box;display:block;width:100%;padding:11px 12px;border-radius:12px;border:1px solid var(--line);margin-bottom:8px;cursor:pointer}
.opt b{display:block;font-size:15px}
.opt small{color:var(--muted);font-size:13px}
.opt.cur{border-color:var(--sel);box-shadow:inset 0 0 0 1px var(--sel)}
.opt .tag{float:right;font-size:11px;background:var(--chip);color:var(--muted);padding:2px 7px;border-radius:99px;margin-left:6px}
.preset{display:grid;grid-template-columns:1fr auto;gap:4px 10px;align-items:center;padding:10px 0;border-top:1px solid var(--line)}
.preset:first-child{border-top:0;padding-top:0}
.preset small{grid-column:1;color:var(--muted);font-size:13px}
.preset .btns{grid-row:1/3;grid-column:2;display:flex;gap:6px}
.preset .btns button{padding:8px 11px}
.addrow{display:grid;grid-template-columns:1fr auto;gap:8px;margin-top:12px}
.awaybox{display:flex;justify-content:space-between;align-items:center;gap:12px}
.awaybox b{font-size:17px}
.awaybox button,.tag-row button,.preset .btns button{white-space:nowrap;flex:none}
.tag-row{padding:10px 0;border-top:1px solid var(--line)}
.tag-row:first-child{border-top:0;padding-top:0}
.tag-row .top{display:flex;justify-content:space-between;align-items:center;gap:10px}
.tag-row code{display:block;font-size:12px;color:var(--muted);word-break:break-all;margin-top:4px}
#toast{position:fixed;left:50%;bottom:calc(20px + env(safe-area-inset-bottom));transform:translateX(-50%) translateY(150%);background:var(--accent);color:var(--accent-ink);padding:11px 16px;border-radius:12px;font-size:14px;transition:transform .25s,opacity .25s;opacity:0;pointer-events:none;max-width:calc(100% - 32px);z-index:10}
#toast.show{transform:translateX(-50%) translateY(0);opacity:1}
</style></head><body><main>
<header><h1>Rīts display</h1><span id="conn" class="pill">connecting…</span></header>

<section class="card">
  <div class="screen"><img id="shot" alt="What the display shows now">
    <div class="grid" id="grid"></div></div>
  <p class="hint">Tap a quarter to choose what it shows.</p>
  <button id="refresh" class="primary">Refresh display now</button>
  <button id="liveBtn" class="secondary" style="width:100%;margin-top:8px">Live transport map for 10 minutes</button>
  <p id="meta" class="muted"></p>
</section>


<section class="card">
  <h2>Away</h2>
  <div class="awaybox"><div><b id="awayState">…</b><p class="help" id="awayHelp" style="margin:2px 0 0"></p></div><button class="secondary" id="awayBtn">…</button></div>
  <div class="row"><div><label for="awayPreset">While away, show</label><select id="awayPreset"></select></div>
  <div><label for="awayRefreshMinutes">Refresh while away</label><select id="awayRefreshMinutes"><option value="30">every 30 min</option><option value="60">every hour</option><option value="120">every 2 hours</option><option value="240">every 4 hours</option></select></div></div>
  <p class="help">A sticker at the front door switches this: tap it when you leave and again when you're back. Coming back puts your usual quarters back and fetches fresh data.</p>
</section>

<section class="card">
  <h2>Saved layouts</h2>
  <div id="presets"></div>
  <div class="addrow"><input id="presetName" maxlength="23" placeholder="Name, e.g. Morning" aria-label="Name for the current layout"><button class="secondary" id="presetSave">Save current</button></div>
  <p class="help">Saves the four quarters shown above. Switch with a tap here or with an NFC sticker.</p>
</section>

<section class="card">
  <h2>NFC stickers</h2>
  <p class="help" id="tagHelp" style="margin-top:0"></p>
  <div id="tags" style="margin-top:10px"></div>
</section>

<section class="card">
  <h2>Settings</h2>
  <details open><summary>Timing</summary>
    <label for="refreshMinutes">Full refresh with new data</label>
    <select id="refreshMinutes"><option value="5">every 5 minutes</option><option value="10">every 10 minutes</option><option value="15">every 15 minutes</option><option value="30">every 30 minutes</option><option value="60">every hour</option></select>
    <label for="liveSeconds">Transport quarters in between</label>
    <select id="liveSeconds"><option value="0">off</option><option value="30">every 30 seconds</option><option value="60">every minute</option><option value="120">every 2 minutes</option><option value="300">every 5 minutes</option></select>
    <div class="row"><div><label for="quietFrom">Pause from</label><select id="quietFrom"></select></div>
    <div><label for="quietTo">until</label><select id="quietTo"></select></div></div>
    <p class="help">No automatic refreshes in this window. Set both to the same hour to never pause.</p>
    <label class="check"><input type="checkbox" id="sleepWhenQuiet"> Sleep during the pause</label>
    <p class="help">Saves battery: the board switches off its Wi-Fi until the pause ends, so this page and the app can't reach it then. It shows "Nakts pauze" on the screen before it goes.</p>
  </details>
  <details><summary>Battery</summary>
    <label for="batteryPin">Battery sensor</label>
    <select id="batteryPin"><option value="0">none (USB or a power bank)</option><option value="35">GPIO 35</option><option value="34">GPIO 34</option><option value="32">GPIO 32</option><option value="33">GPIO 33</option><option value="36">GPIO 36 (VP)</option><option value="39">GPIO 39 (VN)</option></select>
    <div class="row"><div><label for="batteryRatio">Divider ratio</label><input id="batteryRatio" type="number" min="1" max="6" step="0.01" inputmode="decimal"></div>
    <div><label for="batteryLow">Warn at</label><select id="batteryLow"><option value="10">10%</option><option value="15">15%</option><option value="20">20%</option><option value="25">25%</option><option value="30">30%</option></select></div></div>
    <p class="help" id="batteryNow"></p>
    <p class="help">For a LiPo or 18650 cell: two equal resistors (100 kΩ) from the battery's + to GND, with the middle to the chosen pin; ratio 2. If the reading is off, measure the battery with a multimeter and set ratio = ratio × real ÷ shown. Below the warning level the display shows "Zema baterija" and the app notifies you; nearly empty, it shows "Baterija gandrīz tukša" and switches off until it's charged.</p>
  </details>
  <details><summary>Walking time to the stops</summary><div id="walks"></div>
    <p class="help">Used by the Leave-by quarter.</p></details>
  <details><summary>Guest Wi-Fi</summary>
    <label for="guestSsid">Network name</label><input id="guestSsid" autocomplete="off" maxlength="32">
    <label for="guestPass">Password</label><input id="guestPass" autocomplete="off" maxlength="63">
    <p class="help">Shown as a QR code and in plain text. Use your guest network, not the main one.</p></details>
  <details><summary>Budget sheet</summary>
    <p class="help">Not needed if you use the Rīts phone app: it sends the budget here by itself.</p>
    <label for="budgetUrl">Published CSV link</label><input id="budgetUrl" inputmode="url" placeholder="https://docs.google.com/…/pub?output=csv">
    <p class="help">In Google Sheets put this month's budget in A1 and what you've spent in B1 (for example =SUM(B3:B200)). Then File → Share → Publish to web → that sheet → CSV, and paste the link here.</p></details>
  <details><summary>Maintenance dates</summary><div id="jobs"></div>
    <button class="secondary" id="addJob" style="margin-top:10px">Add a date</button></details>
  <button id="save" class="primary" style="margin-top:16px">Save settings</button>
</section>

<section class="card">
  <h2>Update over Wi-Fi</h2>
  <p class="help" style="margin-top:0">In the Arduino IDE choose Sketch → Export Compiled Binary, then pick <b>Rits_Panel.ino.bin</b> from the sketch's build folder. Or upload straight from the IDE: Tools → Port → <b>rits</b> (network).</p>
  <input type="file" id="fw" accept=".bin" style="margin-top:12px">
  <button id="upload" class="primary" style="margin-top:10px" disabled>Install update</button>
  <div class="bar" id="bar"><i></i></div>
  <p id="fwmsg" class="muted"></p>
</section>

<section class="card"><h2>Data</h2><table id="sources"></table><p id="dev" class="muted"></p></section>

<dialog id="picker"><div class="sheet-head"><b id="pickTitle">Top left</b><button class="secondary" id="close">Close</button></div><div class="sheet-body" id="opts"></div></dialog>
<div id="toast" role="status"></div>
</main>
<script>
const $=s=>document.querySelector(s);
const QN=["Top left","Top right","Bottom left","Bottom right"];
let S=null,shown=-1,formFilled=false,pickQ=0,toastT;
function toast(t){const e=$("#toast");e.textContent=t;e.classList.add("show");clearTimeout(toastT);toastT=setTimeout(()=>e.classList.remove("show"),3500)}
async function post(url,body){const r=await fetch(url,{method:"POST",headers:{"Content-Type":"application/json"},body:JSON.stringify(body||{})});if(!r.ok)throw new Error(await r.text());return r}
function modName(id){const m=S.modules.find(m=>m.id==id);return m?m.name:id}
async function load(){
  try{const r=await fetch("/api/state",{cache:"no-store"});S=await r.json();
    $("#conn").className="pill ok";$("#conn").textContent=S.time;render()}
  catch(e){$("#conn").className="pill bad";$("#conn").textContent=S?"busy or offline":"offline"}
}
function render(){
  const g=$("#grid");
  if(!g.children.length)for(let q=0;q<4;q++){const b=document.createElement("button");b.className="q";b.onclick=()=>pick(q);b.appendChild(document.createElement("span"));g.appendChild(b)}
  [...g.children].forEach((b,q)=>{b.firstChild.textContent=modName(S.settings.layout[q]);b.setAttribute("aria-label",QN[q]+": "+modName(S.settings.layout[q])+". Tap to change.")});
  if(S.renders!==shown){shown=S.renders;$("#shot").src="/screen.bmp?r="+S.renders}
  $("#meta").textContent=S.liveMapLeft?"Live map: "+Math.ceil(S.liveMapLeft/60)+" min left, then the quarters come back":"Last full refresh "+(S.lastFull||"not yet")+" · next "+S.nextFull+(S.quiet?" · paused for the night":"")+(S.settings.away?" · away":"");
  const bt=S.battery;
  $("#batteryNow").textContent=!bt?"":bt.ok?`Now: ${bt.percent}% (${bt.volts.toFixed(2)} V)${bt.low?", low":""}.`:`No reading on this pin (${bt.volts.toFixed(2)} V). Check the wiring, the pin and the ratio.`;
  if(bt&&bt.ok)$("#meta").textContent+=" · battery "+bt.percent+"%"+(bt.low?", charge soon":"");
  $("#liveBtn").textContent=S.liveMapLeft?"Stop the live map":"Live transport map for 10 minutes";
  if(!formFilled)fillForm();
  renderAway();renderPresets();renderTags();
  $("#sources").innerHTML=S.sources.filter(s=>s.used).map(s=>`<tr><td><span class="dot ${s.ok?"ok":s.error?"bad":""}"></span>${s.name}${s.error?`<br><small style="color:var(--bad)">${esc(s.error)}</small>`:""}</td><td>${s.ok||"not yet"}</td></tr>`).join("")||"<tr><td>Nothing on screen needs data from the internet.</td><td></td></tr>";
  $("#dev").textContent=`Firmware ${S.version} · ${S.ip} · Wi-Fi ${S.rssi} dBm · up ${S.uptime} · ${Math.round(S.heap/1024)} KB free`;
}

// ---------- away, saved layouts, stickers ----------
let inApp=false;
window.addEventListener("message",e=>{if(e.source===parent&&e.data&&e.data.rits==="app"){inApp=true;inAppNfc=e.data.nfc;if(S)renderTags()}});
let inAppNfc=false;
if(parent!==window)parent.postMessage({rits:"hello"},"*");
function sinceText(t){const d=new Date(t*1000),n=new Date(),hm=d.toTimeString().slice(0,5);return d.toDateString()===n.toDateString()?hm:d.getDate()+"."+(d.getMonth()+1)+". "+hm}
function renderAway(){
  const c=S.settings;
  $("#awayState").textContent=c.away?"Away since "+sinceText(c.awaySince):"Home";
  $("#awayHelp").textContent=c.away?"Refreshing every "+c.awayRefreshMinutes+" minutes, no live transport updates.":"Refreshing as set below in Settings.";
  $("#awayBtn").textContent=c.away?"I'm back":"I'm leaving";
  const ap=$("#awayPreset");
  if(document.activeElement!==ap){ap.innerHTML="";ap.add(new Option("the same quarters",0));c.presets.forEach(p=>ap.add(new Option(p.name,p.id)));ap.value=c.awayPreset}
  if(document.activeElement!==$("#awayRefreshMinutes"))$("#awayRefreshMinutes").value=c.awayRefreshMinutes;
}
$("#liveBtn").onclick=async()=>{try{const r=await post("/api/tap",{tag:"livemap",from:"page"});toast((await r.json()).message);setTimeout(load,1500);setTimeout(load,6000)}catch(e){toast("Didn't work: "+e.message)}};
$("#awayBtn").onclick=async()=>{try{const r=await post("/api/tap",{tag:S.settings.away?"home":"away",from:"page"});toast((await r.json()).message);setTimeout(load,1500);setTimeout(load,8000)}catch(e){toast("Didn't work: "+e.message)}};
for(const id of["awayPreset","awayRefreshMinutes"])$("#"+id).onchange=async()=>{try{await post("/api/settings",{[id]:+$("#"+id).value});toast("Saved");setTimeout(load,1000)}catch(e){toast("Could not save: "+e.message)}};
function renderPresets(){
  const c=S.settings,el=$("#presets");
  el.innerHTML=c.presets.length?c.presets.map(p=>`<div class="preset"><b>${esc(p.name)}</b><small>${p.layout.map(modName).map(esc).join(" · ")}</small><div class="btns"><button class="secondary" data-apply="${p.id}">Show</button><button class="secondary" data-del="${p.id}" aria-label="Delete ${esc(p.name)}">×</button></div></div>`).join(""):`<p class="help" style="margin:0">None yet.</p>`;
  el.querySelectorAll("[data-apply]").forEach(b=>b.onclick=async()=>{try{const r=await post("/api/presets",{op:"apply",id:+b.dataset.apply});toast((await r.json()).message+" Drawing…");setTimeout(load,4000);setTimeout(load,12000)}catch(e){toast("Didn't work: "+e.message)}});
  el.querySelectorAll("[data-del]").forEach(b=>b.onclick=async()=>{const p=c.presets.find(p=>p.id==b.dataset.del);if(!confirm(`Delete "${p.name}"? A sticker for it will stop working.`))return;try{await post("/api/presets",{op:"delete",id:p.id});toast("Deleted");load()}catch(e){toast("Didn't work: "+e.message)}});
}
$("#presetSave").onclick=async()=>{const name=$("#presetName").value.trim();if(!name){$("#presetName").focus();return}
  const same=S.settings.presets.find(p=>p.name.toLowerCase()==name.toLowerCase());
  if(same&&!confirm(`Replace "${same.name}" with the quarters shown now? Its sticker keeps working.`))return;
  try{await post("/api/presets",{op:"save",name,id:same?same.id:0});$("#presetName").value="";toast("Saved \""+name+"\"");load()}catch(e){toast("Could not save: "+e.message)}};
function renderTags(){
  const host=location.host,list=[{tag:"door",name:"Front door",what:"Away when you leave, home when you're back"},{tag:"livemap",name:"Live transport map",what:"The whole screen for 10 minutes, every 30 seconds. Tap again to stop."}].concat(S.settings.presets.map(p=>({tag:"layout/"+p.id,name:"Layout: "+p.name,what:p.layout.map(modName).join(" · ")})));
  $("#tagHelp").innerHTML=inApp?(inAppNfc?"Tap <b>Write</b>, then hold a sticker to the back of the phone. Reading works with the phone unlocked; the Rīts app does the rest.":"This phone has no NFC, or it's switched off in Android settings."):"Write these with the <b>Rīts app</b> (Display tab, this page) for phones that have it. For any other phone, write the link with an app like NFC Tools: tapping opens it in the browser. The display's address must stay the same, so reserve it in your router.";
  $("#tags").innerHTML=list.map(t=>`<div class="tag-row"><div class="top"><div><b>${esc(t.name)}</b><br><small style="color:var(--muted)">${esc(t.what)}</small></div>${inApp?`<button class="secondary" data-write="${esc(t.tag)}" data-name="${esc(t.name)}"${inAppNfc?"":" disabled"}>Write</button>`:`<button class="secondary" data-copy="http://${host}/tap/${esc(t.tag)}">Copy link</button>`}</div><code>${inApp?"rits://tap/"+esc(t.tag):"http://"+esc(host)+"/tap/"+esc(t.tag)}</code></div>`).join("");
  $("#tags").querySelectorAll("[data-write]").forEach(b=>b.onclick=()=>parent.postMessage({rits:"writeTag",tag:b.dataset.write,name:b.dataset.name},"*"));
  $("#tags").querySelectorAll("[data-copy]").forEach(b=>b.onclick=async()=>{try{await navigator.clipboard.writeText(b.dataset.copy);toast("Copied")}catch(e){prompt("Copy this link:",b.dataset.copy)}});
}
function esc(s){return String(s).replace(/[&<>"]/g,c=>({"&":"&amp;","<":"&lt;",">":"&gt;",'"':"&quot;"}[c]))}
function fillForm(){
  formFilled=true;const c=S.settings;
  for(const id of["quietFrom","quietTo"]){const s=$("#"+id);s.innerHTML="";for(let h=0;h<24;h++)s.add(new Option(String(h).padStart(2,"0")+":00",h))}
  for(const id of["refreshMinutes","liveSeconds","quietFrom","quietTo","guestSsid","guestPass","budgetUrl","batteryPin","batteryRatio","batteryLow"])$("#"+id).value=c[id];
  $("#sleepWhenQuiet").checked=c.sleepWhenQuiet;
  $("#walks").innerHTML=S.groups.map((n,i)=>`<div class="walk"><span>${esc(n)}</span><input type="number" min="0" max="60" inputmode="numeric" value="${c.walk[i]}" aria-label="Minutes to ${esc(n)}"></div>`).join("");
  $("#jobs").innerHTML="";(c.jobs||[]).forEach(j=>addJob(j.name,j.date));
}
function addJob(name="",date=""){
  if($("#jobs").children.length>=8){toast("Up to 8 dates");return}
  const d=document.createElement("div");d.className="job";
  d.innerHTML=`<input placeholder="Boiler check" maxlength="31" aria-label="What"><input type="date" aria-label="When"><button aria-label="Remove">×</button>`;
  d.children[0].value=name;d.children[1].value=date;d.children[2].onclick=()=>d.remove();$("#jobs").appendChild(d);
}
$("#addJob").onclick=()=>addJob();
$("#save").onclick=async()=>{
  const c={sleepWhenQuiet:$("#sleepWhenQuiet").checked,batteryPin:+$("#batteryPin").value,batteryRatio:+$("#batteryRatio").value||2,batteryLow:+$("#batteryLow").value,
    refreshMinutes:+$("#refreshMinutes").value,liveSeconds:+$("#liveSeconds").value,quietFrom:+$("#quietFrom").value,quietTo:+$("#quietTo").value,
    guestSsid:$("#guestSsid").value,guestPass:$("#guestPass").value,budgetUrl:$("#budgetUrl").value.trim(),
    walk:[...$("#walks").querySelectorAll("input")].map(i=>+i.value||0),
    jobs:[...$("#jobs").children].map(d=>({name:d.children[0].value.trim(),date:d.children[1].value})).filter(j=>j.name&&j.date)};
  try{await post("/api/settings",c);toast("Saved. The display redraws in a moment.");formFilled=false;setTimeout(load,1500)}catch(e){toast("Could not save: "+e.message)}
};
function pick(q){
  pickQ=q;$("#pickTitle").textContent=QN[q];const cur=S.settings.layout[q];let html="",grp="";
  for(const m of S.modules){if(m.group!=grp){grp=m.group;html+=`<div class="grp">${grp}</div>`}
    html+=`<button class="opt${m.id==cur?" cur":""}" data-id="${m.id}">${m.live?'<span class="tag">live</span>':""}${m.setup?'<span class="tag">needs settings</span>':""}<b>${esc(m.name)}</b><small>${esc(m.desc)}</small></button>`}
  $("#opts").innerHTML=html;$("#opts").querySelectorAll(".opt").forEach(b=>b.onclick=()=>choose(b.dataset.id));
  $("#picker").showModal();
}
$("#close").onclick=()=>$("#picker").close();
$("#picker").addEventListener("click",e=>{if(e.target.id=="picker")$("#picker").close()});
async function choose(id){
  $("#picker").close();S.settings.layout[pickQ]=id;render();
  try{await post("/api/layout",{q:pickQ,id});toast(QN[pickQ]+": "+modName(id)+". Drawing…");setTimeout(load,4000);setTimeout(load,12000)}catch(e){toast("Could not change: "+e.message)}
}
$("#refresh").onclick=async()=>{
  const b=$("#refresh");b.disabled=true;
  try{await post("/api/refresh");toast("Fetching new data and redrawing. About 20 seconds.");setTimeout(load,15000);setTimeout(load,30000)}catch(e){toast("The display didn't answer")}
  setTimeout(()=>b.disabled=false,8000);
};
$("#fw").onchange=()=>{$("#upload").disabled=!$("#fw").files.length};
$("#upload").onclick=()=>{
  const f=$("#fw").files[0];if(!f)return;
  if(!/\.bin$/i.test(f.name)){toast("Pick the .bin file");return}
  const fd=new FormData();fd.append("firmware",f,f.name);
  const x=new XMLHttpRequest();$("#bar").style.display="block";$("#upload").disabled=true;$("#fwmsg").textContent="Uploading "+Math.round(f.size/1024)+" KB…";
  x.upload.onprogress=e=>{if(e.lengthComputable)$("#bar i").style.width=(e.loaded/e.total*100)+"%"};
  x.onload=()=>{if(x.status==200){$("#fwmsg").textContent="Installed. The display restarts and redraws in about 30 seconds.";waitBack()}else{$("#fwmsg").textContent="Update failed: "+x.responseText;$("#upload").disabled=false}};
  x.onerror=()=>{$("#fwmsg").textContent="Upload interrupted. Try again.";$("#upload").disabled=false};
  x.open("POST","/update");x.send(fd);
};
function waitBack(){let n=0;const t=setInterval(async()=>{n++;try{const r=await fetch("/api/state",{cache:"no-store"});if(r.ok){clearInterval(t);S=await r.json();formFilled=false;render();$("#fwmsg").textContent="Running firmware "+S.version+".";$("#bar").style.display="none"}}catch(e){}if(n>60)clearInterval(t)},3000)}
load();setInterval(load,10000);
</script></body></html>)rawliteral";
