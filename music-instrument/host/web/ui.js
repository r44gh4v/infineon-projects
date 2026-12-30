import { Synth, PACKS } from "./synth.js";

const synth = new Synth();
const $ = (id) => document.getElementById(id);
const SCENES = ["MOSAIC", "AIR", "BEAT", "SPECTRA", "ORBIT"];
const KEYS = ["C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B"];
window.tessera = { synth, counts: {}, state: null };   // for poking from the console and tests

function log(text) {
  const el = $("log");
  el.textContent = (el.textContent + text + "\n").split("\n").slice(-60).join("\n");
  el.scrollTop = el.scrollHeight;
}

async function cmd(text) {
  const r = await fetch("/cmd", { method: "POST", body: text });
  if (!r.ok) log("The board is not connected, so that command was not sent.");
}

function keys(host, names, make) {
  names.forEach((name, i) => {
    const b = document.createElement("button");
    b.type = "button"; b.textContent = name; b.setAttribute("aria-pressed", i === 0);
    b.onclick = () => cmd(make(name, i));
    host.append(b);
  });
}
keys($("scenes"), ["Mosaic", "Air", "Beat", "Spectra", "Orbit"], (_, i) => `scene ${i}`);
keys($("packs"), PACKS.map((p) => p[0].toUpperCase() + p.slice(1)), (_, i) => `pack ${i}`);
document.querySelectorAll("[data-cmd]").forEach((b) => (b.onclick = () => cmd(b.dataset.cmd)));
$("form").onsubmit = (e) => { e.preventDefault(); const v = $("cmd").value.trim(); if (v) { cmd(v); log("> " + v); } $("cmd").value = ""; };
$("vol").oninput = (e) => synth.setVolume(e.target.value / 100);

// ---- which serial port ---------------------------------------------------------
let portList = "";
function setLink(state, text) {
  $("link").className = state;
  const span = $("link").querySelector("span");
  if (span.textContent !== text) span.textContent = text;
}
function showPort(p) {
  const sel = $("port"), found = p.ports.some((x) => x.port === p.wanted);
  const options = [["auto", "Automatic (first kit found)"],
    ...p.ports.map((x) => [x.port, `${x.port}, ${x.kit ? `Infineon kit${x.serial ? " " + x.serial.slice(0, 4) + "…" : ""}` : x.name || "serial port"}`]),
    ...(found || p.wanted === "auto" || p.wanted === "off" ? [] : [[p.wanted, `${p.wanted}, not plugged in`]]),
    ["off", "Disconnect (free the port)"]];
  if (JSON.stringify(options) !== portList) {      // leave an open menu alone unless the list really changed
    portList = JSON.stringify(options);
    sel.replaceChildren(...options.map(([value, text]) => new Option(text, value)));
  }
  sel.value = p.wanted;
  sel.disabled = p.state === "replay";
  const [state, text] = {
    connected: ["on", `Board connected on ${p.port}`],
    opening: ["busy", `Opening ${p.port}`],
    silent: ["busy", `${p.port} is open, but TESSERA is not answering`],
    busy: ["", `${p.port} is in use by another program`],
    missing: ["", p.wanted === "auto" ? "No kit found. Plug it into USB" : `Can't open ${p.wanted}`],
    off: ["", "Disconnected"],
    replay: ["busy", p.m],
  }[p.state] || ["busy", "Looking for the board"];
  setLink(state, text);
}
$("port").onchange = async (e) => {
  const r = await fetch("/port", { method: "POST", body: e.target.value });
  if (!r.ok) log(`${e.target.value} is no longer available. Choose another port.`);
};

// ---- where the sound plays ---------------------------------------------------
// The board keeps both switches; each is independent. A browser only allows sound after a click,
// so after a page reload "Laptop" can be on while this page is still silent: one click starts it.
let out = { speaker: 0, found: 1, vol: 70, laptop: 0 };
function showOut() {
  const silent = out.laptop && !synth.running;
  $("speaker").setAttribute("aria-pressed", !!out.speaker);
  $("speaker").disabled = !out.found;
  $("laptop").setAttribute("aria-pressed", !!out.laptop && !silent);
  $("laptop").classList.toggle("wait", !!silent);
  $("laptop").textContent = silent ? "Start laptop sound" : "Laptop";
  if (document.activeElement !== $("speaker-vol")) $("speaker-vol").value = out.vol;
  $("hint").textContent = !out.found ? "The board's audio chip did not answer. Press reset on the board."
    : !out.speaker && !out.laptop ? "Sound is off. Choose where to play it." : "";
}
$("speaker").onclick = () => cmd(`speaker ${out.speaker ? "off" : "on"}`);
$("laptop").onclick = async () => {
  if (out.laptop && synth.running) return cmd("laptop off");
  await synth.start();
  synth.setVolume($("vol").value / 100);
  synth.ui("toggle", 1);
  if (out.laptop) showOut(); else cmd("laptop on");
};
let volTimer = 0;
$("speaker-vol").oninput = () => { volTimer ||= setTimeout(() => { volTimer = 0; cmd(`vol ${$("speaker-vol").value}`); }, 60); };

addEventListener("keydown", (e) => {
  if (e.target.tagName === "INPUT" || e.ctrlKey || e.metaKey) return;
  if (e.key >= "1" && e.key <= "5") cmd(`scene ${e.key - 1}`);
  else if (e.key === "q") cmd("pack next");
  else if (e.key === "m") cmd("mute");
  else if (e.key === "r") cmd("recenter");
});

// ---- tile wall -------------------------------------------------------------
const wall = $("wall").getContext("2d");
const COLS = 12, ROWS = 9;
const heat = new Float32Array(COLS * ROWS), hue = new Float32Array(COLS * ROWS).fill(230);
function light(col, row, h, amount = 1) {
  const i = Math.max(0, Math.min(ROWS - 1, row)) * COLS + Math.max(0, Math.min(COLS - 1, col));
  heat[i] = Math.max(heat[i], amount); hue[i] = h;
}
function react(m) {
  if (m.e === "n") light(Math.round(m.m) % 12, ROWS - 1 - Math.floor((m.m - 36) / 6), (Math.round(m.m) % 12) * 30, 1);
  else if (m.e === "d") for (let c = 0; c < COLS; c++) light(c, m.k === "kick" ? ROWS - 1 : m.k === "hat" ? 0 : 4, m.k === "kick" ? 350 : m.k === "hat" ? 190 : 40, 0.7 * m.v);
  else if (m.e === "ui") light((Math.random() * COLS) | 0, (Math.random() * ROWS) | 0, 45, 0.5);
  else if (m.e === "air" && m.on) light(Math.round(m.m) % 12, ROWS - 1 - Math.round(m.c * (ROWS - 1)), (Math.round(m.m) % 12) * 30, m.a);
  else if (m.e === "pad") m.m.forEach((n) => light(n % 12, 8 - Math.floor((n - 36) / 6), (n % 12) * 30, 0.55));
}

function drawWall() {
  const spec = new Uint8Array(512);
  synth.analyser?.getByteFrequencyData(spec);
  const w = 640 / COLS, h = 480 / ROWS;
  wall.fillStyle = "#000"; wall.fillRect(0, 0, 640, 480);
  for (let r = 0; r < ROWS; r++) {
    for (let c = 0; c < COLS; c++) {
      const i = r * COLS + c, band = spec[2 + c * c] / 255, floor = band > (ROWS - r) / (ROWS + 1) ? 10 : 0;
      wall.fillStyle = `hsl(${hue[i]} 85% ${9 + floor + heat[i] * 52}%)`;
      wall.beginPath(); wall.roundRect(c * w + 3, r * h + 3, w - 6, h - 6, 6); wall.fill();
      heat[i] *= 0.9;
    }
  }
  requestAnimationFrame(drawWall);
}
requestAnimationFrame(drawWall);

// ---- radar view ---------------------------------------------------------------
const radar = $("radar").getContext("2d");
const trail = [];
function drawRadar(r) {
  radar.fillStyle = "#000"; radar.fillRect(0, 0, 250, 150);
  radar.strokeStyle = "#333"; radar.beginPath(); radar.moveTo(125, 0); radar.lineTo(125, 150); radar.moveTo(0, 75); radar.lineTo(250, 75); radar.stroke();
  if (r.p) trail.push([125 + r.az * 120, 75 - r.el * 72, Math.max(4, 18 - r.r * 22)]); else trail.shift();
  while (trail.length > 14) trail.shift();
  trail.forEach(([x, y, s], i) => { radar.fillStyle = `rgba(242,162,0,${(i + 1) / trail.length})`; radar.beginPath(); radar.arc(x, y, s, 0, 7); radar.fill(); });
  radar.fillStyle = "#999"; radar.fillText(`signal ${r.snr}`, 6, 144);
}

// ---- messages from the board ---------------------------------------------------
let chunks = null;
function sampleChunk(m) {
  if (m.o === 0) chunks = new Uint8Array(m.n);
  if (!chunks) return;
  const bin = atob(m.d);
  for (let i = 0; i < bin.length; i++) chunks[m.o + i] = bin.charCodeAt(i);
  if (m.o + bin.length >= m.n) {
    synth.loadSample(chunks);
    log(synth.sample ? "Sample received from the board mic. Tap the board to play it." : "Sample received. To hear it here, turn on Laptop and record again.");
    chunks = null;
  }
}

function setPressed(host, index) {
  host.querySelectorAll("button").forEach((b, i) => b.setAttribute("aria-pressed", i === index));
}

function handle(m) {
  window.tessera.counts[m.e] = (window.tessera.counts[m.e] || 0) + 1;
  if (out.laptop || m.e === "st") synth.play(m);
  react(m);
  if (m.e === "s") {
    drawRadar(m.radar);
    $("v-hand").textContent = m.radar.p ? `${Math.round(m.radar.r * 100)} cm` : "none";
    const [x, y] = m.acc;
    $("v-tilt").textContent = Math.hypot(x, y) < 0.15 ? "flat" : `${Math.round(Math.asin(Math.max(-1, Math.min(1, x))) * 57.3)}° / ${Math.round(Math.asin(Math.max(-1, Math.min(1, y))) * 57.3)}°`;
    $("v-alt").textContent = `${m.alt.toFixed(1)} m`;
    $("v-mic").textContent = `${m.mic} dB`;
  } else if (m.e === "st") {
    window.tessera.state = m;
    setPressed($("scenes"), m.scene); setPressed($("packs"), m.pack);
    $("mute").setAttribute("aria-pressed", !!m.mute);
    $("v-scene").textContent = SCENES[m.scene];
    $("v-key").textContent = `${KEYS[m.root]}, ${m.bpm}`;
  } else if (m.e === "out") {
    if (!m.laptop && synth.running) synth.allOff();
    out = m; showOut();
  } else if (m.e === "g") $("v-gesture").textContent = m.k.replace("_", " ");
  else if (m.e === "smp") sampleChunk(m);
  else if (m.e === "port") showPort(m);
  else if (m.e === "bridge") log(m.m);
  else if (m.e === "log") log(m.m);
  else if (m.e === "stat" || m.e === "spk" || m.e === "hello") log(JSON.stringify(m));
}

const events = new EventSource("/events");
events.onopen = () => setLink("busy", "Looking for the board");   // the bridge sends the port state next
events.onerror = () => { setLink("", "Bridge stopped. Run host/bridge.py"); $("port").disabled = true; };
events.onmessage = (e) => { let m; try { m = JSON.parse(e.data); } catch { return; } handle(m); };
