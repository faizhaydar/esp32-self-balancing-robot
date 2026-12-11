// =====================================================================
//  web_page.h - the phone control page
// =====================================================================
//  This is a normal web page (HTML + CSS + JavaScript) stored inside the
//  ESP32. Your phone downloads it from http://192.168.4.1
//
//  How it talks to the robot:
//   - every 100 ms it calls  /j?x=..&y=..  with the joystick position
//     (-1..1); the robot answers with one status line + new log text
//   - buttons and settings call  /c?k=<command>, e.g. /c?k=p48
//  If the robot hears nothing for 0.5 s it stops, so closing the page
//  or walking out of Wi-Fi range is safe.
//
//  No internet is needed: everything is in this one file.
// =====================================================================
#pragma once

const char CONTROL_PAGE[] = R"PAGE(<!DOCTYPE html>
<html lang="en"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1,user-scalable=no">
<meta name="theme-color" content="#0e1116">
<title>Balancing Robot</title>
<style>
:root{--bg:#0e1116;--card:#171b22;--line:#262c36;--text:#e8ecf2;--dim:#8a94a6;
--accent:#3ddc97;--warn:#ffb547;--bad:#ff5d5d;--blue:#5aa9ff}
*{box-sizing:border-box}
body{margin:0;background:var(--bg);color:var(--text);font:15px/1.4 system-ui,-apple-system,Segoe UI,Roboto,sans-serif;
-webkit-user-select:none;user-select:none}
main{max-width:480px;margin:0 auto;padding:12px 14px 40px}
header{display:flex;align-items:center;justify-content:space-between;margin-bottom:12px}
h1{font-size:18px;margin:0;letter-spacing:.2px}
h1 small{display:block;font-size:12px;color:var(--dim);font-weight:400}
.pills{display:flex;gap:6px}
.pill{font-size:12px;padding:4px 10px;border-radius:999px;background:var(--card);border:1px solid var(--line);
display:flex;align-items:center;gap:6px;white-space:nowrap}
.dot{width:8px;height:8px;border-radius:50%;background:var(--dim)}
.card{background:var(--card);border:1px solid var(--line);border-radius:14px;padding:12px;margin-bottom:10px}
.top{display:grid;grid-template-columns:110px 1fr;gap:10px;align-items:center}
#bot{width:100%;height:110px}
.stats{display:grid;grid-template-columns:1fr 1fr;gap:8px}
.stat span{display:block;font-size:11px;color:var(--dim);text-transform:uppercase;letter-spacing:.5px}
.stat b{font-size:20px;font-variant-numeric:tabular-nums}
.bar{height:6px;background:var(--line);border-radius:3px;margin-top:4px;overflow:hidden}
.bar i{display:block;height:100%;width:0;background:var(--accent);transition:width .1s}
#pad{width:240px;height:240px;margin:6px auto;border-radius:50%;position:relative;touch-action:none;
background:radial-gradient(circle,#1c222b 0 32%,#161a21 33% 65%,#12161c 66%);border:1px solid var(--line)}
#pad:before,#pad:after{content:"";position:absolute;background:var(--line)}
#pad:before{left:50%;top:12px;bottom:12px;width:1px}
#pad:after{top:50%;left:12px;right:12px;height:1px}
.arrow{position:absolute;color:var(--dim);font-size:12px}
#knob{width:84px;height:84px;border-radius:50%;position:absolute;left:78px;top:78px;pointer-events:none;z-index:1;
background:radial-gradient(circle at 35% 30%,#6ff0b8,var(--accent) 55%,#1f9b67);box-shadow:0 6px 20px #3ddc9744}
.hint{text-align:center;color:var(--dim);font-size:12px;margin-top:2px}
.row{display:flex;gap:8px;margin-top:8px}
button{flex:1;font:600 15px system-ui,sans-serif;padding:12px 8px;border:1px solid var(--line);border-radius:10px;
background:#1f252e;color:var(--text)}
button:active{transform:scale(.97)}
#stop{background:var(--bad);border-color:var(--bad);color:#fff}
#go{background:#1f7a52;border-color:#1f7a52;color:#fff}
.small button{font-size:14px;white-space:nowrap;padding:11px 4px}
.on{background:#173a2b!important;border-color:var(--accent)!important;color:var(--accent)!important}
label.sl{display:flex;justify-content:space-between;font-size:13px;color:var(--dim);margin-top:6px}
label.sl b{color:var(--text)}
input[type=range]{width:100%;accent-color:var(--accent)}
details{background:var(--card);border:1px solid var(--line);border-radius:14px;margin-bottom:10px}
summary{padding:12px;font-weight:600;cursor:pointer}
.inner{padding:0 12px 12px}
.grid{display:grid;grid-template-columns:repeat(3,1fr);gap:8px}
.field span{display:block;font-size:11px;color:var(--dim)}
.field input,#cmd{width:100%;padding:9px;border-radius:8px;border:1px solid var(--line);background:#0f1318;
color:var(--text);font:15px system-ui,sans-serif;-webkit-user-select:text;user-select:text}
.note{font-size:12px;color:var(--dim);margin-top:8px}
#log{font:12px ui-monospace,Menlo,Consolas,monospace;background:#0a0c10;border-radius:8px;padding:8px;height:150px;
overflow-y:auto;white-space:pre-wrap;color:#b9c3d3;-webkit-user-select:text;user-select:text}
</style></head><body><main>

<header>
  <h1>Balancing Robot<small>ESP32 &middot; 192.168.4.1</small></h1>
  <div class="pills">
    <div class="pill"><i class="dot" id="linkDot"></i><span id="link">...</span></div>
    <div class="pill" id="state">-</div>
  </div>
</header>

<div class="card top">
  <svg id="bot" viewBox="-60 -70 120 140">
    <line x1="-55" y1="52" x2="55" y2="52" stroke="#262c36" stroke-width="2"/>
    <g id="botBody">
      <rect x="-14" y="-58" width="28" height="92" rx="6" fill="#2b3340" stroke="#3ddc97" stroke-width="2"/>
      <rect x="-8" y="-48" width="16" height="10" rx="2" fill="#3ddc97" opacity=".7"/>
      <circle cx="0" cy="38" r="13" fill="#11151b" stroke="#8a94a6" stroke-width="3"/>
    </g>
  </svg>
  <div class="stats">
    <div class="stat"><span>Lean</span><b id="lean">-</b></div>
    <div class="stat"><span>Balance angle</span><b id="bal">-</b></div>
    <div class="stat"><span>Position</span><b id="pos">-</b></div>
    <div class="stat"><span>Motor power</span><b id="pwm">-</b><div class="bar"><i id="pwmBar"></i></div></div>
  </div>
</div>

<div class="card">
  <div id="pad">
    <span class="arrow" style="left:50%;top:4px;transform:translateX(-50%)">&#9650;</span>
    <span class="arrow" style="left:50%;bottom:4px;transform:translateX(-50%)">&#9660;</span>
    <span class="arrow" style="left:6px;top:50%;transform:translateY(-50%)">&#9664;</span>
    <span class="arrow" style="right:6px;top:50%;transform:translateY(-50%)">&#9654;</span>
    <div id="knob"></div>
  </div>
  <div class="hint">Drag to drive &middot; on a laptop use the arrow keys or WASD</div>
  <label class="sl">Top speed <b id="speedTxt">-</b></label>
  <input type="range" id="speed" min="0.05" max="0.30" step="0.01" value="0.12">
  <label class="sl">Turn strength <b id="turnTxt">-</b></label>
  <input type="range" id="turn" min="10" max="100" step="5" value="40">
</div>

<div class="card">
  <div class="row" style="margin-top:0">
    <button id="stop">STOP</button>
    <button id="go">START</button>
  </div>
  <div class="row small">
    <button id="trim">Auto-trim</button>
    <button id="save">Save angle</button>
    <button id="measure">Measure</button>
  </div>
  <div class="note">Auto-trim learns the balance angle while the robot stands still.
  Press <b>Save angle</b> once it settles so it is remembered after power-off.
  <b>Measure</b> reports how much the robot sways over 15 s (see Console).</div>
</div>

<details>
  <summary>Tuning</summary>
  <div class="inner">
    <div class="grid">
      <label class="field"><span>Kp (lean)</span><input data-cmd="p" type="number" step="0.5" inputmode="decimal"></label>
      <label class="field"><span>Kd (tip speed)</span><input data-cmd="d" type="number" step="0.1" inputmode="decimal"></label>
      <label class="field"><span>Ki</span><input data-cmd="i" type="number" step="0.1" inputmode="decimal"></label>
      <label class="field"><span>Kv (wheel speed)</span><input data-cmd="v" type="number" step="1" inputmode="decimal"></label>
      <label class="field"><span>Ke (position)</span><input data-cmd="e" type="number" step="50" inputmode="decimal"></label>
      <label class="field"><span>Min power</span><input data-cmd="m" type="number" step="1" inputmode="numeric"></label>
    </div>
    <div class="note">A new value is sent as soon as you leave the box or press Enter.
    Changes are lost at power-off; copy good values into config.h.</div>
  </div>
</details>

<details>
  <summary>Console</summary>
  <div class="inner">
    <div id="log"></div>
    <div class="row"><input id="cmd" placeholder="command, e.g. p48 or h for help"><button id="send" style="flex:0 0 80px">Send</button></div>
  </div>
</details>

</main><script>
const $ = id => document.getElementById(id);
const num = (v, d) => (+v).toFixed(d).replace('-', '\u2212');   // proper minus sign
const pad = $('pad'), knob = $('knob');
const RANGE = 78;                       // how far the knob can travel (px)
let joyX = 0, joyY = 0, pointer = null, busy = false, keys = {};

// ---------- joystick (touch or mouse) ----------
function moveKnob(x, y) {
  knob.style.left = (78 + x * RANGE) + 'px';
  knob.style.top  = (78 - y * RANGE) + 'px';
}
function fromPointer(e) {
  const r = pad.getBoundingClientRect();
  let x = (e.clientX - r.left - r.width / 2) / RANGE;
  let y = -(e.clientY - r.top - r.height / 2) / RANGE;
  const len = Math.hypot(x, y);
  if (len > 1) { x /= len; y /= len; }
  moveKnob(x, y);
  joyX = Math.abs(x) < 0.08 ? 0 : x;    // small dead zone in the middle
  joyY = Math.abs(y) < 0.08 ? 0 : y;
}
function release(e) {
  if (e.pointerId !== pointer) return;
  pointer = null; joyX = 0; joyY = 0; moveKnob(0, 0);
}
pad.addEventListener('pointerdown', e => { pointer = e.pointerId; pad.setPointerCapture(pointer); fromPointer(e); });
pad.addEventListener('pointermove', e => { if (e.pointerId === pointer) fromPointer(e); });
pad.addEventListener('pointerup', release);
pad.addEventListener('pointercancel', release);

// ---------- keyboard (laptop) ----------
function fromKeys() {
  if (pointer !== null) return;
  const y = (keys.ArrowUp || keys.w ? 1 : 0) - (keys.ArrowDown || keys.s ? 1 : 0);
  const x = (keys.ArrowRight || keys.d ? 1 : 0) - (keys.ArrowLeft || keys.a ? 1 : 0);
  joyX = x; joyY = y; moveKnob(x * 0.8, y * 0.8);
}
const typing = () => document.activeElement && document.activeElement.tagName === 'INPUT';
addEventListener('keydown', e => { if (typing()) return; keys[e.key] = true; fromKeys(); });
addEventListener('keyup', e => { keys[e.key] = false; fromKeys(); });

// ---------- talking to the robot ----------
function send(command) { fetch('/c?k=' + encodeURIComponent(command)).catch(() => {}); }

function addLog(text) {
  const log = $('log');
  log.textContent += text;
  if (log.textContent.length > 6000) log.textContent = log.textContent.slice(-4000);
  log.scrollTop = log.scrollHeight;
}

function setLink(ok) {
  $('link').textContent = ok ? 'Connected' : 'No signal';
  $('linkDot').style.background = ok ? 'var(--accent)' : 'var(--bad)';
}

// Status line: tilt;balance;pos;power;autotrim;state;maxSpeed;maxTurn;Kp;Ki;Kd;Kv;Ke;minPower
function show(reply) {
  const nl = reply.indexOf('\n');
  const f = reply.slice(0, nl).split(';');
  const tilt = +f[0], balance = +f[1], power = +f[3];
  const lean = tilt - balance;
  $('lean').textContent = (lean >= 0 ? '+' : '') + num(lean, 1) + '\u00b0';
  $('bal').textContent = num(balance, 2) + '\u00b0';
  $('pos').textContent = num(f[2], 1) + ' cm';
  $('pwm').textContent = num(power, 0);
  const bar = $('pwmBar');
  bar.style.width = Math.min(100, Math.abs(power) / 2.55) + '%';
  bar.style.background = Math.abs(power) > 200 ? 'var(--bad)' : Math.abs(power) > 120 ? 'var(--warn)' : 'var(--accent)';
  const shown = Math.max(-40, Math.min(40, -lean * 3));   // exaggerated x3 so small leans are visible
  $('botBody').setAttribute('transform', 'rotate(' + shown + ' 0 38)');

  const state = $('state');
  state.textContent = f[5];
  state.style.color = f[5] === 'BALANCING' ? 'var(--accent)' : f[5] === 'FALLEN' ? 'var(--warn)' : 'var(--bad)';
  $('trim').classList.toggle('on', f[4] === '1');
  $('trim').textContent = 'Auto-trim ' + (f[4] === '1' ? 'ON' : 'OFF');

  syncSlider('speed', f[6], v => (+v).toFixed(2) + ' m/s');
  syncSlider('turn', f[7], v => v);
  const values = {p: f[8], i: f[9], d: f[10], v: f[11], e: f[12], m: f[13]};
  document.querySelectorAll('[data-cmd]').forEach(box => {
    if (document.activeElement !== box) box.value = +values[box.dataset.cmd];
  });
  const log = reply.slice(nl + 1);
  if (log.length) addLog(log);
}

const sliding = {};
function syncSlider(id, value, label) {
  if (!sliding[id]) $(id).value = value;
  $(id + 'Txt').textContent = label($(id).value);
}

async function tick() {
  if (busy) return;
  busy = true;
  const abort = new AbortController();
  const timer = setTimeout(() => abort.abort(), 1000);
  try {
    const r = await fetch('/j?x=' + joyX.toFixed(2) + '&y=' + joyY.toFixed(2), {signal: abort.signal});
    show(await r.text());
    setLink(true);
  } catch (e) { setLink(false); }
  clearTimeout(timer);
  busy = false;
}
setInterval(tick, 100);

// ---------- buttons and settings ----------
$('stop').onclick = () => send('q');
$('go').onclick = () => send('g');
$('trim').onclick = () => send('a');
$('save').onclick = () => send('w');
$('measure').onclick = () => send('u15');

[['speed', 's'], ['turn', 'b']].forEach(([id, letter]) => {
  const s = $(id);
  s.addEventListener('input', () => { sliding[id] = true; });
  s.addEventListener('change', () => { send(letter + s.value); setTimeout(() => sliding[id] = false, 500); });
});

document.querySelectorAll('[data-cmd]').forEach(box => {
  box.addEventListener('change', () => { if (box.value !== '') send(box.dataset.cmd + box.value); });
  box.addEventListener('keydown', e => { if (e.key === 'Enter') box.blur(); });
});

function sendTyped() {
  const c = $('cmd');
  if (c.value.trim()) { addLog('> ' + c.value.trim() + '\n'); send(c.value.trim()); c.value = ''; }
}
$('send').onclick = sendTyped;
$('cmd').addEventListener('keydown', e => { if (e.key === 'Enter') sendTyped(); });
</script></body></html>)PAGE";
