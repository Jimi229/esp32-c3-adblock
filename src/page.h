#pragma once
// Dashboard HTML for the ESP32 AdBlocker web UI, kept in its own header so the
// Arduino IDE preprocessor doesn't choke on the inlined markup (issue #6).

const char PAGE[] PROGMEM = R"HTML(<!doctype html><html><head><meta charset=utf-8><meta name=viewport content="width=device-width,initial-scale=1">
<title>ESP32 AdBlock</title><style>
:root{
  --bg:#0a0e14;
  --surface:#151b23;
  --surface-2:#1c2330;
  --border:#2d3643;
  --text:#e6edf3;
  --text-dim:#8b949e;
  --accent:#3fb950;
  --accent-dim:#238636;
  --danger:#f85149;
  --warn:#f0883e;
  --blue:#58a6ff;
  --radius:10px;
}
*{box-sizing:border-box}
body{font:14px/1.5 system-ui,-apple-system,sans-serif;margin:0;background:var(--bg);color:var(--text)}
header{background:linear-gradient(180deg,#161b22 0%,#0d1117 100%);border-bottom:1px solid var(--border);padding:16px 20px}
h1{margin:0;font-size:18px;font-weight:700;display:flex;align-items:baseline;gap:8px}
h1 span#host{color:var(--text-dim);font-size:13px;font-weight:400}
.wrap{padding:16px;max-width:1000px;margin:auto}
section{background:var(--surface);border:1px solid var(--border);border-radius:var(--radius);padding:16px 18px;margin-bottom:14px}
section h2{font-size:12px;font-weight:600;color:var(--text-dim);text-transform:uppercase;letter-spacing:.5px;margin:0 0 12px}
.cards{display:grid;grid-template-columns:repeat(auto-fit,minmax(105px,1fr));gap:10px;margin-bottom:14px}
.card{background:var(--surface);border:1px solid var(--border);border-radius:8px;padding:12px 14px}
.card .v{font-size:20px;font-weight:700;margin-bottom:2px}
.card .l{font-size:11px;color:var(--text-dim);text-transform:uppercase;letter-spacing:.3px}
.v.b{color:var(--danger)}.v.a{color:var(--accent)}
table{width:100%;border-collapse:collapse;font-size:13px}
th{text-align:left;padding:8px 10px;color:var(--text-dim);font-weight:500;font-size:11px;text-transform:uppercase;letter-spacing:.3px;border-bottom:1px solid var(--border)}
td{padding:9px 10px;border-bottom:1px solid var(--border);vertical-align:middle}
tbody tr:last-child td{border-bottom:none}
tbody tr:hover td{background:var(--surface-2)}
.tag{background:var(--surface-2);border-radius:4px;padding:2px 6px;font-size:10px;font-weight:600;text-transform:uppercase}
button{background:var(--surface-2);border:1px solid var(--border);color:var(--text);border-radius:6px;padding:7px 14px;cursor:pointer;font-size:13px;font-weight:500;font-family:inherit;white-space:nowrap;transition:all .15s}
button:hover{background:#2a3442;border-color:#4a5568}
button:active{transform:scale(.97)}
button:focus{outline:2px solid var(--blue);outline-offset:2px}
button.primary{background:var(--accent-dim);border-color:var(--accent);color:#fff}
button.primary:hover{background:var(--accent)}
button.danger{color:var(--danger);border-color:#5a2222}
button.danger:hover{background:#3b1d1d}
button.ban{color:var(--danger);padding:5px 10px;font-size:12px}
button.ban:hover{background:#3b1d1d;border-color:#5a2222}
button.rmbtn{color:var(--danger);padding:5px 10px;font-size:12px}
button.rmbtn:hover{background:#3b1d1d;border-color:#5a2222}
input,select{background:var(--bg);border:1px solid var(--border);color:var(--text);border-radius:6px;padding:7px 10px;font-size:13px;font-family:inherit;min-width:0}
input:focus,select:focus{outline:none;border-color:var(--blue);box-shadow:0 0 0 3px rgba(88,166,255,.15)}
input[type=file]{padding:5px;font-size:12px;max-width:100%}
input[type=file]::file-selector-button{background:var(--surface-2);border:1px solid var(--border);border-radius:5px;padding:4px 10px;color:var(--text);cursor:pointer;margin-right:8px;font-size:12px;font-family:inherit}
input[type=file]::file-selector-button:hover{background:#2a3442}
.row{display:flex;flex-wrap:wrap;align-items:center;gap:8px;margin-bottom:10px}
.row:last-child{margin-bottom:0}
.row input{flex:1}
.row .sep{color:var(--text-dim)}
.hint{color:var(--text-dim);font-size:12px;margin-top:8px;line-height:1.5}
#credwarn{display:none;background:rgba(248,81,73,.1);border:1px solid rgba(248,81,73,.4);color:#ffb3ae;border-radius:8px;padding:10px 14px;margin-bottom:14px;font-size:13px}
#credwarn code{background:rgba(248,81,73,.15);padding:1px 5px;border-radius:3px}
#blockbar{display:flex;align-items:center;gap:12px;padding:14px 18px;background:var(--surface);border:1px solid var(--border);border-radius:var(--radius);margin-bottom:14px}
#blockdot{font-size:22px;line-height:1}
#blockstate{flex:1;font-size:15px;font-weight:600}
@media (max-width:600px){
  .cards{grid-template-columns:repeat(2,1fr)}
  header{padding:14px 16px}
  .wrap{padding:12px}
  section{padding:14px}
  #blockbar{flex-wrap:wrap}
}
</style></head><body>
<header><h1>🛡️ ESP32 AdBlock <span id=host></span></h1></header><div class=wrap>
<div id=credwarn>
⚠️ <b>Default credentials in use.</b> WEB_PASS/OTA_PASS are still the placeholder values — anyone can read them in the public repo. Set real values below and reflash.
</div>
<div id=blockbar>
<span id=blockdot>🛡️</span><b id=blockstate data-on=1>Blocking active</b>
<select id=pausedur><option value=30>30s</option><option value=300 selected>5 min</option><option value=1800>30 min</option><option value=0>until I re-enable</option></select>
<button id=pausebtn onclick=togglePause()>Pause</button>
</div>
<div class=cards id=sys></div>

<section>
<h2>Clients</h2>
<table id=ct><thead><tr><th>Client</th><th>MAC</th><th>Blocked</th><th>Allowed</th><th></th></tr></thead><tbody></tbody></table>
</section>

<section>
<h2>Custom Blocked Domains</h2>
<div class=row><input id=dom placeholder="ads.example.com"><button class=primary onclick=addDom()>Block domain</button></div>
<table id=cl><thead><tr><th>Domain</th><th></th></tr></thead><tbody></tbody></table>
</section>

<section>
<h2>Blocklist</h2>
<div class=row>
  <input type=file id=blf accept=.bin>
  <button class=primary onclick="document.getElementById('upf').requestSubmit()">Upload blocklist</button>
  <span id=upmsg style=color:var(--text-dim)></span>
</div>
<form id=upf style="display:none"></form>
<div class=hint>Build <code>blocklist.bin</code> with <code>tools/build_blocklist.py</code>, then upload here — no USB.</div>
<div class=row style=margin-top:14px>
  <input id=uurl placeholder="https://host/blocklist.bin">
  <span class=sep>every</span>
  <input id=uiv type=number min=1 value=24 style="flex:0 0 70px">
  <span class=sep>h</span>
  <button onclick=saveUpd()>Save</button>
  <button onclick=fetchNow()>Fetch now</button>
  <span id=ustat style=color:var(--text-dim)>—</span>
</div>
<div class=hint>Device pulls a prebuilt <code>blocklist.bin</code> on a schedule (e.g. a GitHub release asset).</div>
</section>

<section>
<h2>Firmware</h2>
<div class=row>
  <input type=file id=fwb accept=.bin>
  <button class=primary onclick="document.getElementById('fwf').requestSubmit()">Flash firmware</button>
  <span id=fwmsg style=color:var(--text-dim)></span>
</div>
<form id=fwf style="display:none"></form>
<div class=hint>Upload <code>.pio/build/&lt;env&gt;/firmware.bin</code> (<code>c3</code>, <code>esp32dev</code>, ...) — device verifies it and reboots into it.</div>
<div class=row style=margin-top:14px>
  <input id=fwurl placeholder="https://github.com/<owner>/<repo>/releases/latest/download/firmware.bin">
  <button onclick=saveFwUrl()>Save</button>
  <button onclick=fetchFwNow()>Fetch now</button>
  <span id=fwstat style=color:var(--text-dim)>—</span>
</div>
<div class=hint>Device pulls a prebuilt <code>firmware.bin</code> on demand (manual trigger only). This does <b>not</b> run on a schedule.</div>
</section>

<section>
<h2>Upstream DNS</h2>
<div class=row>
  <input id=dnsip placeholder="9.9.9.9" style="flex:0 0 160px">
  <button class=primary onclick=saveDns()>Save</button>
  <button onclick="presetDns('1.1.1.1')">Cloudflare</button>
  <button onclick="presetDns('94.140.14.14')">AdGuard</button>
  <button onclick="dnsMode('router')">Use router's DNS</button>
  <button onclick="dnsMode('reset')">Default (Quad9)</button>
  <span id=dnsmsg style=color:var(--text-dim)></span>
</div>
<div class=hint>Where allowed lookups are forwarded. Keep the default if this box is the <i>backup</i> for a Pi-hole/AdGuard your router hands out — forwarding there fails exactly when the backup is needed.</div>
</section>

<section>
<h2>Static IP</h2>
<div class=row>
  <input id=staticip placeholder="192.168.1.50" style="flex:0 0 150px">
  <span class=sep>/</span>
  <input id=staticmask placeholder="255.255.255.0" style="flex:0 0 150px">
  <span class=sep>/</span>
  <input id=staticgw placeholder="192.168.1.1" style="flex:0 0 150px">
</div>
<div class=row>
  <input id=staticdns placeholder="223.5.5.5" style="flex:0 0 150px">
  <button class=primary onclick=saveStaticIP()>Save Static IP</button>
  <button onclick=clearStaticIP()>Use DHCP</button>
  <span id=staticmsg style=color:var(--text-dim)></span>
</div>
<div class=hint>Leave blank to use DHCP. Requires reboot to take effect.</div>
</section>

<section>
<h2>Admin Password</h2>
<div class=row>
  <input id=newweb type=password placeholder="new WEB_PASS (min 8)" style="flex:0 0 200px">
  <input id=newota type=password placeholder="new OTA_PASS (min 8)" style="flex:0 0 200px">
  <button class=primary onclick=savePass()>Change password</button>
  <span id=passmsg style=color:var(--text-dim)></span>
</div>
<div class=hint>Stored in NVS, overrides <code>secrets.h</code>. Leave a field blank to keep it unchanged. Device reboots after saving.</div>
</section>

<section>
<h2>WiFi</h2>
<div class=row>
  <button class=danger onclick="if(confirm('Forget saved WiFi and reboot into the setup portal?'))forgetWifi()">Forget WiFi</button>
</div>
<div class=hint>Clears saved WiFi credentials and reboots into the captive-portal setup.</div>
</section>

</div><script>
function fmt(n){return n.toLocaleString()}
function esc(s){return String(s).replace(/[&<>"']/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;',"'":'&#39;'}[c]))}
const CSRF_HDRS={'X-Requested-With':'c3-adblock'}
function togglePause(){fetch(blockstate.dataset.on=='1'?'/pause?s='+pausedur.value:'/resume',{headers:CSRF_HDRS}).then(load);}
async function load(){let s=await(await fetch('/stats.json')).json();
host.textContent='@ '+s.ip;
credwarn.style.display=s.defcreds?'block':'none';
let on=s.blocking!==false;blockstate.dataset.on=on?'1':'0';
blockdot.textContent=on?'🛡️':'⏸️';
blockbar.style.borderColor=on?'var(--border)':'var(--warn)';
blockstate.textContent=on?'Blocking active':(s.resumeIn>0?'Paused — resumes in '+s.resumeIn+'s':'Paused');
pausebtn.textContent=on?'Pause':'Resume';pausedur.style.display=on?'':'none';
sys.innerHTML=[['Total blocked',fmt(s.blocked),'b'],['Total allowed',fmt(s.allowed),'a'],['Blocklist',fmt(s.domains)+' domains',''],
['Clients',s.clients.length,''],['WiFi',s.rssi+' dBm',''],['Temp',s.temp+' °C',''],['Free RAM',Math.round(s.heap/1024)+' KB',''],['Uptime',s.uptime,'']]
.map(c=>`<div class=card><div class="v ${c[2]}">${c[1]}</div><div class=l>${c[0]}</div></div>`).join('');
ct.tBodies[0].innerHTML=s.clients.sort((a,b)=>(b.blocked+b.allowed)-(a.blocked+a.allowed)).map(c=>
`<tr><td>${c.ip}${c.banned?' <span class=tag style=color:#f85149>BANNED</span>':''}</td><td>${c.mac}</td>
<td class=b style=color:var(--danger)>${fmt(c.blocked)}</td><td class=a style=color:var(--accent)>${fmt(c.allowed)}</td>
<td><button class=ban data-ip="${c.ip}">${c.banned?'Unban':'Ban'}</button></td></tr>`).join('');
cl.tBodies[0].innerHTML=s.custom.map(d=>`<tr><td>${esc(d)}</td><td style=text-align:right><button class=rmbtn data-d="${esc(d)}">remove</button></td></tr>`).join('')||'<tr><td style=color:#8b949e>none yet</td></tr>';
if(document.activeElement!=uurl)uurl.value=s.upurl||'';
if(document.activeElement!=uiv)uiv.value=s.upiv||24;
if(document.activeElement!=fwurl)fwurl.value=s.fwurl||'';
if(document.activeElement!=dnsip)dnsip.value=s.dns||'';
dnsmsg.textContent=s.dnsSource||'';
if(document.activeElement!=staticip)staticip.value=s.staticIp||'';
if(document.activeElement!=staticmask)staticmask.value=s.staticMask||'';
if(document.activeElement!=staticgw)staticgw.value=s.staticGw||'';
if(document.activeElement!=staticdns)staticdns.value=s.staticDns||'';
ustat.textContent=s.upstat||'—';
fwstat.textContent=s.fwstat||'—';}
function addDom(){let d=dom.value.trim();if(d){fetch('/addblock?d='+encodeURIComponent(d),{headers:CSRF_HDRS}).then(()=>{dom.value='';load()})}}
ct.addEventListener('click',e=>{if(e.target.classList.contains('ban'))fetch('/ban?ip='+e.target.dataset.ip,{headers:CSRF_HDRS}).then(load)});
cl.addEventListener('click',e=>{if(e.target.classList.contains('rmbtn'))fetch('/unblock?d='+encodeURIComponent(e.target.dataset.d),{headers:CSRF_HDRS}).then(load)});
function saveUpd(){fetch('/setupdate?u='+encodeURIComponent(uurl.value.trim())+'&h='+(parseInt(uiv.value)||24),{headers:CSRF_HDRS}).then(load)}
function fetchNow(){ustat.textContent='fetching...';fetch('/fetchnow',{headers:CSRF_HDRS}).then(r=>r.text()).then(t=>{ustat.textContent=t;load()})}
function saveFwUrl(){fetch('/setfwurl?u='+encodeURIComponent(fwurl.value.trim()),{headers:CSRF_HDRS}).then(load)}
function fetchFwNow(){fwstat.textContent='fetching...';fetch('/fetchfw?u='+encodeURIComponent(fwurl.value.trim()),{headers:CSRF_HDRS}).then(r=>r.text()).then(t=>{fwstat.textContent=t;load()})}
function forgetWifi(){fetch('/forgetwifi',{headers:CSRF_HDRS}).then(r=>r.text()).then(t=>alert(t))}
function saveStaticIP(){let ip=staticip.value.trim(),mask=staticmask.value.trim(),gw=staticgw.value.trim(),dns=staticdns.value.trim();if(!ip||!mask||!gw){alert('IP, mask and gateway are required');return;}staticmsg.textContent='saving...';fetch('/setstaticip?ip='+encodeURIComponent(ip)+'&mask='+encodeURIComponent(mask)+'&gw='+encodeURIComponent(gw)+'&dns='+encodeURIComponent(dns),{headers:CSRF_HDRS}).then(r=>{if(!r.ok)return r.text().then(t=>{throw new Error(t)});staticmsg.textContent='saved, rebooting...';}).catch(e=>{staticmsg.textContent='✗ '+e.message;});}
function clearStaticIP(){if(!confirm('Use DHCP instead of static IP?'))return;staticmsg.textContent='clearing...';fetch('/clearstaticip',{headers:CSRF_HDRS}).then(r=>{if(!r.ok)return r.text().then(t=>{throw new Error(t)});staticmsg.textContent='saved, rebooting...';}).catch(e=>{staticmsg.textContent='✗ '+e.message;});}
function savePass(){const w=newweb.value,o=newota.value;if(!w&&!o){alert('enter at least one new password');return;}if(w&&w.length<8){alert('WEB_PASS must be at least 8 characters');return;}if(o&&o.length<8){alert('OTA_PASS must be at least 8 characters');return;}const body=new URLSearchParams();if(w)body.set('web',w);if(o)body.set('ota',o);passmsg.textContent='saving...';fetch('/setpass',{method:'POST',headers:{...CSRF_HDRS,'Content-Type':'application/x-www-form-urlencoded'},body}).then(r=>{if(!r.ok)return r.text().then(t=>{throw new Error(t)});passmsg.textContent='saved, rebooting...';}).catch(e=>{passmsg.textContent='✗ '+e.message;});}
function saveDns(){let v=dnsip.value.trim();if(!v)return;fetch('/setdns?ip='+encodeURIComponent(v),{headers:CSRF_HDRS}).then(async r=>{if(!r.ok)alert('✗ '+await r.text());load()})}
function presetDns(ip){dnsip.value=ip;saveDns()}
function dnsMode(m){fetch('/setdns?'+m+'=1',{headers:CSRF_HDRS}).then(load)}
fwf.onsubmit=async e=>{e.preventDefault();let f=fwb.files[0];if(!f)return;fwmsg.textContent='flashing '+(f.size/1048576).toFixed(2)+' MB...';
let fd=new FormData();fd.append('f',f);
try{let r=await fetch('/update',{method:'POST',headers:CSRF_HDRS,body:fd});fwmsg.textContent=r.ok?'✓ rebooting, reconnect in ~15s':'✗ '+await r.text();}
catch(_){fwmsg.textContent='✓ rebooting, reconnect in ~15s';}};
upf.onsubmit=async e=>{e.preventDefault();let f=blf.files[0];if(!f)return;
upmsg.textContent='uploading '+(f.size/1048576).toFixed(2)+' MB...';
let fd=new FormData();fd.append('f',f);
try{let r=await fetch('/upload',{method:'POST',headers:CSRF_HDRS,body:fd});upmsg.textContent=r.ok?'✓ updated':'✗ '+await r.text();}
catch(_){upmsg.textContent='✗ upload failed';}
blf.value='';setTimeout(load,600);};
load();setInterval(load,3000);
</script></body></html>)HTML";
