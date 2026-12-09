#pragma once
#include <pgmspace.h>

#define COMMON_CSS R"CSS(
:root{--bg:#0f1720;--card:#18222e;--fg:#e8eef5;--mut:#8a9bb0;--acc:#3ddc97;--warn:#ffb347;--bad:#ff5f6d;--blue:#4fb3ff}
*{box-sizing:border-box}body{margin:0;font-family:system-ui,-apple-system,Segoe UI,Roboto,sans-serif;background:var(--bg);color:var(--fg)}
main{max-width:560px;margin:auto;padding:0 12px 40px}
.card{background:var(--card);border-radius:18px;padding:16px;margin:12px 0;box-shadow:0 4px 20px #0004}
h1{font-size:21px;margin:0}h2{font-size:16px;margin:0 0 10px}.sub{color:var(--mut);font-size:13px}
button{background:var(--acc);color:#04301c;border:0;border-radius:12px;padding:12px 16px;font-size:15px;font-weight:600;cursor:pointer}
button.sec{background:#2a3646;color:var(--fg)}button.bad{background:var(--bad);color:#fff}button:disabled{opacity:.5}
label{display:block;font-size:13px;color:var(--mut);margin:12px 0 4px}
input,select{width:100%;padding:10px;border-radius:10px;border:1px solid #2f3d4f;background:#101821;color:var(--fg);font-size:15px}
input[type=range]{padding:0;accent-color:var(--acc)}
.row{display:flex;gap:8px;align-items:center;flex-wrap:wrap}
.toast{position:fixed;left:50%;bottom:24px;transform:translateX(-50%);background:#000d;padding:10px 18px;border-radius:20px;opacity:0;transition:.3s;pointer-events:none}
)CSS"

static const char SETUP_HTML[] PROGMEM = R"HTML(<!DOCTYPE html><html lang="en"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1"><title>PlantPal setup</title><style>)HTML" COMMON_CSS R"HTML(
.net{display:flex;justify-content:space-between;padding:12px;border-radius:10px;background:#1f2b39;margin:6px 0;cursor:pointer}
.net:hover{background:#26354a}.hero{text-align:center;font-size:60px;margin-top:20px}
#st{margin-top:14px;font-size:15px}.ok{color:var(--acc)}.bad{color:var(--bad)}
</style></head><body><main>
<div class="hero">🌱</div>
<div class="card"><h1>Welcome to PlantPal</h1><p class="sub">Connect your plant to your home WiFi to see it and change its settings from any phone or computer at home.</p></div>
<div class="card" style="border:1px solid #2f3d4f"><b>💡 Tip:</b> <span class="sub">if pages don't load, turn off <b>mobile data</b> for a minute, then open <b>http://4.3.2.1</b> (type <b>http://</b>).</span></div>
<div class="card"><h2>1. Choose your WiFi</h2><div id="list" class="sub">Searching for networks…</div>
<button class="sec" onclick="scan(1)" style="margin-top:8px">↻ Search again</button>
<p class="sub">Your network is not in the list? Type its name below.</p></div>
<div class="card"><h2>2. Enter the password</h2>
<label>Network name</label><input id="ssid" autocomplete="off">
<label>Home WiFi password</label><input id="pass" type="password">
<label style="display:flex;gap:8px;align-items:center"><input type="checkbox" style="width:auto" onclick="pass.type=this.checked?'text':'password'"> Show password</label>
<button style="width:100%;margin-top:16px" id="go" onclick="go()">Connect</button>
<div id="st"></div></div>
</main><script>
const $=i=>document.getElementById(i);
function bars(r){return r>-55?'▂▄▆█':r>-67?'▂▄▆':r>-78?'▂▄':'▂'}
function scan(r){$('list').textContent='Searching for networks…';
 fetch('/api/scan'+(r?'?refresh=1':'')).then(r=>r.json()).then(j=>{
  $('list').innerHTML=j.nets.length?'':'No networks found';
  j.nets.forEach(n=>{const d=document.createElement('div');d.className='net';
   d.innerHTML=`<span></span><span class="sub">${n.lock?'🔒 ':''}${bars(n.rssi)}</span>`;d.firstChild.textContent=n.ssid;
   d.onclick=()=>{$('ssid').value=n.ssid;$('pass').focus()};$('list').appendChild(d)})}).catch(()=>setTimeout(()=>scan(),2500))}
function go(){const s=$('ssid').value.trim();if(!s){$('ssid').focus();return}
 $('go').disabled=true;$('st').innerHTML='Connecting… please wait (up to 40 seconds)';
 fetch('/api/connect',{method:'POST',body:new URLSearchParams({ssid:s,pass:$('pass').value})}).then(()=>setTimeout(poll,1500))}
let fails=0;
function poll(){fetch('/api/connstatus').then(r=>r.json()).then(j=>{fails=0;
 if(j.state=='connecting'){setTimeout(poll,1000);return}
 $('go').disabled=false;
 if(j.state=='ok'){let n=6;const tick=()=>{if(--n>0){$('st').innerHTML=`<div class="ok"><b>🎉 Connected!</b></div><p style="font-size:18px">Hotspot closes in <b>${n}</b> s…<br>your phone will go back to home WiFi.</p>`;setTimeout(tick,1000);return}
  $('st').innerHTML=`<div class="ok"><b>🎉 All set!</b></div><p>Your phone should be on home WiFi again. Tap to open your plant page:</p>
  <p><a style="color:var(--acc);font-size:18px" href="http://${j.host}">http://${j.host}</a><br>or <a style="color:var(--acc)" href="http://${j.ip}">http://${j.ip}</a></p>
  <p class="sub">If it doesn't open, check your phone is on home WiFi, or scan the QR code on the device screen.</p>`};tick()}
 else $('st').innerHTML='<span class="bad">'+({badpass:'❌ Wrong <b>home WiFi password</b>. Please type it again (it is case-sensitive).',
  notfound:'❌ Network not found. PlantPal only works with <b>2.4 GHz</b> WiFi – if your router uses separate names for 5 GHz, pick the 2.4 GHz one.'}[j.state]
  ||'❌ Could not connect to your home WiFi. Check the WiFi password and that the network is 2.4 GHz.')+'</span>'})
 .catch(()=>{if(++fails<20)setTimeout(poll,1500);else $('st').innerHTML='Lost contact. Check the device screen for the result.'})}
scan();
</script></body></html>)HTML";

static const char DASH_HTML[] PROGMEM = R"HTML(<!DOCTYPE html><html lang="en"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1"><meta name="theme-color" content="#0f1720"><title>PlantPal</title><style>)HTML" COMMON_CSS R"HTML(
header{display:flex;align-items:center;justify-content:space-between;padding:18px 18px 4px;max-width:560px;margin:auto}
.hero{display:flex;align-items:center;gap:10px}.hero svg{width:150px;height:170px;flex:none}
.big{font-size:56px;font-weight:700;line-height:1}.mood{font-size:19px;margin:8px 0 4px}
.bar{height:10px;background:#2a3646;border-radius:6px;position:relative;overflow:hidden;margin-top:12px}
.bar>i{position:absolute;left:0;top:0;bottom:0;background:var(--acc);border-radius:6px;transition:width .6s}
.bar>b{position:absolute;top:0;bottom:0;width:2px;background:var(--bad)}
.grid{display:grid;grid-template-columns:1fr 1fr;gap:10px}
.stat{background:#1f2b39;border-radius:12px;padding:12px}.stat .v{font-size:20px;font-weight:600}.stat .k{font-size:12px;color:var(--mut)}
canvas{width:100%;height:170px}
.log div{display:flex;flex-wrap:wrap;justify-content:space-between;gap:2px 10px;padding:8px 0;border-bottom:1px solid #243041;font-size:14px}.log .sub{text-align:right}
body{overflow-x:hidden}.hero>div{min-width:0}
.alert{background:#3a1f14;border:1px solid var(--warn);color:var(--warn);border-radius:16px;padding:14px;display:none}
.sw{display:flex;justify-content:space-between;align-items:center;margin:12px 0}.sw input{width:auto;transform:scale(1.5)}
details summary{cursor:pointer;font-weight:600;font-size:16px;list-style:none}details summary::after{content:' ›';color:var(--mut)}
details[open] summary{margin-bottom:6px}
.info div{display:flex;justify-content:space-between;padding:6px 0;font-size:14px;border-bottom:1px solid #243041}
.sway{transform-origin:75px 128px}.happy .sway{animation:sway 3s ease-in-out infinite}
@keyframes sway{0%,100%{transform:rotate(-3deg)}50%{transform:rotate(3deg)}}
.drop{animation:fall 1s linear infinite}@keyframes fall{from{transform:translateY(-10px);opacity:1}to{transform:translateY(80px);opacity:0}}
.sweat{animation:bob 1.4s ease-in-out infinite}@keyframes bob{50%{transform:translateY(4px)}}
.blink{animation:bl 1s steps(2) infinite}@keyframes bl{50%{opacity:0}}
</style></head><body>
<header><div><h1 id="name">PlantPal</h1><div class="sub" id="clock"></div></div><div class="sub" id="wifi"></div></header>
<main>
<div class="alert" id="tank"><b>⚠️ Water tank empty?</b><br>
I watered but the soil did not get wetter, so I stopped the pump to protect it from running dry.
Please refill the tank (and check the tube), then press the button below.
<span id="retryInfo"></span><br><br>
<button onclick="post('/api/ack').then(()=>{toast('Thanks! Auto-watering resumed');load()})">✅ Tank refilled</button></div>
<div class="card hero"><div id="plant"></div><div style="flex:1">
<div class="big"><span id="pct">--</span><span style="font-size:28px">%</span></div>
<div class="mood" id="mood">…</div><div class="sub" id="moodSub"></div>
<div class="bar"><i id="barI"></i><b id="barT"></b></div><div class="sub" style="margin-top:4px">soil moisture · red line = water below</div>
<div style="margin-top:10px;font-weight:600">⏭ <span id="next">…</span></div></div></div>

<div class="card"><h2>💧 Water now</h2><div class="row">
<select id="dose" style="width:auto"><option value="2000">2 sec</option><option value="3000" selected>3 sec</option><option value="5000">5 sec</option><option value="8000">8 sec</option><option value="12000">12 sec</option></select>
<button id="wbtn" onclick="water()" style="flex:1">Water</button></div></div>

<div class="card"><details id="testBox" ontoggle="testMode(this.open)"><summary>🧪 Test pump &amp; sensor</summary>
<p class="sub">Turn the pump on and watch the sensor react live. The pump turns itself off after 20 s for safety. Auto-watering pauses while this is open.</p>
<button id="pbtn" style="width:100%;font-size:18px;padding:16px" onclick="pumpToggle()">Pump ON</button>
<div class="grid" style="margin-top:10px">
<div class="stat"><div class="v" id="tPct">-</div><div class="k">moisture</div></div>
<div class="stat"><div class="v" id="tRaw">-</div><div class="k">raw sensor value (lower = wetter)</div></div></div>
<canvas id="live" width="600" height="200" style="margin-top:10px"></canvas>
</details></div>

<div class="card"><div class="grid">
<div class="stat"><div class="v" id="sToday">-</div><div class="k">waterings today</div></div>
<div class="stat"><div class="v" id="sMlToday">-</div><div class="k">water today</div></div>
<div class="stat"><div class="v" id="sLast">-</div><div class="k">last watered</div></div>
<div class="stat"><div class="v" id="sWeek">-</div><div class="k">water last 7 days</div></div>
<div class="stat"><div class="v" id="sMode">-</div><div class="k">mode</div></div>
<div class="stat"><div class="v" id="sTotal">-</div><div class="k">total water (all time, only waterings that reached the soil)</div></div>
</div></div>

<div class="card"><h2>📈 Last 24 hours</h2><canvas id="ch" width="600" height="220"></canvas></div>
<div class="card"><h2>💧 Water per day, ml (14 days)</h2><canvas id="vol" width="600" height="220"></canvas></div>
<div class="card"><h2>🕘 Recent watering</h2><div class="log" id="log"><div class="sub">Nothing yet</div></div></div>

<div class="card"><details><summary>⚙️ Settings</summary>
<label>Plant name</label><input id="f_name" maxlength="23">
<div class="sw"><span>Automatic watering</span><input type="checkbox" id="f_auto"></div>
<label>Water when moisture is below <b id="l_thr"></b>%</label><input type="range" id="f_threshold" min="5" max="90" oninput="l_thr.textContent=this.value">
<label>Pump time per watering (seconds) <span class="sub" id="l_doseMl"></span></label><input type="number" id="f_dose" min="0.5" max="60" step="0.5" oninput="doseMl()">
<label>Wait after watering before checking again (minutes)</label><input type="number" id="f_soakMin" min="1" max="240">
<label>Max automatic waterings per day</label><input type="number" id="f_maxDoses" min="1" max="24">
<div class="sw"><span>Quiet hours (no auto watering)</span><input type="checkbox" id="f_quiet"></div>
<div class="row"><div style="flex:1"><label>From (hour)</label><input type="number" id="f_quietStart" min="0" max="23"></div>
<div style="flex:1"><label>To (hour)</label><input type="number" id="f_quietEnd" min="0" max="23"></div></div>
<label>Time zone</label><select id="f_tz">
<option value="CET-1CEST,M3.5.0,M10.5.0/3">Central Europe (Stockholm, Berlin, Paris)</option>
<option value="GMT0BST,M3.5.0/1,M10.5.0">UK / Ireland</option>
<option value="EET-2EEST,M3.5.0/3,M10.5.0/4">Eastern Europe (Helsinki, Athens)</option>
<option value="<+0330>-3:30">Iran (Tehran)</option>
<option value="<+04>-4">Gulf (Dubai)</option>
<option value="IST-5:30">India</option>
<option value="CST-8">China</option>
<option value="JST-9">Japan</option>
<option value="AEST-10AEDT,M10.1.0,M4.1.0/3">Australia East</option>
<option value="EST5EDT,M3.2.0,M11.1.0">US Eastern</option>
<option value="CST6CDT,M3.2.0,M11.1.0">US Central</option>
<option value="MST7MDT,M3.2.0,M11.1.0">US Mountain</option>
<option value="PST8PDT,M3.2.0,M11.1.0">US Pacific</option>
<option value="UTC0">UTC</option></select>
<h2 style="margin-top:20px">🚰 Pump &amp; dry-run protection</h2>
<p class="sub">After each automatic watering the plant checks that the soil got wetter. If it doesn't, the tank is probably empty and the pump is locked so it never runs dry.</p>
<label>Pump flow (ml per minute)</label><input type="number" id="f_flowMlMin" min="50" max="5000" oninput="doseMl()">
<label>A watering counts only if moisture rises within (minutes)</label><input type="number" id="f_riseCheckMin" min="1" max="120">
<label>Soil must get wetter by at least (%)</label><input type="number" id="f_riseMinPct" min="1" max="50">
<label>Lock pump after this many waterings in a row with no change</label><input type="number" id="f_noRiseLimit" min="1" max="10">
<label>While locked, try one watering every (hours, 0 = never)</label><input type="number" id="f_retryHours" min="0" max="72">
<label>Longest single pump run (seconds)</label><input type="number" id="f_maxPumpSec" min="1" max="60">
<label>Max pump time per day (seconds)</label><input type="number" id="f_maxDaySec" min="5" max="1800">
<h2 style="margin-top:20px">🖥 Screen &amp; access</h2>
<label>Screen brightness</label><input type="range" id="f_brightness" min="10" max="255">
<label>Screen turns off after</label><select id="f_screenTimeout"><option value="30">30 seconds</option><option value="60">1 minute</option><option value="300">5 minutes</option><option value="0">Never</option></select>
<label>Page password (user name: admin) <span id="pwState"></span></label>
<input id="f_webpass" type="password" placeholder="type a new password to change it" autocomplete="new-password">
<label style="display:flex;gap:8px;align-items:center"><input type="checkbox" id="f_nopass" style="width:auto"> Remove password</label>
<button style="width:100%;margin-top:18px" onclick="save()">Save settings</button>
<button class="sec" style="width:100%;margin-top:10px" onclick="if(confirm('Reset all settings to defaults? (Name, time zone, calibration, WiFi and password are kept)'))post('/api/resetsettings').then(()=>{toast('Defaults restored');filled=false;load()})">Reset settings to defaults</button>
</details></div>

<div class="card"><details id="tsBox"><summary>🌍 Remote access (Tailscale)</summary>
<p class="sub">Open this page from anywhere: the plant joins your own Tailscale network. Install the Tailscale app on your phone and log in with the same account.</p>
<div class="info"><div><span>Status</span><b id="tsState">-</b></div><div><span>Remote address</span><span id="tsAddr">-</span></div></div>
<div id="tsLogin" style="display:none;margin-top:10px" class="alert"><b>Approve the plant:</b> open this link (or scan the QR code on the device screen), log in to Tailscale and tap <b>Connect</b>:<br><a id="tsUrl" target="_blank" style="color:var(--acc);word-break:break-all"></a></div>
<p class="sub" id="tsPwWarn" style="color:var(--warn)">⚠️ Set a page password in Settings first. Without one, the page refuses remote visitors.</p>
<label>Auth key (optional, tskey-auth-…). Leave empty to approve with a login link instead.</label>
<input id="ts_key" type="password" autocomplete="off" placeholder="leave empty to use a login link">
<div class="row" style="margin-top:12px"><button id="tsBtn" onclick="tsSet()" style="flex:1">Turn on</button>
<button class="sec" onclick="if(confirm('Remove this plant from Tailscale? You will need to approve it again.'))post('/api/remote',{on:0,forget:1}).then(()=>toast('Restarting…'))">Forget login</button></div>
<p class="sub">Changing this restarts the device (watering is not affected).</p>
</details></div>

<div class="card"><details><summary>🎯 Sensor calibration</summary>
<p class="sub">Calibrate once so 0% means bone dry and 100% means in water. Sensor reading now: <b id="cRaw">-</b><br>
Dry: <b id="cDry">-</b> · Wet: <b id="cWet">-</b></p>
<p>1. Pull the sensor out, wipe it dry, hold it in the air:</p><button class="sec" onclick="cal('dry')">Save as DRY</button>
<p>2. Put the sensor in a glass of water (up to the line):</p><button class="sec" onclick="cal('wet')">Save as WET</button>
<p><button class="sec" onclick="cal('default')">Restore defaults</button></p>
</details></div>

<div class="card"><details><summary>📟 Device</summary><div class="info">
<div><span>Firmware</span><span id="dFw"></span></div><div><span>WiFi</span><span id="dSsid"></span></div>
<div><span>IP address</span><span id="dIp"></span></div><div><span>Signal</span><span id="dRssi"></span></div>
<div><span>Running for</span><span id="dUp"></span></div><div><span>Total pump time</span><span id="dPump"></span></div></div>
<h2 style="margin-top:18px">Firmware update</h2>
<div class="info"><div><span>This device</span><span id="uCur"></span></div><div><span>Newest on GitHub</span><span id="uNew">not checked yet</span></div></div>
<div id="uNotes" class="sub" style="margin-top:6px"></div>
<div class="row" style="margin-top:10px"><button class="sec" onclick="fwCheck()">Check for update</button>
<button id="uInst" style="display:none" onclick="fwInstall()">Install update</button></div>
<div class="sw"><span>Install updates automatically (checks daily)</span><input type="checkbox" id="f_autoUpdate" onchange="post('/api/settings',{autoUpdate:this.checked?1:0}).then(()=>toast('Saved'))"></div>
<p class="sub">Or install a file yourself (from a <a style="color:var(--acc)" href="https://github.com/amriazi/plantpal-atoms3r/releases" target="_blank">release</a>, <code>firmware.bin</code>):</p><input type="file" id="fw" accept=".bin">
<button class="sec" style="margin-top:8px" onclick="ota()">Upload</button> <span id="otaSt" class="sub"></span>
<h2 style="margin-top:18px">Reset</h2><div class="row">
<button class="sec" onclick="if(confirm('Forget WiFi and start setup hotspot?'))post('/api/wifireset').then(()=>toast('Restarting into setup…'))">Change WiFi</button>
<button class="sec" onclick="if(confirm('Clear watering statistics and log?'))post('/api/resetstats').then(()=>{toast('Statistics cleared');load();hist()})">Clear statistics</button>
<button class="bad" onclick="if(confirm('Erase ALL settings and history?'))post('/api/factory').then(()=>toast('Factory reset…'))">Factory reset</button></div>
<p class="sub">On the device: double-click = water · hold 1 s = menu (test pump, settings) · hold 3 s = change WiFi · hold 8 s = factory reset.</p>
</details></div>
</main><div class="toast" id="toast"></div>
<script>
const $=i=>document.getElementById(i);let S={},filled=false,lastMood='';
function toast(t){const e=$('toast');e.textContent=t;e.style.opacity=1;clearTimeout(e._t);e._t=setTimeout(()=>e.style.opacity=0,2200)}
function post(u,d){return fetch(u,{method:'POST',body:d?new URLSearchParams(d):null}).then(r=>r.json())}
function ago(s){if(s<0)return'never';if(s<60)return'just now';if(s<3600)return Math.floor(s/60)+' min ago';if(s<86400)return Math.floor(s/3600)+'h '+Math.floor(s%3600/60)+'m ago';return Math.floor(s/86400)+' days ago'}
function dur(s){const d=Math.floor(s/86400),h=Math.floor(s%86400/3600),m=Math.floor(s%3600/60);return(d?d+'d ':'')+h+'h '+m+'m'}
const SUB={happy:'Everything is perfect.',ok:'Doing well. I will ask for water soon.',thirsty:'I need water! Watering when allowed.',soaked:'The soil is very wet. Maybe less water?',watering:'Drinking now…',worried:'Is the water tank empty?'};
function plant(m){
 const w=m=='thirsty'?1:m=='worried'?.6:0,hx=75+w*22,hy=55+w*16;
 const pc={happy:'#ff7eb6',ok:'#ffa94d',soaked:'#7ec8ff',watering:'#ff7eb6'}[m]||'#c9a27a';
 const st='stroke="#333" stroke-width="2.2" fill="none" stroke-linecap="round"';
 let p='';for(let i=0;i<8;i++){const a=i*Math.PI/4;p+=`<circle cx="${hx+Math.cos(a)*18}" cy="${hy+Math.sin(a)*18}" r="10" fill="${pc}"/>`}
 const dots=`<circle cx="${hx-6}" cy="${hy-3}" r="2.6" fill="#333"/><circle cx="${hx+6}" cy="${hy-3}" r="2.6" fill="#333"/>`;
 const arcs=`<path d="M${hx-9} ${hy-2}q3-5 6 0M${hx+3} ${hy-2}q3-5 6 0" ${st}/>`;
 let f='',x='';
 if(m=='happy')f=arcs+`<path d="M${hx-6} ${hy+4}q6 7 12 0" ${st}/><circle cx="${hx-11}" cy="${hy+4}" r="2.6" fill="#ff9aa2"/><circle cx="${hx+11}" cy="${hy+4}" r="2.6" fill="#ff9aa2"/>`;
 if(m=='ok')f=dots+`<path d="M${hx-5} ${hy+5}q5 3 10 0" ${st}/>`;
 if(m=='thirsty'){f=dots+`<path d="M${hx-10} ${hy-9}l6 3M${hx+10} ${hy-9}l-6 3M${hx-6} ${hy+9}q6-6 12 0" ${st}/>`;x=`<path class="sweat" d="M${hx+19} ${hy-20}q5 7 0 10q-5-3 0-10z" fill="#7ec8ff"/>`}
 if(m=='soaked'){f=`<path d="M${hx-9} ${hy-6}l5 5m0-5l-5 5M${hx+4} ${hy-6}l5 5m0-5l-5 5M${hx-6} ${hy+6}q2-3 4 0t4 0t4 0" ${st}/>`;x=`<ellipse cx="75" cy="167" rx="60" ry="3" fill="#4fb3ff"/>`}
 if(m=='watering'){f=arcs+`<circle cx="${hx}" cy="${hy+6}" r="3.5" fill="#333"/>`;for(let i=0;i<6;i++)x+=`<path class="drop" style="animation-delay:${i*.17}s" d="M${15+i*24} 4q4 6 0 9q-4-3 0-9z" fill="#4fb3ff"/>`}
 if(m=='worried'){f=dots+`<path d="M${hx-10} ${hy-7}l6-3M${hx+10} ${hy-7}l-6-3M${hx-5} ${hy+7}h10" ${st}/>`;x=`<text class="blink" x="128" y="30" font-size="30" font-weight="bold" fill="#ff5f6d">!</text>`}
 const lc=w>.8?'#8c963c':'#2fbf71';
 return `<svg viewBox="0 0 150 170" class="${m}">${x}<g class="sway"><path d="M75 124Q${75+w*26} ${92-w*6} ${hx} ${hy}" stroke="#3ddc97" stroke-width="5" fill="none" stroke-linecap="round"/>
 <ellipse cx="60" cy="${106+w*5}" rx="14" ry="5" fill="${lc}" transform="rotate(${-25+w*45} 60 ${106+w*5})"/>
 <ellipse cx="${90+w*4}" cy="${97+w*6}" rx="14" ry="5" fill="${lc}" transform="rotate(${25+w*30} ${90+w*4} ${97+w*6})"/>
 ${p}<circle cx="${hx}" cy="${hy}" r="14" fill="#ffd650"/>${f}</g>
 <path d="M47 128h56l-7 38h-42z" fill="#c2603a"/><rect x="40" y="120" width="70" height="11" rx="3" fill="#d9774f"/></svg>`}
function load(){fetch('/api/status').then(r=>r.json()).then(s=>{S=s;
 $('name').textContent='🌱 '+s.name;document.title=s.name+' · PlantPal';
 $('clock').textContent=s.time||'';$('wifi').textContent=s.ssid?'📶 '+s.ssid:'';
 if(s.mood!=lastMood){$('plant').innerHTML=plant(s.mood);lastMood=s.mood}
 $('pct').textContent=s.pct;$('mood').textContent=s.moodText;$('moodSub').textContent=s.sensor===false?'Sensor not detected: plug the watering unit into the Grove port':SUB[s.mood];
 $('barI').style.width=s.pct+'%';$('barT').style.left=s.threshold+'%';
 $('barI').style.background={thirsty:'var(--warn)',worried:'var(--bad)',soaked:'var(--blue)',watering:'var(--blue)'}[s.mood]||'var(--acc)';
 $('tank').style.display=s.tank?'block':'none';
 $('wbtn').textContent=s.pumping?'⏹ Stop ('+Math.ceil(s.pumpLeft/1000)+'s)':'💧 Water';
 $('sToday').textContent=s.dosesToday;$('sLast').textContent=ago(s.lastAgo);
 $('sMode').textContent=s.tank?'Locked':s.auto?'Auto':'Manual';$('sTotal').textContent=vol(s.totalMl)+(s.failedDoses?' · ❌'+s.failedDoses:'');
 $('sMlToday').textContent=vol(s.todayMl);$('next').textContent=s.next;
 $('retryInfo').textContent=s.retryHours&&s.auto?' (I will also try one watering every '+s.retryHours+' h, and unlock myself if the soil gets wetter.)':'';
 $('cRaw').textContent=s.raw;$('cDry').textContent=s.rawDry;$('cWet').textContent=s.rawWet;
 $('dFw').textContent=s.fw;$('dSsid').textContent=s.ssid;$('dIp').textContent=s.ip;
 $('dRssi').textContent=s.rssi+' dBm';$('dUp').textContent=dur(s.uptime);$('dPump').textContent=Math.round(s.totalPumpMs/1000)+' s';
 $('tsState').textContent=s.tsState;$('tsAddr').innerHTML=s.tsIp?`<a style="color:var(--acc)" href="http://${s.tsIp}/">http://${s.tsIp}</a> · http://plantpal`:'-';
 $('tsBtn').textContent=s.tsOn?'Turn off':'Turn on';$('tsPwWarn').style.display=s.pw?'none':'block';
 $('tsLogin').style.display=s.tsUrl?'block':'none';if(s.tsUrl){$('tsUrl').href=s.tsUrl;$('tsUrl').textContent=s.tsUrl}
 $('uCur').textContent=s.fw;if(s.fwLatest)$('uNew').textContent=s.fwLatest+(s.fwAvail?' · new!':' · up to date');
 if(s.fwErr)$('uNew').textContent='⚠️ '+s.fwErr;$('uInst').style.display=s.fwAvail?'':'none';$('uInst').textContent='Install '+(s.fwLatest||'');
 $('uNotes').textContent=s.fwAvail&&s.fwNotes?'What's new: '+s.fwNotes:'';$('f_autoUpdate').checked=s.autoUpdate;
 if(!filled){filled=true;fill(s)}}).catch(()=>{$('mood').textContent='Device offline…'})}
function fwCheck(){$('uNew').textContent='checking…';post('/api/fwcheck').then(()=>load())}
function fwInstall(){if(!confirm('Install '+S.fwLatest+' now? The plant restarts after about a minute.'))return;
 post('/api/fwinstall').then(()=>{toast('Updating… the page reloads by itself');setTimeout(()=>location.reload(),75000)})}
function tsSet(){const on=!S.tsOn,k=$('ts_key').value.trim();
 if(on&&!S.pw&&!confirm('No page password is set, so remote visitors will be refused until you set one. Continue?'))return;
 post('/api/remote',Object.assign({on:on?1:0},k?{key:k}:{})).then(()=>{toast('Restarting… reload in 20 s');$('ts_key').value=''})}
function vol(ml){return ml>=1000?(ml/1000).toFixed(2)+' L':ml+' ml'}
function doseMl(){$('l_doseMl').textContent='≈ '+Math.round($('f_dose').value*$('f_flowMlMin').value/60)+' ml'}
function fill(s){$('f_name').value=s.name;$('f_auto').checked=s.auto;$('f_threshold').value=s.threshold;$('l_thr').textContent=s.threshold;
 $('f_dose').value=s.doseMs/1000;$('f_soakMin').value=s.soakMin;$('f_maxDoses').value=s.maxDoses;$('f_quiet').checked=s.quiet;
 $('f_quietStart').value=s.quietStart;$('f_quietEnd').value=s.quietEnd;$('f_brightness').value=s.brightness;$('f_screenTimeout').value=s.screenTimeout;
 ['flowMlMin','riseCheckMin','riseMinPct','noRiseLimit','retryHours','maxPumpSec','maxDaySec'].forEach(k=>$('f_'+k).value=s[k]);doseMl();
 $('pwState').textContent=s.pw?'· set ✓':'· not set';$('f_webpass').value='';$('f_nopass').checked=false;const tz=$('f_tz');if(![...tz.options].some(o=>o.value==s.tz))tz.add(new Option(s.tz,s.tz));tz.value=s.tz}
function save(){post('/api/settings',{name:$('f_name').value,auto:$('f_auto').checked?1:0,threshold:$('f_threshold').value,
 doseMs:Math.round($('f_dose').value*1000),soakMin:$('f_soakMin').value,maxDoses:$('f_maxDoses').value,quiet:$('f_quiet').checked?1:0,
 quietStart:$('f_quietStart').value,quietEnd:$('f_quietEnd').value,tz:$('f_tz').value,brightness:$('f_brightness').value,
 screenTimeout:$('f_screenTimeout').value,flowMlMin:$('f_flowMlMin').value,riseCheckMin:$('f_riseCheckMin').value,riseMinPct:$('f_riseMinPct').value,
 noRiseLimit:$('f_noRiseLimit').value,retryHours:$('f_retryHours').value,maxPumpSec:$('f_maxPumpSec').value,maxDaySec:$('f_maxDaySec').value,...($('f_nopass').checked?{webpass:''}:$('f_webpass').value?{webpass:$('f_webpass').value}:{})}).then(()=>{toast('Settings saved ✓');filled=false;load();hist()})}
function water(){if(S.pumping)post('/api/stop').then(load);else post('/api/water',{ms:$('dose').value}).then(j=>{toast(j.ok?'Watering 💧':'Pump busy or daily limit reached');load()})}
function cal(w){post('/api/calibrate',{which:w}).then(j=>{toast('Saved ('+j.raw+')');load()})}
function hist(){fetch('/api/history').then(r=>r.json()).then(h=>{chart(h);volChart(h.days);$('sWeek').textContent=vol(h.days.slice(0,7).reduce((a,b)=>a+b,0));
 const L=$('log');if(!h.log.length)return;L.innerHTML='';
 h.log.forEach(e=>{const when=e.t?new Date(e.t*1000).toLocaleString([], {weekday:'short',hour:'2-digit',minute:'2-digit'}):ago(h.uptime-e.upt);
  const d=document.createElement('div');d.innerHTML=`<span>${when}</span><span class="sub">${e.manual?'👆 manual':'🤖 auto'} · ${(e.ms/1000).toFixed(1)}s ≈ ${Math.round(e.ms*h.flow/60000)} ml · ${e.before}%→${e.after}% ${['⏳ checking','✅','❌ no rise (not counted)','🧪 test','✅'][e.res]}</span>`;L.appendChild(d)})})}
function chart(h){const c=$('ch'),x=c.getContext('2d'),W=c.width,H=c.height,L=40,d=h.data,T=S.threshold||35;x.clearRect(0,0,W,H);
 const Y=v=>H-24-(H-34)*v/100;x.font='18px system-ui';x.fillStyle='#8a9bb0';x.strokeStyle='#243041';
 for(let p=0;p<=100;p+=50){x.beginPath();x.moveTo(L,Y(p));x.lineTo(W,Y(p));x.stroke();x.fillText(p+'%',0,Y(p)+6)}
 x.strokeStyle='#ff5f6d';x.setLineDash([8,8]);x.beginPath();x.moveTo(L,Y(T));x.lineTo(W,Y(T));x.stroke();x.setLineDash([]);
 if(d.length<2){x.fillText('Collecting data… one point every 10 minutes',L+10,H/2);return}
 const X=i=>L+(W-L)*i/(d.length-1);x.fillText(Math.round(d.length*h.interval/3600)+'h ago',L,H-2);x.fillText('now',W-36,H-2);
 const g=x.createLinearGradient(0,0,0,H);g.addColorStop(0,'#3ddc9766');g.addColorStop(1,'#3ddc9700');
 x.beginPath();x.moveTo(X(0),Y(d[0]));d.forEach((v,i)=>x.lineTo(X(i),Y(v)));x.lineTo(X(d.length-1),Y(0));x.lineTo(X(0),Y(0));x.fillStyle=g;x.fill();
 x.beginPath();d.forEach((v,i)=>i?x.lineTo(X(i),Y(v)):x.moveTo(X(i),Y(v)));x.strokeStyle='#3ddc97';x.lineWidth=3;x.stroke();x.lineWidth=1}
function volChart(days){const c=$('vol'),x=c.getContext('2d'),W=c.width,H=c.height,n=days.length,L=50;x.clearRect(0,0,W,H);
 const d=[...days].reverse(),mx=Math.max(100,...d),bw=(W-L)/n;x.font='17px system-ui';x.fillStyle='#8a9bb0';x.strokeStyle='#243041';
 [0,.5,1].forEach(f=>{const y=H-26-(H-40)*f;x.beginPath();x.moveTo(L,y);x.lineTo(W,y);x.stroke();x.fillText(Math.round(mx*f),0,y+6)});
 d.forEach((v,i)=>{const h=(H-40)*v/mx,X=L+i*bw+4;x.fillStyle=i==n-1?'#3ddc97':'#4fb3ff';x.fillRect(X,H-26-h,bw-8,h);
  if(v&&bw>30){x.fillStyle='#e8eef5';x.fillText(v,X,H-30-h)}});
 x.fillStyle='#8a9bb0';x.fillText(n+' days ago',L,H-4);x.fillText('today',W-48,H-4)}
function ota(){const f=$('fw').files[0];if(!f)return;const fd=new FormData();fd.append('fw',f);const r=new XMLHttpRequest();
 r.upload.onprogress=e=>$('otaSt').textContent=Math.round(e.loaded/e.total*100)+'%';
 r.onload=()=>{$('otaSt').textContent=r.responseText=='OK'?'Done! Restarting…':'Failed';if(r.responseText=='OK')setTimeout(()=>location.reload(),8000)};
 r.open('POST','/update');r.send(fd)}
let testT=null,liveD=[];
function testMode(on){post('/api/test',{on:on?1:0});clearInterval(testT);liveD=[];
 if(on)testT=setInterval(()=>fetch('/api/status').then(r=>r.json()).then(s=>{S=s;
  $('tPct').textContent=s.pct+'%';$('tRaw').textContent=s.raw;
  const b=$('pbtn');b.textContent=s.pumping?'⏹ Pump OFF ('+Math.ceil(s.pumpLeft/1000)+'s left)':'💧 Pump ON';b.className=s.pumping?'bad':'';
  liveD.push([s.raw,s.pumping]);if(liveD.length>120)liveD.shift();drawLive()}),500)}
function pumpToggle(){post(S.pumping?'/api/stop':'/api/pump').then(j=>{if(j.ok===false)toast('Pump not available (daily limit?)')})}
function drawLive(){const c=$('live'),x=c.getContext('2d'),W=c.width,H=c.height;x.clearRect(0,0,W,H);if(liveD.length<2)return;
 let mn=Math.min(...liveD.map(d=>d[0])),mx=Math.max(...liveD.map(d=>d[0]));if(mx-mn<40){const m=(mx+mn)/2;mn=m-20;mx=m+20}
 const X=i=>W*i/119,Y=v=>10+(H-20)*(v-mn)/(mx-mn);
 liveD.forEach((d,i)=>{if(d[1]){x.fillStyle='#4fb3ff22';x.fillRect(X(i),0,W/119+1,H)}});
 x.beginPath();liveD.forEach((d,i)=>i?x.lineTo(X(i),Y(d[0])):x.moveTo(X(i),Y(d[0])));x.strokeStyle='#3ddc97';x.lineWidth=3;x.stroke();
 x.fillStyle='#8a9bb0';x.font='18px system-ui';x.fillText('wetter ↑',6,22);x.fillText('last 60 s · blue = pump on',W-230,H-6)}
window.addEventListener('pagehide',()=>{if($('testBox').open)navigator.sendBeacon('/api/test',new URLSearchParams({on:0}))});
load();hist();setInterval(load,2000);setInterval(hist,60000);
</script></body></html>)HTML";
