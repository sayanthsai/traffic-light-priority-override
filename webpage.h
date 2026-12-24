// Web page shown by the ESP32
#pragma once
#include <Arduino.h>

const char HTML_PAGE[] PROGMEM = R"rawHTML(
<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width, initial-scale=1.0">
<title>Emergency Traffic Control</title>
<style>
  @import url('https://fonts.googleapis.com/css2?family=Rajdhani:wght@600;700&family=Share+Tech+Mono&display=swap');

  :root {
    --red:    #ff3333;
    --yellow: #ffcc00;
    --green:  #00e676;
    --bg:     #0a0e1a;
    --panel:  #111827;
    --border: #1e3a5f;
    --text:   #c9d1e0;
  }

  * { box-sizing: border-box; margin: 0; padding: 0; }

  body {
    background: var(--bg);
    color: var(--text);
    font-family: 'Rajdhani', sans-serif;
    min-height: 100vh;
    display: flex;
    flex-direction: column;
    align-items: center;
    padding: 24px 16px;
  }

  /* Scanline overlay */
  body::before {
    content: '';
    position: fixed; inset: 0;
    background: repeating-linear-gradient(0deg, transparent, transparent 2px, rgba(0,0,0,.07) 2px, rgba(0,0,0,.07) 4px);
    pointer-events: none;
    z-index: 99;
  }

  header {
    text-align: center;
    margin-bottom: 28px;
  }
  header h1 {
    font-size: 2rem;
    font-weight: 700;
    letter-spacing: 3px;
    color: #fff;
    text-shadow: 0 0 18px rgba(255,60,60,.5);
  }
  header p {
    font-family: 'Share Tech Mono', monospace;
    font-size: .75rem;
    color: #4a6fa5;
    margin-top: 4px;
    letter-spacing: 2px;
  }

  /* Intersection diagram */
  .diagram {
    position: relative;
    width: 260px;
    height: 260px;
    margin: 0 auto 32px;
  }
  .road-h, .road-v {
    position: absolute;
    background: #1a2333;
    border: 1px solid var(--border);
  }
  .road-h { top: 50%; left: 0; right: 0; height: 60px; transform: translateY(-50%); }
  .road-v { left: 50%; top: 0; bottom: 0; width: 60px; transform: translateX(-50%); }
  .center-box {
    position: absolute;
    top:50%; left:50%;
    transform: translate(-50%,-50%);
    width: 60px; height: 60px;
    background: #263248;
    border: 1px solid var(--border);
    display: flex; align-items: center; justify-content: center;
    font-size: .65rem;
    color: #4a6fa5;
    letter-spacing: 1px;
    text-align: center;
  }

  /* Traffic light dots on diagram */
  .tl {
    position: absolute;
    display: flex;
    gap: 5px;
    align-items: center;
  }
  .dot {
    width: 14px; height: 14px;
    border-radius: 50%;
    background: #1e2d45;
    border: 1px solid #2a3f5f;
    transition: background .3s, box-shadow .3s;
  }
  .dot.on-red    { background: var(--red);    box-shadow: 0 0 8px var(--red); }
  .dot.on-yellow { background: var(--yellow); box-shadow: 0 0 8px var(--yellow); }
  .dot.on-green  { background: var(--green);  box-shadow: 0 0 8px var(--green); }

  /* Position each side's light cluster */
  #tl-front { flex-direction: column; top: 10px;  left: 50%; transform: translateX(-50%); }
  #tl-back  { flex-direction: column; bottom:10px;left: 50%; transform: translateX(-50%); }
  #tl-right { flex-direction: row;    right:10px; top:  50%; transform: translateY(-50%); }
  #tl-left  { flex-direction: row;    left: 10px; top:  50%; transform: translateY(-50%); }

  /* Direction buttons */
  .btn-grid {
    display: grid;
    grid-template-columns: 1fr 1fr 1fr;
    grid-template-rows: auto auto auto;
    gap: 10px;
    width: 280px;
    margin-bottom: 24px;
  }
  .dir-btn {
    background: var(--panel);
    border: 1.5px solid var(--border);
    color: #fff;
    font-family: 'Rajdhani', sans-serif;
    font-size: 1rem;
    font-weight: 700;
    letter-spacing: 1px;
    padding: 16px 10px;
    border-radius: 8px;
    cursor: pointer;
    transition: all .2s;
    display: flex;
    flex-direction: column;
    align-items: center;
    gap: 4px;
  }
  .dir-btn span.ico { font-size: 1.5rem; }
  .dir-btn:hover { border-color: #4a90e2; background: #1a2c45; }
  .dir-btn.active {
    background: #0d2a0d;
    border-color: var(--green);
    box-shadow: 0 0 14px rgba(0,230,118,.25);
    color: var(--green);
  }
  .dir-btn:nth-child(1) { grid-column: 2; grid-row: 1; }  /* Front  */
  .dir-btn:nth-child(2) { grid-column: 1; grid-row: 2; }  /* Left   */
  .dir-btn:nth-child(3) { grid-column: 3; grid-row: 2; }  /* Right  */
  .dir-btn:nth-child(4) { grid-column: 2; grid-row: 3; }  /* Back   */

  .normal-btn {
    background: transparent;
    border: 1.5px solid #2a3f5f;
    color: var(--text);
    font-family: 'Rajdhani', sans-serif;
    font-size: 1rem;
    font-weight: 600;
    letter-spacing: 1px;
    padding: 12px 28px;
    border-radius: 8px;
    cursor: pointer;
    transition: all .2s;
    margin-bottom: 20px;
  }
  .normal-btn:hover { border-color: #4a6fa5; color: #fff; }

  .status-bar {
    width: 100%;
    max-width: 340px;
    background: var(--panel);
    border: 1px solid var(--border);
    border-radius: 8px;
    padding: 12px 16px;
    font-family: 'Share Tech Mono', monospace;
    font-size: .78rem;
    color: #4a90e2;
    letter-spacing: 1px;
    text-align: center;
    min-height: 44px;
  }

  .status-bar.emergency { color: var(--red); border-color: rgba(255,51,51,.4); }
  .status-bar.active    { color: var(--green); border-color: rgba(0,230,118,.4); }
</style>
</head>
<body>

<header>
  <h1>🚨 EMERGENCY CONTROL</h1>
  <p>TRAFFIC OVERRIDE SYSTEM · v1.0</p>
</header>

<!-- Mini intersection diagram with live LED dots -->
<div class="diagram">
  <div class="road-h"></div>
  <div class="road-v"></div>
  <div class="center-box">INTER<br>SECT</div>

  <div class="tl" id="tl-front">
    <div class="dot" id="f-r"></div>
    <div class="dot" id="f-y"></div>
    <div class="dot" id="f-g"></div>
  </div>
  <div class="tl" id="tl-right">
    <div class="dot" id="r-r"></div>
    <div class="dot" id="r-y"></div>
    <div class="dot" id="r-g"></div>
  </div>
  <div class="tl" id="tl-back">
    <div class="dot" id="b-r"></div>
    <div class="dot" id="b-y"></div>
    <div class="dot" id="b-g"></div>
  </div>
  <div class="tl" id="tl-left">
    <div class="dot" id="l-r"></div>
    <div class="dot" id="l-y"></div>
    <div class="dot" id="l-g"></div>
  </div>
</div>

<!-- Direction control buttons -->
<div class="btn-grid">
  <button class="dir-btn" id="btn-front" onclick="activate(0)">
    <span class="ico">⬆</span>FRONT
  </button>
  <button class="dir-btn" id="btn-left"  onclick="activate(3)">
    <span class="ico">⬅</span>LEFT
  </button>
  <button class="dir-btn" id="btn-right" onclick="activate(1)">
    <span class="ico">➡</span>RIGHT
  </button>
  <button class="dir-btn" id="btn-back"  onclick="activate(2)">
    <span class="ico">⬇</span>BACK
  </button>
</div>

<button class="normal-btn" onclick="resumeNormal()">↩ RESUME NORMAL OPERATION</button>

<div class="status-bar" id="status">● NORMAL TRAFFIC OPERATION ACTIVE</div>

<script>
const STATUS = document.getElementById('status');
const BTNS   = [
  document.getElementById('btn-front'),
  document.getElementById('btn-right'),
  document.getElementById('btn-back'),
  document.getElementById('btn-left'),
];

// Diagram dot refs  [red, yellow, green]
const DOTS = [
  [document.getElementById('f-r'), document.getElementById('f-y'), document.getElementById('f-g')],
  [document.getElementById('r-r'), document.getElementById('r-y'), document.getElementById('r-g')],
  [document.getElementById('b-r'), document.getElementById('b-y'), document.getElementById('b-g')],
  [document.getElementById('l-r'), document.getElementById('l-y'), document.getElementById('l-g')],
];

let activeDir = -1;
let pingTimer = null;

function setDot(side, color) {   // color: 'red' | 'yellow' | 'green'
  DOTS[side].forEach(d => d.className = 'dot');
  const idx = color === 'red' ? 0 : color === 'yellow' ? 1 : 2;
  DOTS[side][idx].classList.add('on-' + color);
}

function updateDiagram(dir) {
  // dir=-1 → normal (simplified: show front green, rest red)
  if (dir === -1) {
    // Just show a neutral state; real state comes from /status polling
    setDot(0, 'green'); setDot(1, 'red'); setDot(2, 'red'); setDot(3, 'red');
  } else {
    for (let i = 0; i < 4; i++) setDot(i, i === dir ? 'green' : 'red');
  }
}

function activate(dir) {
  fetch('/emergency?dir=' + dir)
    .then(r => r.text())
    .then(msg => {
      activeDir = dir;
      BTNS.forEach((b, i) => b.classList.toggle('active', i === dir));
      STATUS.className = 'status-bar active';
      STATUS.textContent = '● ' + msg.toUpperCase();
      updateDiagram(dir);
      startPing();
    })
    .catch(() => { STATUS.textContent = '✖ CONNECTION ERROR'; });
}

function resumeNormal() {
  fetch('/normal')
    .then(r => r.text())
    .then(msg => {
      activeDir = -1;
      BTNS.forEach(b => b.classList.remove('active'));
      STATUS.className = 'status-bar';
      STATUS.textContent = '● ' + msg.toUpperCase();
      updateDiagram(-1);
      stopPing();
    });
}

function startPing() {
  stopPing();
  pingTimer = setInterval(() => fetch('/ping').catch(() => {}), 3000);
}
function stopPing() {
  if (pingTimer) { clearInterval(pingTimer); pingTimer = null; }
}

// Keep pinging as long as page is open (covers page-load reconnect)
window.addEventListener('load', () => {
  fetch('/status')
    .then(r => r.json())
    .then(s => {
      if (s.emergency && s.dir >= 0) {
        activeDir = s.dir;
        BTNS.forEach((b, i) => b.classList.toggle('active', i === activeDir));
        STATUS.className = 'status-bar active';
        STATUS.textContent = '● EMERGENCY ACTIVE – DIR ' + ['FRONT','RIGHT','BACK','LEFT'][activeDir];
        updateDiagram(activeDir);
        startPing();
      } else {
        updateDiagram(-1);
      }
    });
});
</script>
</body>
</html>
)rawHTML";
