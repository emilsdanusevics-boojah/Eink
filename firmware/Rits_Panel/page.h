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
#toast{position:fixed;left:50%;bottom:calc(20px + env(safe-area-inset-bottom));transform:translateX(-50%) translateY(150%);background:var(--accent);color:var(--accent-ink);padding:11px 16px;border-radius:12px;font-size:14px;transition:transform .25s,opacity .25s;opacity:0;pointer-events:none;max-width:calc(100% - 32px);z-index:10}
#toast.show{transform:translateX(-50%) translateY(0);opacity:1}
</style></head><body><main>
<header><h1>Rīts display</h1><span id="conn" class="pill">connecting…</span></header>

<section class="card">
  <div class="screen"><img id="shot" alt="What the display shows now">
    <div class="grid" id="grid"></div></div>
  <p class="hint">Tap a quarter to choose what it shows.</p>
  <button id="refresh" class="primary">Refresh display now</button>
  <p id="meta" class="muted"></p>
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
  $("#meta").textContent="Last full refresh "+(S.lastFull||"not yet")+" · next "+S.nextFull+(S.quiet?" · paused for the night":"");
  if(!formFilled)fillForm();
  $("#sources").innerHTML=S.sources.filter(s=>s.used).map(s=>`<tr><td><span class="dot ${s.ok?"ok":s.error?"bad":""}"></span>${s.name}${s.error?`<br><small style="color:var(--bad)">${esc(s.error)}</small>`:""}</td><td>${s.ok||"not yet"}</td></tr>`).join("")||"<tr><td>Nothing on screen needs data from the internet.</td><td></td></tr>";
  $("#dev").textContent=`Firmware ${S.version} · ${S.ip} · Wi-Fi ${S.rssi} dBm · up ${S.uptime} · ${Math.round(S.heap/1024)} KB free`;
}
function esc(s){return String(s).replace(/[&<>"]/g,c=>({"&":"&amp;","<":"&lt;",">":"&gt;",'"':"&quot;"}[c]))}
function fillForm(){
  formFilled=true;const c=S.settings;
  for(const id of["quietFrom","quietTo"]){const s=$("#"+id);s.innerHTML="";for(let h=0;h<24;h++)s.add(new Option(String(h).padStart(2,"0")+":00",h))}
  for(const id of["refreshMinutes","liveSeconds","quietFrom","quietTo","guestSsid","guestPass","budgetUrl"])$("#"+id).value=c[id];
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
  const c={refreshMinutes:+$("#refreshMinutes").value,liveSeconds:+$("#liveSeconds").value,quietFrom:+$("#quietFrom").value,quietTo:+$("#quietTo").value,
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
