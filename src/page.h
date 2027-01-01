#pragma once
// Dashboard HTML for the ESP32 AdBlocker web UI, kept in its own header so the
// Arduino IDE preprocessor doesn't choke on the inlined markup (issue #6).

const char PAGE[] PROGMEM = R"HTML(<!doctype html><html lang=en><head><meta charset=utf-8>
<meta name=viewport content="width=device-width,initial-scale=1">
<meta name=color-scheme content="dark">
<title>ESP32 AdBlock</title><style>
:root{
  --bg:#0b0f16;
  --card:#121a24;
  --card-2:#17202c;
  --line:#243040;
  --line-2:#324459;
  --fg:#e8eef7;
  --dim:#8a97a8;
  --dim-2:#5f6c7d;
  --green:#3fb950;
  --red:#f85149;
  --amber:#e3b341;
  --blue:#58a6ff;
  --r:14px;
  --r-sm:9px;
}
*{box-sizing:border-box}
body{
  margin:0;
  background:radial-gradient(1100px 520px at 50% -14%,#182231 0%,transparent 68%),var(--bg);
  color:var(--fg);
  font:14px/1.55 ui-sans-serif,system-ui,-apple-system,"Segoe UI",Roboto,sans-serif;
  -webkit-font-smoothing:antialiased;
}
.mono{font-family:ui-monospace,SFMono-Regular,Menlo,Consolas,monospace}

/* ---------- header ---------- */
header{
  position:sticky;top:0;z-index:20;
  display:flex;flex-wrap:wrap;gap:12px;align-items:center;justify-content:space-between;
  padding:13px 20px;
  background:rgba(11,15,22,.82);
  backdrop-filter:blur(12px);
  border-bottom:1px solid var(--line);
}
.brand{display:flex;align-items:center;gap:11px;min-width:0}
.logo{
  width:34px;height:34px;flex:0 0 34px;display:grid;place-items:center;font-size:17px;
  border-radius:10px;background:linear-gradient(180deg,#1d2937,#121a24);border:1px solid var(--line-2);
}
.brand .t{font-size:15px;font-weight:700;letter-spacing:.2px}
.brand .s{font-size:12px;color:var(--dim);white-space:nowrap;overflow:hidden;text-overflow:ellipsis}
#ver:empty{display:none}
#ver::before{content:"·";margin:0 6px;color:var(--dim-2)}
#ver{color:var(--blue);font-variant-numeric:tabular-nums}
.fwmeta{
  display:flex;flex-wrap:wrap;gap:5px 14px;align-items:center;
  margin:0 0 14px;padding:9px 12px;border:1px solid var(--line);border-radius:var(--r-sm);
  background:rgba(255,255,255,.025);font-size:12px;color:var(--dim);
}
.fwstats{display:grid;grid-template-columns:repeat(5,minmax(0,1fr));gap:8px;margin:10px 0 14px}
.fwstats>div{background:var(--panel2);border:1px solid var(--line);border-radius:10px;padding:8px 10px;min-width:0}
.fwstats span{display:block;color:var(--muted);font-size:11px;margin-bottom:3px}
.fwstats b{display:block;font-size:13px;white-space:nowrap;overflow:hidden;text-overflow:ellipsis}
@media(max-width:760px){.fwstats{grid-template-columns:repeat(2,minmax(0,1fr))}}
.fwmeta b{color:var(--fg);font-weight:650}
.fwmeta .mono{color:var(--blue);font-size:12px}
.fwmeta .sep{color:var(--dim-2)}
.status{
  display:flex;align-items:center;gap:10px;
  padding:6px 8px 6px 12px;border-radius:999px;
  background:var(--card);border:1px solid var(--line);
}
.dot{width:9px;height:9px;border-radius:50%;background:var(--green);box-shadow:0 0 0 3px rgba(63,185,80,.16)}
.dot.off{background:var(--amber);box-shadow:0 0 0 3px rgba(227,179,65,.16)}
.status b{font-size:13px;font-weight:650;white-space:nowrap}
.status select{width:auto;height:30px;padding:0 8px;font-size:12px;border-radius:8px}

/* ---------- layout ---------- */
.wrap{max-width:1040px;margin:0 auto;padding:18px 20px 44px}
.grid{display:grid;grid-template-columns:repeat(2,minmax(0,1fr));gap:14px;align-items:start}

/* ---------- kpi cards ---------- */
.cards{display:grid;grid-template-columns:repeat(auto-fit,minmax(112px,1fr));gap:10px;margin-bottom:16px}
.kpi{
  position:relative;overflow:hidden;
  padding:12px 14px;border-radius:var(--r-sm);border:1px solid var(--line);
  background:linear-gradient(180deg,var(--card-2),var(--card));
}
.kpi::before{content:"";position:absolute;top:0;bottom:0;left:0;width:3px;background:var(--dim-2);opacity:.55}
.kpi.b::before{background:var(--red)}
.kpi.a::before{background:var(--green)}
.kpi .v{font-size:19px;font-weight:700;letter-spacing:-.2px;font-variant-numeric:tabular-nums}
.kpi .l{font-size:11px;color:var(--dim);text-transform:uppercase;letter-spacing:.6px;margin-top:3px}

/* ---------- sections ---------- */
.sec{
  background:linear-gradient(180deg,rgba(23,32,44,.86),var(--card));
  border:1px solid var(--line);border-radius:var(--r);
  padding:16px 18px 18px;
}
.sec h2{display:flex;align-items:center;gap:9px;margin:0 0 5px;font-size:14.5px;font-weight:650;letter-spacing:.2px}
.sec h2::before{content:"";width:3px;height:14px;border-radius:2px;background:var(--green);opacity:.85}
.sec p.desc{margin:0 0 15px;font-size:12px;color:var(--dim);line-height:1.5}

/* ---------- form controls ---------- */
.field{display:flex;flex-direction:column;gap:6px;flex:1 1 170px;min-width:0}
.field label{font-size:10.5px;color:var(--dim);text-transform:uppercase;letter-spacing:.6px}
input,select{
  width:100%;height:35px;min-width:0;
  padding:0 11px;border:1px solid var(--line-2);border-radius:var(--r-sm);
  background:#0a0e14;color:var(--fg);font:inherit;font-size:13px;
  transition:border-color .15s,box-shadow .15s;
}
input:focus,select:focus{outline:none;border-color:var(--blue);box-shadow:0 0 0 3px rgba(88,166,255,.18)}
input::placeholder{color:var(--dim-2)}
input[type=file]{
  height:35px;padding:4px 6px;font-size:12px;color:var(--dim);cursor:pointer;
  border-style:dashed;border-color:#2c3a4c;background:rgba(255,255,255,.015);
}
input[type=file]:hover{border-color:#3d5169;background:rgba(88,166,255,.05)}
input[type=file]::file-selector-button{
  height:25px;margin-right:9px;padding:0 11px;border-radius:6px;
  border:1px solid var(--line-2);background:#1b2534;color:var(--fg);
  font:inherit;font-size:12px;cursor:pointer;transition:.15s;
}
input[type=file]::file-selector-button:hover{background:#243141;border-color:#43596f}

.form-row{display:flex;flex-wrap:wrap;gap:8px;align-items:flex-end;margin-bottom:12px}
.form-row:last-of-type{margin-bottom:0}
.actions{display:flex;flex-wrap:wrap;gap:8px;align-items:center;margin-top:10px}
.unit{display:flex;align-items:center;gap:6px;font-size:12px;color:var(--dim)}
.unit input{width:62px;padding:0 8px;text-align:center}
.sep{color:var(--dim-2);padding-bottom:9px}

.btn{
  height:35px;padding:0 15px;border-radius:var(--r-sm);
  border:1px solid var(--line-2);background:var(--card-2);color:var(--fg);
  font:inherit;font-size:13px;font-weight:550;cursor:pointer;white-space:nowrap;
  display:inline-flex;align-items:center;gap:6px;transition:.15s;
}
.btn:hover{background:#243141;border-color:#43596f}
.btn:active{transform:translateY(1px)}
.btn:focus-visible{outline:2px solid var(--blue);outline-offset:2px}
.btn.primary{background:linear-gradient(180deg,#2ea043,#1f7a34);border-color:#2f9e44;color:#fff}
.btn.primary:hover{background:linear-gradient(180deg,#3fb950,#238636)}
.btn.danger{color:#ff9490;border-color:#5c2a2a;background:#241618}
.btn.danger:hover{background:#331b1e;border-color:#7a3535}
.btn.sm{height:28px;padding:0 11px;font-size:12px;border-radius:7px}

.stat{font-size:12px;color:var(--dim);margin-left:auto;max-width:100%;white-space:nowrap;overflow:hidden;text-overflow:ellipsis}
.stat.busy{color:var(--blue)}
.stat.ok{color:var(--green)}
.stat.err{color:var(--red)}

/* ---------- tables ---------- */
.table-wrap{overflow-x:auto;margin:2px -4px 0;padding:0 4px}
.dns-grid{display:grid;grid-template-columns:minmax(150px,1.2fr) repeat(4,minmax(72px,.55fr));gap:0;overflow-x:auto;border:1px solid var(--line);border-radius:10px}
.dns-grid .cell{padding:9px 10px;border-bottom:1px solid var(--line);font-size:12px;white-space:nowrap}
.dns-grid .head{background:rgba(255,255,255,.025);color:var(--dim);font-size:10.5px;text-transform:uppercase;letter-spacing:.5px}
.dns-grid .num{text-align:right;font-variant-numeric:tabular-nums}
.dns-grid .ok{color:var(--green)}
.dns-grid .bad{color:var(--red)}
.dns-grid .ip{font-family:ui-monospace,SFMono-Regular,Menlo,Consolas,monospace}
.dns-grid .last{border-bottom:0}
#dnsips{min-height:74px;resize:vertical;line-height:1.5}
table{width:100%;border-collapse:collapse;font-size:13px}
td.ip{white-space:nowrap}
thead th{
  text-align:left;padding:7px 10px;font-size:10.5px;font-weight:600;letter-spacing:.6px;
  text-transform:uppercase;color:var(--dim);border-bottom:1px solid var(--line);white-space:nowrap;
}
tbody td{padding:8px 10px;border-bottom:1px solid rgba(36,48,64,.7);vertical-align:middle}
tbody tr:last-child td{border-bottom:0}
tbody tr:hover td{background:rgba(35,49,65,.32)}
td.num{text-align:right;font-variant-numeric:tabular-nums;font-weight:600}
td.domain{font-family:ui-monospace,SFMono-Regular,Menlo,Consolas,monospace;font-size:12.5px;color:#c9d6e6;word-break:break-all}
td.act{text-align:right;width:1%;white-space:nowrap}
.tag{
  display:inline-block;margin-left:6px;padding:1px 6px;border-radius:5px;
  background:rgba(248,81,73,.14);color:#ff9490;
  font-size:10px;font-weight:700;letter-spacing:.4px;text-transform:uppercase;
}
.empty{color:var(--dim-2);font-size:12.5px;font-style:italic;padding:10px}

/* ---------- misc ---------- */
.alert{
  display:none;align-items:flex-start;gap:10px;
  margin-bottom:14px;padding:12px 14px;border-radius:var(--r);
  background:rgba(248,81,73,.09);border:1px solid rgba(248,81,73,.35);
  color:#ffc9c6;font-size:12.5px;line-height:1.5;
}
.alert b{color:#fff}
footer{margin:22px 2px 0;font-size:11.5px;color:var(--dim-2);text-align:center}

@media (max-width:860px){
  .grid{grid-template-columns:1fr}
  .cards{grid-template-columns:repeat(2,minmax(0,1fr))}
  header{padding:11px 14px}
  .wrap{padding:14px}
  .sec{padding:14px}
}
</style></head><body>

<header>
  <div class="brand">
    <div class="logo">🛡️</div>
    <div><div class="t">ESP32 AdBlock</div><div class="s"><span id=host>connecting…</span><span id=ver></span></div></div>
  </div>
  <div class="status" id=blockbar>
    <span class="dot" id=blockdot></span>
    <b id=blockstate data-on=1>Blocking</b>
    <select id=pausedur>
      <option value=30>30 s</option>
      <option value=300 selected>5 min</option>
      <option value=1800>30 min</option>
      <option value=0>until enabled</option>
    </select>
    <button class="btn sm" id=pausebtn onclick=togglePause()>Pause</button>
  </div>
</header>

<div class=wrap>

<div class=alert id=credwarn>
  <span>⚠️</span>
  <span><b>Default credentials in use.</b> WEB_PASS / OTA_PASS are still the placeholder values from the public repo. Change them below.</span>
</div>

<div class=cards id=sys></div>

<div class=grid>

  <section class=sec>
    <h2>Clients</h2>
    <p class=desc>Traffic per device since boot.</p>
    <div class=table-wrap>
      <table id=ct>
        <thead><tr><th>Client</th><th style="text-align:right">Blocked</th><th style="text-align:right">Allowed</th><th></th></tr></thead>
        <tbody></tbody>
      </table>
    </div>
  </section>

  <section class=sec>
    <h2>Firmware</h2>
    <p class=desc>Upload a local build, or pull one from a URL.</p>
    <div class=fwmeta id=fwinfo>Loading version…</div>
    <div class=fwstats id=fwstats>
      <div><span>Version</span><b id=fwverinfo>—</b></div>
      <div><span>Chip</span><b id=fwchip>—</b></div>
      <div><span>OTA slot</span><b id=fwslot>—</b></div>
      <div><span>app0</span><b id=fwapp0>—</b></div>
      <div><span>Clients</span><b id=fwclients>—</b></div>
    </div>
    <div class=form-row>
      <div class=field><label>Local image</label><input type=file id=fwb accept=.bin></div>
      <button class="btn primary" onclick="document.getElementById('fwf').requestSubmit()">Flash</button>
    </div>
    <form id=fwf style="display:none"></form>
    <div class=form-row>
      <div class=field><label>Remote URL</label><input id=fwurl placeholder="https://ghproxy.net/https://github.com/.../download/{ver}/firmware-esp32dev.bin"></div>
      <div class=field style="flex:0 0 150px"><label>Version</label><input id=fwver placeholder="v1.2.3"></div>
    </div>
    <div class=actions>
      <button class=btn onclick=saveFwUrl()>Save URL</button>
      <button class=btn onclick=fetchFwNow()>Fetch now</button>
      <span class=stat id=fwstat></span>
    </div>
  </section>

  <section class=sec>
    <h2>Blocked Domains</h2>
    <p class=desc>Always blocked, on top of the blocklist.</p>
    <div class=form-row>
      <div class=field><label>Domain</label><input id=dom placeholder="ads.example.com"></div>
      <button class="btn primary" onclick=addDom()>Block</button>
    </div>
    <div class=table-wrap>
      <table id=cl>
        <thead><tr><th>Domain</th><th></th></tr></thead>
        <tbody></tbody>
      </table>
    </div>
  </section>

  <section class=sec>
    <h2>Blocklist</h2>
    <p class=desc>Upload a new list, or let the device pull one on a schedule.</p>
    <div class=form-row>
      <div class=field><label>Local list (.bin)</label><input type=file id=blf accept=.bin></div>
      <button class="btn primary" onclick="document.getElementById('upf').requestSubmit()">Upload</button>
    </div>
    <form id=upf style="display:none"></form>
    <div class=form-row style=margin-top:12px>
      <div class=field><label>Remote URL</label><input id=uurl placeholder="https://example.com/blocklist.bin"></div>
    </div>
    <div class=actions>
      <div class=unit style=margin-right:4px>
        <input id=uiv type=number min=1 value=24><span>h interval</span>
      </div>
      <button class=btn onclick=saveUpd()>Save</button>
      <button class=btn onclick=fetchNow()>Fetch now</button>
      <span class=stat id=ustat></span>
    </div>
  </section>

  <section class=sec>
    <h2>Upstream DNS</h2>
    <p class=desc>并行查询，返回最快的有效响应；统计每个服务器的请求、成功和实际采用次数。</p>
    <div class=form-row>
      <div class=field style="flex:1 1 300px"><label>DNS servers（每行一个，最多 4 个）</label><textarea id=dnsips rows=3 placeholder="223.5.5.5&#10;119.29.29.29"></textarea></div>
      <div class=actions style="margin:0">
        <button class="btn primary" onclick=saveDns()>Save</button>
        <button class=btn onclick="dnsMode('router')">Router</button>
        <button class=btn onclick="dnsMode('reset')">Default</button>
      </div>
    </div>
    <div class=table-wrap>
      <div class=dns-grid id=dnstable>
        <div class="cell head">Server</div><div class="cell head num">Latency</div><div class="cell head num">Requests</div><div class="cell head num">Success</div><div class="cell head num">Used</div>
      </div>
    </div>
    <div class=actions><span class=stat id=dnsmsg></span></div>
  </section>

  <section class=sec>
    <h2>Static IP</h2>
    <p class=desc>Leave blank to keep DHCP. Rebooting applies it.</p>
    <div class=form-row>
      <div class=field><label>Address</label><input id=staticip placeholder="192.168.1.50"></div>
      <div class=field><label>Mask</label><input id=staticmask placeholder="255.255.255.0"></div>
      <div class=field><label>Gateway</label><input id=staticgw placeholder="192.168.1.1"></div>
    </div>
    <div class=form-row>
      <div class=field style="flex:0 1 160px"><label>DNS</label><input id=staticdns placeholder="223.5.5.5"></div>
      <div class=actions style="margin-top:0">
        <button class="btn primary" onclick=saveStaticIP()>Save</button>
        <button class=btn onclick=clearStaticIP()>DHCP</button>
      </div>
      <span class=stat id=staticmsg></span>
    </div>
  </section>

  <section class=sec>
    <h2>Admin Password</h2>
    <p class=desc>Stored in NVS. Blank fields stay unchanged.</p>
    <div class=form-row>
      <div class=field><label>Web password</label><input id=newweb type=password placeholder="min 8 chars" autocomplete=new-password></div>
      <div class=field><label>OTA password</label><input id=newota type=password placeholder="min 8 chars" autocomplete=new-password></div>
    </div>
    <div class=actions>
      <button class="btn primary" onclick=savePass()>Change</button>
      <span class=stat id=passmsg></span>
    </div>
  </section>

  <section class=sec>
    <h2>WiFi</h2>
    <p class=desc>Clears saved credentials and reboots into the setup portal.</p>
    <div class=actions>
      <button class="btn danger" onclick="if(confirm('Forget saved WiFi and reboot into the setup portal?'))forgetWifi()">Forget WiFi</button>
    </div>
  </section>

</div>

<footer>ESP32 AdBlock · refreshes every 3 s</footer>
</div>

<script>
const q=id=>document.getElementById(id);
const HDRS={'X-Requested-With':'c3-adblock'};
const fmt=n=>(n||0).toLocaleString();
const esc=s=>String(s).replace(/[&<>"']/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;',"'":'&#39;'}[c]));

function stat(el,text,cls){el.textContent=text;el.className='stat '+(cls||'');}

async function req(url,opt){
  const r=await fetch(url,Object.assign({headers:HDRS},opt||{}));
  const t=await r.text();
  if(!r.ok) throw new Error(t||('HTTP '+r.status));
  return t;
}

/* ---------- status ---------- */
function togglePause(){
  const on=q('blockstate').dataset.on==='1';
  req(on?'/pause?s='+q('pausedur').value:'/resume').then(load).catch(()=>{});
}

async function load(){
  let s;
  try{ s=await (await fetch('/stats.json')).json(); }catch(e){ return; }

  q('host').textContent='@ '+s.ip;
  q('ver').textContent=[s.ver,s.chip,s.slot].filter(Boolean).join(' · ');
  const fwInfo = s.ver
    ? `Current <b class=mono>${esc(s.ver)}</b><span class=sep>|</span>${esc(s.chip||'')}${s.slot?' · '+esc(s.slot):''}${s.build?'<span class=sep>|</span>built '+esc(s.build):''}`
    : 'Version info unavailable (older firmware)';
  q('fwinfo').innerHTML=fwInfo;
  q('fwverinfo').textContent=s.ver||'—';
  q('fwchip').textContent=s.chip||'—';
  q('fwslot').textContent=s.slot||'—';
  q('fwapp0').textContent=s.app0||'—';
  q('fwclients').textContent=String((s.clients||[]).length);
  q('credwarn').style.display=s.defcreds?'flex':'none';

  const on=s.blocking!==false;
  const bs=q('blockstate');
  bs.dataset.on=on?'1':'0';
  q('blockdot').className=on?'dot':'dot off';
  bs.textContent=on?'Blocking':(s.resumeIn>0?'Paused · '+s.resumeIn+'s':'Paused');
  q('pausebtn').textContent=on?'Pause':'Resume';
  q('pausedur').style.display=on?'':'none';

  const kpis=[
    ['Blocked',fmt(s.blocked),'b'],
    ['Allowed',fmt(s.allowed),'a'],
    ['Domains',fmt(s.domains)],
    ['Clients',String(s.clients.length)],
    ['Signal',s.rssi+' dBm'],
    ['Temp',s.temp+' °C'],
    ['Free RAM',Math.round(s.heap/1024)+' KB'],
    ['Uptime',s.uptime]
  ];
  q('sys').innerHTML=kpis.map(([l,v,c])=>`<div class="kpi ${c||''}"><div class="v">${v}</div><div class="l">${l}</div></div>`).join('');

  q('ct').tBodies[0].innerHTML=s.clients
    .slice().sort((a,b)=>(b.blocked+b.allowed)-(a.blocked+a.allowed))
    .map(c=>`<tr>
      <td class="mono ip">${esc(c.ip)}${c.banned?'<span class=tag>ban</span>':''}</td>
      <td class=num style="color:var(--red)">${fmt(c.blocked)}</td>
      <td class=num style="color:var(--green)">${fmt(c.allowed)}</td>
      <td class=act><button class="btn sm ${c.banned?'':'danger'}" data-ip="${esc(c.ip)}">${c.banned?'Unban':'Ban'}</button></td>
    </tr>`).join('') || '<tr><td colspan=4 class=empty>No clients yet</td></tr>';

  q('cl').tBodies[0].innerHTML=s.custom
    .map(d=>`<tr><td class=domain>${esc(d)}</td><td class=act><button class="btn sm danger" data-d="${esc(d)}">Remove</button></td></tr>`)
    .join('') || '<tr><td colspan=2 class=empty>No custom rules</td></tr>';

  if(document.activeElement!==q('uurl'))  q('uurl').value=s.upurl||'';
  if(document.activeElement!==q('uiv'))   q('uiv').value=s.upiv||24;
  const fwDirty = q('fwurl').dataset.dirty==='1' || q('fwver').dataset.dirty==='1';
  if(!fwDirty){
    q('fwurl').value=s.fwurl||'';
    q('fwver').value=s.fwver||'';
    updateFwPreview();
  }
  if(document.activeElement!==q('dnsips')) q('dnsips').value=s.dnsText||s.dns||'';
  if(s.dnsSource) stat(q('dnsmsg'),'via '+s.dnsSource);
  const rows=(s.dnsList||[]).map((d,i)=>`<div class="cell ip">${esc(d.ip)}</div><div class="cell num ${d.ok?'ok':'bad'}">${d.ok?d.ms+' ms':'—'}</div><div class="cell num">${fmt(d.req)}</div><div class="cell num">${fmt(d.ans)} · ${d.rate}%</div><div class="cell num">${fmt(d.used)}</div>`).join('');
  q('dnstable').innerHTML='<div class="cell head">Server</div><div class="cell head num">Latency</div><div class="cell head num">Requests</div><div class="cell head num">Success</div><div class="cell head num">Used</div>'+(rows||'<div class="cell empty" style="grid-column:1/-1">No DNS server</div>');
  if(document.activeElement!==q('staticip'))   q('staticip').value=s.staticIp||'';
  if(document.activeElement!==q('staticmask')) q('staticmask').value=s.staticMask||'';
  if(document.activeElement!==q('staticgw'))   q('staticgw').value=s.staticGw||'';
  if(document.activeElement!==q('staticdns'))  q('staticdns').value=s.staticDns||'';

  if(!q('ustat').textContent) stat(q('ustat'),s.upstat||'');
  if(!q('fwstat').textContent) stat(q('fwstat'),s.fwstat||'');
}

/* ---------- domains ---------- */
function addDom(){
  const d=q('dom').value.trim();
  if(!d) return;
  req('/addblock?d='+encodeURIComponent(d))
    .then(()=>{q('dom').value='';load();})
    .catch(e=>alert('✗ '+e.message));
}

q('ct').addEventListener('click',e=>{
  const b=e.target.closest('button[data-ip]');
  if(!b) return;
  req('/ban?ip='+encodeURIComponent(b.dataset.ip)).then(load).catch(e=>alert('✗ '+e.message));
});

q('cl').addEventListener('click',e=>{
  const b=e.target.closest('button[data-d]');
  if(!b) return;
  req('/unblock?d='+encodeURIComponent(b.dataset.d)).then(load).catch(e=>alert('✗ '+e.message));
});

/* ---------- blocklist ---------- */
function saveUpd(){
  const h=parseInt(q('uiv').value)||24;
  stat(q('ustat'),'saving…','busy');
  req('/setupdate?u='+encodeURIComponent(q('uurl').value.trim())+'&h='+h)
    .then(()=>{stat(q('ustat'),'saved','ok');load();})
    .catch(e=>stat(q('ustat'),'✗ '+e.message,'err'));
}

function fetchNow(){
  stat(q('ustat'),'fetching…','busy');
  req('/fetchnow')
    .then(t=>{stat(q('ustat'),t||'done','ok');load();})
    .catch(e=>stat(q('ustat'),'✗ '+e.message,'err'));
}

/* ---------- firmware ---------- */
function fwResolvedUrl(){
  let url=q('fwurl').value.trim();
  const ver=q('fwver').value.trim();
  if(!ver) return url;
  if(url.includes('{ver}')) {
    return url.replaceAll('{ver}',encodeURIComponent(ver));
  }
  // 兼容旧链接：自动替换最后一个 release 版本目录，例如 /download/v1.2.5/
  return url.replace(/\/download\/[^/]+\//, '/download/'+encodeURIComponent(ver)+'/');
}

function fwDisplayUrl(){
  const url=q('fwurl').value.trim();
  const ver=q('fwver').value.trim();
  if(!ver) return url;
  if(url.includes('{ver}')) return url.replaceAll('{ver}',ver);
  return url.replace(/\/download\/[^/]+\//, '/download/'+ver+'/');
}

function updateFwPreview(){
  const input=q('fwurl');
  if(document.activeElement!==input) {
    input.value=fwDisplayUrl();
  }
}

function saveFwUrl(){
  stat(q('fwstat'),'saving…','busy');
  const u=encodeURIComponent(q('fwurl').value.trim());
  const v=encodeURIComponent(q('fwver').value.trim());
  req('/setfwurl?u='+u+'&v='+v)
    .then(()=>{
      q('fwurl').dataset.dirty='0';
      q('fwver').dataset.dirty='0';
      stat(q('fwstat'),'saved','ok');
      load();
    })
    .catch(e=>stat(q('fwstat'),'✗ '+e.message,'err'));
}

function fetchFwNow(){
  const url=fwResolvedUrl();
  if(!url){ stat(q('fwstat'),'set URL first','err'); return; }
  q('fwurl').value=fwDisplayUrl();
  q('fwurl').dataset.dirty='0';
  q('fwver').dataset.dirty='0';
  stat(q('fwstat'),'fetching…','busy');
  const v=encodeURIComponent(q('fwver').value.trim());
  req('/fetchfw?u='+encodeURIComponent(url)+'&v='+v)
    .then(t=>{stat(q('fwstat'),t||'flashing…','ok');load();})
    .catch(e=>stat(q('fwstat'),'✗ '+e.message,'err'));
}

q('fwver').addEventListener('input',()=>{
  q('fwver').dataset.dirty='1';
  updateFwPreview();
});
q('fwurl').addEventListener('input',()=>{
  q('fwurl').dataset.dirty='1';
  updateFwPreview();
});

q('fwf').onsubmit=async e=>{
  e.preventDefault();
  const f=q('fwb').files[0];
  if(!f) return;
  stat(q('fwstat'),'flashing '+(f.size/1048576).toFixed(2)+' MB…','busy');
  const fd=new FormData(); fd.append('f',f);
  try{
    await fetch('/update',{method:'POST',headers:HDRS,body:fd});
    stat(q('fwstat'),'✓ rebooting, reconnect in ~15s','ok');
  }catch(_){
    stat(q('fwstat'),'✓ rebooting, reconnect in ~15s','ok');
  }
};

/* ---------- blocklist upload ---------- */
q('upf').onsubmit=async e=>{
  e.preventDefault();
  const f=q('blf').files[0];
  if(!f) return;
  stat(q('ustat'),'uploading '+(f.size/1048576).toFixed(2)+' MB…','busy');
  const fd=new FormData(); fd.append('f',f);
  try{
    await req('/upload',{method:'POST',body:fd});
    stat(q('ustat'),'✓ updated','ok');
  }catch(err){
    stat(q('ustat'),'✗ '+err.message,'err');
  }
  q('blf').value='';
  setTimeout(load,600);
};

/* ---------- network ---------- */
function saveDns(){
  const v=q('dnsips').value.trim();
  if(!v) return;
  stat(q('dnsmsg'),'saving…','busy');
  req('/setdns?ips='+encodeURIComponent(v))
    .then(()=>{stat(q('dnsmsg'),'saved','ok');load();})
    .catch(e=>stat(q('dnsmsg'),'✗ '+e.message,'err'));
}

function dnsMode(m){ req('/setdns?'+m+'=1').then(load).catch(e=>alert('✗ '+e.message)); }

function saveStaticIP(){
  const ip=q('staticip').value.trim(),mask=q('staticmask').value.trim(),gw=q('staticgw').value.trim(),dns=q('staticdns').value.trim();
  if(!ip||!mask||!gw){ alert('IP, mask and gateway are required'); return; }
  stat(q('staticmsg'),'saving…','busy');
  req('/setstaticip?ip='+encodeURIComponent(ip)+'&mask='+encodeURIComponent(mask)+'&gw='+encodeURIComponent(gw)+'&dns='+encodeURIComponent(dns))
    .then(()=>stat(q('staticmsg'),'saved, rebooting…','ok'))
    .catch(e=>stat(q('staticmsg'),'✗ '+e.message,'err'));
}

function clearStaticIP(){
  if(!confirm('Switch to DHCP?')) return;
  stat(q('staticmsg'),'clearing…','busy');
  req('/clearstaticip')
    .then(()=>stat(q('staticmsg'),'saved, rebooting…','ok'))
    .catch(e=>stat(q('staticmsg'),'✗ '+e.message,'err'));
}

/* ---------- security ---------- */
function savePass(){
  const w=q('newweb').value,o=q('newota').value;
  if(!w&&!o) return alert('Enter at least one new password');
  if(w&&w.length<8) return alert('Web password must be at least 8 characters');
  if(o&&o.length<8) return alert('OTA password must be at least 8 characters');
  const body=new URLSearchParams();
  if(w) body.set('web',w);
  if(o) body.set('ota',o);
  stat(q('passmsg'),'saving…','busy');
  req('/setpass',{method:'POST',headers:{...HDRS,'Content-Type':'application/x-www-form-urlencoded'},body})
    .then(()=>stat(q('passmsg'),'saved, rebooting…','ok'))
    .catch(e=>stat(q('passmsg'),'✗ '+e.message,'err'));
}

function forgetWifi(){
  req('/forgetwifi').then(t=>alert(t)).catch(e=>alert('✗ '+e.message));
}

load();
setInterval(load,3000);
</script></body></html>)HTML";
