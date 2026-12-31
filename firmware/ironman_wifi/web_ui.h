#pragma once
#include <pgmspace.h>

// 钢铁侠 10 路 SG90S 手机端贾维斯 HUD 控制台（单文件零外部依赖）
const char INDEX_HTML[] PROGMEM = R"rawliteral(
<!doctype html>
<html lang="zh-CN">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1,maximum-scale=1,user-scalable=no">
<title>MARK-85 贾维斯控制台</title>
<style>
:root{
  --bg:#0a0d14;--card:#121826;--line:#22304a;--red:#c81d25;--gold:#e6b84c;
  --cyan:#38e8ff;--text:#e6edf7;--muted:#8899b5;--ok:#22c55e;--warn:#f59e0b;
}
*{box-sizing:border-box;-webkit-tap-highlight-color:transparent;user-select:none}
body{margin:0;background:radial-gradient(circle at top,#162238 0%,#0a0d14 60%);color:var(--text);font:14px/1.45 -apple-system,BlinkMacSystemFont,"Segoe UI",Roboto,sans-serif;padding:12px 12px 32px}
.wrap{max-width:520px;margin:0 auto}
.header{display:flex;align-items:center;justify-content:space-between;padding:12px 14px;border:1px solid var(--line);border-radius:14px;background:linear-gradient(135deg,rgba(200,29,37,.22),rgba(18,24,38,.95));margin-bottom:12px;box-shadow:0 0 24px rgba(56,232,255,.08)}
.title{font-size:17px;font-weight:700;letter-spacing:.5px;color:var(--gold)}
.sub{font-size:11px;color:var(--cyan);opacity:.9}
.badge{font-size:12px;padding:4px 9px;border-radius:999px;background:rgba(56,232,255,.12);border:1px solid rgba(56,232,255,.35);color:var(--cyan);font-weight:600}
.tabs{display:grid;grid-template-columns:1fr 1fr 1fr;gap:8px;margin-bottom:12px}
.tab{padding:9px 6px;border-radius:10px;border:1px solid var(--line);background:var(--card);color:var(--muted);font-weight:600;text-align:center;cursor:pointer}
.tab.active{background:linear-gradient(135deg,var(--red),#8e141a);color:#fff;border-color:var(--gold)}
.card{background:var(--card);border:1px solid var(--line);border-radius:14px;padding:12px;margin-bottom:12px}
.card h3{margin:0 0 10px;font-size:14px;color:var(--gold);display:flex;justify-content:space-between;align-items:center}
.pad{display:grid;grid-template-columns:repeat(3,1fr);gap:8px;max-width:280px;margin:0 auto 10px}
.btn{border:1px solid var(--line);background:#1a2336;color:var(--text);border-radius:11px;padding:12px 8px;font-size:14px;font-weight:600;cursor:pointer;text-align:center;transition:transform .08s,background .15s}
.btn:active,.btn.on{transform:scale(.96);background:rgba(56,232,255,.22);border-color:var(--cyan);color:var(--cyan)}
.btn.red{background:rgba(200,29,37,.22);border-color:rgba(200,29,37,.6);color:#ffd6d8}
.btn.gold{background:rgba(230,184,76,.16);border-color:rgba(230,184,76,.55);color:var(--gold)}
.grid2{display:grid;grid-template-columns:1fr 1fr;gap:8px}
.row{display:flex;align-items:center;gap:8px;margin:8px 0}
.row label{min-width:74px;font-size:12px;color:var(--muted)}
.row input[type=range]{flex:1;accent-color:var(--cyan)}
.val{min-width:44px;text-align:right;font-variant-numeric:tabular-nums;font-size:12px;color:var(--cyan)}
.hidden{display:none}
.cal-item{border-top:1px solid var(--line);padding:9px 0}
.cal-item:first-of-type{border-top:none}
.cal-head{display:flex;justify-content:space-between;align-items:center;gap:6px;margin-bottom:6px;font-size:13px}
select{background:#0f1624;color:var(--text);border:1px solid var(--line);border-radius:7px;padding:4px 6px;font-size:12px}
.mini{padding:5px 9px;font-size:12px;border-radius:8px}
.toast{position:fixed;left:50%;bottom:16px;transform:translateX(-50%);background:#0f172a;border:1px solid var(--cyan);color:var(--cyan);padding:8px 14px;border-radius:999px;font-size:12px;opacity:0;pointer-events:none;transition:opacity .2s}
.toast.show{opacity:1}
</style>
</head>
<body>
<div class="wrap">
  <div class="header">
    <div>
      <div class="title">IRON MAN · MARK 85</div>
      <div class="sub" id="apInfo">J.A.R.V.I.S. 10-DOF 核心在线</div>
    </div>
    <div class="badge" id="batBadge">--.- V</div>
  </div>

  <div class="tabs">
    <div class="tab active" onclick="switchTab('ctrl',this)">遥控 & 动作</div>
    <div class="tab" onclick="switchTab('head',this)">头盔 & 灯光</div>
    <div class="tab" onclick="switchTab('cal',this)">10路校准</div>
  </div>

  <!-- 面板1：遥控与动作 -->
  <div id="tab-ctrl">
    <div class="card">
      <h3>双足步态遥控 <span style="font-size:11px;color:var(--muted)">按住移动 · 松手缓停</span></h3>
      <div class="pad">
        <div></div>
        <button class="btn" data-dir="forward">▲ 前进</button>
        <div></div>
        <button class="btn" data-dir="left">◀ 左转</button>
        <button class="btn red" onclick="sendMove('stop')">■ 停</button>
        <button class="btn" data-dir="right">右转 ▶</button>
        <div></div>
        <button class="btn" data-dir="backward">▼ 后退</button>
        <div></div>
      </div>
      <div class="row">
        <label>步态周期</label>
        <input id="period" type="range" min="0.50" max="1.40" step="0.05" value="0.85" oninput="setSpeed(this.value)">
        <span class="val" id="periodVal">0.85s</span>
      </div>
      <div class="row">
        <label>动作速度</label>
        <input id="tempo" type="range" min="50" max="200" step="10" value="100" oninput="setTempo(this.value)">
        <span class="val" id="tempoVal">100%</span>
      </div>
    </div>

    <div class="card">
      <h3>钢铁侠招牌动作库</h3>
      <div class="grid2">
        <button class="btn gold" onclick="runPose(1)">立正归中</button>
        <button class="btn" onclick="runPose(2)">⚡ 右手掌心炮</button>
        <button class="btn" onclick="runPose(3)">🔥 双掌齐发</button>
        <button class="btn" onclick="runPose(4)">🚀 飞行起飞姿态</button>
        <button class="btn" onclick="runPose(5)">💥 超级英雄半蹲</button>
        <button class="btn" onclick="runPose(6)">🎭 面罩开合秀</button>
        <button class="btn" onclick="runPose(7)">👁 警觉扫描</button>
        <button class="btn" onclick="runPose(8)">🫡 胜利敬礼</button>
        <button class="btn" onclick="runPose(9)">🦿 原地踏步</button>
        <button class="btn red" onclick="runPose(10)">★ 全套战甲演示</button>
      </div>
    </div>
  </div>

  <!-- 面板2：头盔与反应堆灯光 -->
  <div id="tab-head" class="hidden">
    <div class="card">
      <h3>头盔与面罩独立控制</h3>
      <div class="row">
        <label>头部转向</label>
        <input id="headYaw" type="range" min="-55" max="55" step="1" value="0" oninput="setHead()">
        <span class="val" id="headYawVal">0°</span>
      </div>
      <div class="row">
        <label>电动面罩</label>
        <input id="faceplate" type="range" min="0" max="60" step="1" value="0" oninput="setHead()">
        <span class="val" id="faceplateVal">闭合</span>
      </div>
      <div class="grid2" style="margin-top:8px">
        <button class="btn gold" onclick="quickFace(60)">掀开面罩</button>
        <button class="btn" onclick="quickFace(0)">闭合面罩（亮眼）</button>
      </div>
    </div>

    <div class="card">
      <h3>WS2812B 反应堆 & 掌心炮灯效（CN2 · IO4）</h3>
      <div class="grid2">
        <button class="btn" onclick="setLed(0)">冰蓝呼吸（默认）</button>
        <button class="btn" onclick="setLed(1)">右手掌心充能</button>
        <button class="btn" onclick="setLed(2)">双掌全功率爆发</button>
        <button class="btn" onclick="setLed(3)">飞行高频脉冲</button>
        <button class="btn red" onclick="setLed(4)">关闭全部灯光</button>
      </div>
    </div>
  </div>

  <!-- 面板3：10 路在线校准 -->
  <div id="tab-cal" class="hidden">
    <div class="card">
      <h3>10 路舵机零位 / 通道映射 / 反向
        <button class="btn mini gold" onclick="toggleCal()" id="calBtn">进入校准</button>
      </h3>
      <div style="font-size:12px;color:var(--muted);margin-bottom:8px">
        进入校准后全机归中（90°）。点“点动”可定位实体舵机；改通道时若冲突会自动互换；完成后记得点击底部保存写入 NVS。
      </div>
      <div id="calList"></div>
      <div class="grid2" style="margin-top:10px">
        <button class="btn gold" onclick="saveCalAll()">保存全部参数到 NVS</button>
        <button class="btn red" onclick="resetCalAll()">恢复出厂默认</button>
      </div>
    </div>
  </div>
</div>
<div class="toast" id="toast"></div>

<script>
const NAMES = [
  "0 左髋前后","1 右髋前后","2 左踝侧倾","3 右踝侧倾",
  "4 左肩前后","5 右肩前后","6 左臂外展","7 右臂外展",
  "8 颈部转向","9 电动面罩"
];
let state = {offsets:Array(10).fill(0), mapping:[0,1,2,3,4,5,6,7,8,9], reverse:Array(10).fill(0), calibrating:false};
let moveTimer = null;

function toast(msg){
  const t=document.getElementById('toast');t.textContent=msg;t.classList.add('show');
  clearTimeout(t._tm);t._tm=setTimeout(()=>t.classList.remove('show'),1800);
}
async function api(url){
  try{const r=await fetch(url);return await r.json();}catch(e){toast('连接中断');return null;}
}
function switchTab(id,el){
  ['ctrl','head','cal'].forEach(k=>document.getElementById('tab-'+k).classList.toggle('hidden',k!==id));
  document.querySelectorAll('.tab').forEach(t=>t.classList.remove('active'));
  el.classList.add('active');
  if(id==='cal') renderCal();
}
function sendMove(dir){api('/api/move?dir='+dir);}
document.querySelectorAll('[data-dir]').forEach(btn=>{
  const dir=btn.dataset.dir;
  const start=(e)=>{e.preventDefault();btn.classList.add('on');sendMove(dir);clearInterval(moveTimer);moveTimer=setInterval(()=>sendMove(dir),260);};
  const stop=()=>{btn.classList.remove('on');clearInterval(moveTimer);sendMove('stop');};
  btn.addEventListener('touchstart',start,{passive:false});
  btn.addEventListener('touchend',stop);btn.addEventListener('touchcancel',stop);
  btn.addEventListener('mousedown',start);btn.addEventListener('mouseup',stop);btn.addEventListener('mouseleave',()=>{if(btn.classList.contains('on'))stop();});
});
function setSpeed(v){document.getElementById('periodVal').textContent=Number(v).toFixed(2)+'s';api('/api/speed?period='+v);}
function setTempo(v){document.getElementById('tempoVal').textContent=v+'%';api('/api/tempo?percent='+v);}
async function runPose(id){const r=await api('/api/pose?id='+id);if(r&&r.ok)toast('执行动作 #'+id);}
function setHead(){
  const y=document.getElementById('headYaw').value;
  const f=document.getElementById('faceplate').value;
  document.getElementById('headYawVal').textContent=y+'°';
  document.getElementById('faceplateVal').textContent=f==0?'闭合':(f+'°');
  api(`/api/head?yaw=${y}&face=${f}`);
}
function quickFace(v){document.getElementById('faceplate').value=v;setHead();}
async function setLed(m){const r=await api('/api/led?mode='+m);if(r&&r.ok)toast('灯效已切换');}

function renderCal(){
  const box=document.getElementById('calList');
  box.innerHTML=NAMES.map((name,i)=>`
    <div class="cal-item">
      <div class="cal-head">
        <strong>${name}</strong>
        <div style="display:flex;align-items:center;gap:6px">
          <select onchange="changeMap(${i},Number(this.value))">
            ${Array.from({length:10},(_,c)=>`<option value="${c}" ${state.mapping[i]===c?'selected':''}>PWM${c}</option>`).join('')}
          </select>
          <label style="font-size:12px"><input type="checkbox" ${state.reverse[i]?'checked':''} onchange="state.reverse[${i}]=this.checked?1:0"> 反向</label>
          <button class="btn mini" onclick="testPwm(${state.mapping[i]})">点动</button>
        </div>
      </div>
      <div class="row" style="margin:2px 0 0">
        <label>零位偏置</label>
        <input type="range" min="-25" max="25" step="1" value="${state.offsets[i]}" oninput="previewOff(${i},Number(this.value))">
        <span class="val" id="offv-${i}">${state.offsets[i]}°</span>
      </div>
    </div>`).join('');
  document.getElementById('calBtn').textContent=state.calibrating?'退出校准':'进入校准';
}
async function toggleCal(){
  const r=await api(state.calibrating?'/api/cal/end':'/api/cal/start');
  if(r&&r.ok){state.calibrating=!state.calibrating;renderCal();toast(state.calibrating?'已进入校准（全机归中）':'已退出校准');}
}
function changeMap(idx,newCh){
  const oldCh=state.mapping[idx];
  const other=state.mapping.indexOf(newCh);
  if(other>=0) state.mapping[other]=oldCh;
  state.mapping[idx]=newCh;
  renderCal();
}
function previewOff(i,v){
  state.offsets[i]=v;state.calibrating=true;
  document.getElementById('offv-'+i).textContent=v+'°';
  api(`/api/cal/preview?servo=${i}&offset=${v}`);
}
function testPwm(ch){api('/api/cal/test?ch='+ch);toast('点动 PWM'+ch);}
async function saveCalAll(){
  const r=await api(`/api/cal/save?offsets=${state.offsets.join(',')}&map=${state.mapping.join(',')}&rev=${state.reverse.join(',')}`);
  if(r&&r.ok) toast('已保存到 NVS（掉电不丢）');
}
async function resetCalAll(){
  const r=await api('/api/cal/reset');
  if(r&&r.ok){state.offsets=r.offsets;state.mapping=r.mapping;state.reverse=r.reverse;renderCal();toast('已恢复默认参数');}
}
async function syncState(){
  const r=await api('/api/state');
  if(!r||!r.ok) return;
  document.getElementById('batBadge').textContent=Number(r.battery).toFixed(2)+' V';
  document.getElementById('apInfo').textContent=r.ap+' · '+r.ip;
  state.offsets=r.offsets;state.mapping=r.mapping;state.reverse=r.reverse;state.calibrating=r.calibrating;
}
syncState();setInterval(syncState,3000);
</script>
</body>
</html>
)rawliteral";
