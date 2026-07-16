/*
 * =============================================================================
 *  DashboardPage.h  -  The dashboard single-page app, served from flash.
 * -----------------------------------------------------------------------------
 *  Kept in its own header so the markup/JS is separate from the server logic in
 *  WebDashboard.cpp. Fully self-contained (no external CDN) because a client
 *  joined to the robot's access point has no internet access. Communicates with
 *  the firmware over a WebSocket at /ws:
 *    incoming (browser -> robot): "kp=..","kd=..","base=..","corner=..","cmd=.."
 *    outgoing (robot -> browser): a compact JSON telemetry frame at ~20 Hz.
 * =============================================================================
 */
#pragma once

static const char DASHBOARD_HTML[] = R"rawpage(
<!DOCTYPE html><html><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>LineBot</title><style>
*{box-sizing:border-box;margin:0;padding:0}
body{background:#12151c;color:#e6e8ec;font:14px/1.5 system-ui,sans-serif;padding:14px;max-width:820px;margin:auto}
h1{font-size:18px;font-weight:600;margin-bottom:2px}
.sub{color:#8b93a3;font-size:12px;margin-bottom:14px}
.dot{display:inline-block;width:9px;height:9px;border-radius:50%;background:#e2504a;margin-right:6px;vertical-align:middle}
.dot.on{background:#1d9e75}
.card{background:#1a1e27;border:1px solid #262c38;border-radius:12px;padding:14px;margin-bottom:12px}
.grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(90px,1fr));gap:10px}
.stat{background:#12151c;border-radius:8px;padding:8px 10px}
.stat .k{color:#8b93a3;font-size:11px}
.stat .v{font-size:18px;font-weight:600;font-variant-numeric:tabular-nums}
.bars{display:flex;flex-direction:column;gap:6px}
.bar{display:flex;align-items:center;gap:8px}
.bar .lbl{width:24px;color:#8b93a3;font-size:12px}
.bar .track{flex:1;height:16px;background:#12151c;border-radius:4px;overflow:hidden}
.bar .fill{height:100%;width:0;background:#378add;transition:width .05s linear}
canvas{width:100%;height:120px;background:#12151c;border-radius:8px;display:block}
.sl{margin-bottom:12px}
.sl label{display:flex;justify-content:space-between;font-size:13px;margin-bottom:4px}
.sl label b{font-weight:600;color:#5dcaa5;font-variant-numeric:tabular-nums}
input[type=range]{width:100%;accent-color:#378add}
.btns{display:flex;gap:8px}
button{flex:1;padding:11px;border:0;border-radius:8px;font-size:14px;font-weight:600;color:#fff;cursor:pointer}
.run{background:#1d9e75}.stop{background:#e2504a}.cal{background:#ba7517}
.st{font-weight:600}
</style></head><body>
<h1><span class="dot" id="dot"></span>LineBot dashboard</h1>
<div class="sub">state: <span class="st" id="state">--</span> &nbsp;|&nbsp; control loop: <span id="hz">--</span> Hz</div>

<div class="card"><div class="grid">
<div class="stat"><div class="k">position</div><div class="v" id="pos">0</div></div>
<div class="stat"><div class="k">P term</div><div class="v" id="p">0</div></div>
<div class="stat"><div class="k">D term</div><div class="v" id="d">0</div></div>
<div class="stat"><div class="k">correction</div><div class="v" id="corr">0</div></div>
<div class="stat"><div class="k">left</div><div class="v" id="l">0</div></div>
<div class="stat"><div class="k">right</div><div class="v" id="r">0</div></div>
</div></div>

<div class="card"><div class="bars" id="bars"></div></div>

<div class="card"><canvas id="plot" width="800" height="120"></canvas></div>

<div class="card">
<div class="sl"><label>KP <b id="kpv">0.090</b></label><input type="range" id="kp" min="0" max="0.30" step="0.005" value="0.090"></div>
<div class="sl"><label>KD <b id="kdv">0.80</b></label><input type="range" id="kd" min="0" max="3" step="0.05" value="0.80"></div>
<div class="sl"><label>Base speed <b id="basev">110</b></label><input type="range" id="base" min="0" max="200" step="5" value="110"></div>
<div class="sl"><label>Corner slowdown <b id="cornerv">65</b></label><input type="range" id="corner" min="0" max="120" step="5" value="65"></div>
<div class="btns">
<button class="run" onclick="cmd('run')">Run</button>
<button class="stop" onclick="cmd('stop')">Stop</button>
<button class="cal" onclick="cmd('cal')">Calibrate</button>
</div></div>

<script>
const $=id=>document.getElementById(id);
const STATES=['IDLE','CALIBRATE','ARM','RUN'];
let ws, hist=[];
const bars=$('bars');
for(let i=0;i<5;i++){bars.innerHTML+=`<div class="bar"><span class="lbl">S${i+1}</span><div class="track"><div class="fill" id="b${i}"></div></div></div>`;}
const plot=$('plot'), ctx=plot.getContext('2d');

function connect(){
  ws=new WebSocket('ws://'+location.host+'/ws');
  ws.onopen =()=>$('dot').classList.add('on');
  ws.onclose=()=>{$('dot').classList.remove('on');setTimeout(connect,1000);};
  ws.onmessage=e=>{
    const d=JSON.parse(e.data);
    $('pos').textContent=d.pos; $('p').textContent=d.p; $('d').textContent=d.d;
    $('corr').textContent=d.corr; $('l').textContent=d.l; $('r').textContent=d.r;
    $('hz').textContent=d.hz;
    $('state').textContent=STATES[d.st]+(d.lv?'':' (LOST)')+(d.cal?'':' [uncal]');
    for(let i=0;i<5;i++)$('b'+i).style.width=(d.s[i]/10)+'%';
    hist.push(d.pos); if(hist.length>200)hist.shift();
    draw();
  };
}
function draw(){
  const w=plot.width,h=plot.height;
  ctx.clearRect(0,0,w,h);
  ctx.strokeStyle='#2a3140'; ctx.beginPath(); ctx.moveTo(0,h/2); ctx.lineTo(w,h/2); ctx.stroke();
  ctx.strokeStyle='#5dcaa5'; ctx.lineWidth=2; ctx.beginPath();
  for(let i=0;i<hist.length;i++){
    const x=i/200*w, y=h/2 - (hist[i]/2000)*(h/2-6);
    i?ctx.lineTo(x,y):ctx.moveTo(x,y);
  }
  ctx.stroke();
}
function send(m){if(ws&&ws.readyState==1)ws.send(m);}
function cmd(c){send('cmd='+c);}
function bind(id,key,dp){
  const el=$(id),lbl=$(id+'v');
  el.oninput=()=>{const v=el.value;lbl.textContent=(+v).toFixed(dp);send(key+'='+v);};
}
bind('kp','kp',3); bind('kd','kd',2); bind('base','base',0); bind('corner','corner',0);
connect();
</script></body></html>
)rawpage";
