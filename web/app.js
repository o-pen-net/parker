// Parker's control page (ESPHome web_server js_include). ?demo=1 = a fake Parker.
"use strict";
const M = Math;
const D = document, $ = id => D.getElementById(id);
const DEMO = new URLSearchParams(location.search).get("demo") === "1";

// ---- page shell
D.documentElement.lang = "en";
const vp = D.createElement("meta"); vp.name = "viewport"; vp.content = "width=device-width,initial-scale=1";
D.head.append(vp);
D.head.insertAdjacentHTML("beforeend", `<meta name="apple-mobile-web-app-capable" content="yes"><meta name="mobile-web-app-capable" content="yes">`);
D.title = "Parker";
D.querySelector("esp-app")?.remove();
D.body.dataset.link = "waiting"; D.body.dataset.page = "Play";
D.body.insertAdjacentHTML("afterbegin", `<main>
<header>
<div class="mast"><span class="badge" aria-hidden=true>★</span><h1>Parker</h1>
<div class="pills"><span id="status" role="status">Connecting</span><span id="upd" role="status"></span></div><p id="reading" role="status"></p></div>
<nav aria-label="Parker sections">
<button data-page-to="Play">Play</button><button data-page-to="Lights">Lights</button>
<button data-page-to="Sound">Sound</button><button data-page-to="Workshop">Workshop</button>
</nav>
</header>
<div class="desk">
<aside class="modelPlate" aria-label="Parker model">
<div class="well"><svg id="model" class="snap" viewBox="22 -7 396 249" role="img"></svg></div>
<div id="drive"></div>
</aside>
<section class="tray" id="tray" aria-label="Parker controls"></section>
</div>
<footer>
<p id="message" role="status"></p>${DEMO ? `
<details id="demo"><summary>Demo controls</summary><div class="foldBody">
<div class="railRow"><span id="lostLabel">Parker unreachable</span><button id="lostDemo" data-act="lostDemo" role="switch" aria-labelledby="lostLabel" aria-checked="false">Off</button></div>
<div class="railRow"><span id="showLabel">Music show running</span><button id="showDemo" data-act="showDemo" role="switch" aria-labelledby="showLabel" aria-checked="false">Off</button></div>
</div></details>` : ""}
</footer>
</main>
<dialog id="guard" aria-labelledby="guardTitle"><h2 id="guardTitle"></h2>
<div id="guardBody"></div><p id="guardHint" role="status"></p><div id="guardKeys"></div>
</dialog>`);

// ---- Parker's entities (names as in parker.yaml)
const E = {
doors: "switch/Doors 1 to 5", gate: "switch/Star gate",
left: "switch/Setup: screen 1 (GPIO 8 and 9) is the left eye", rest: "switch/Setup: gate motor rests when open",
vol: "number/Setup: sound volume (%)", bayB: "number/Setup: bay lights brightness (%)",
speed: "number/Setup: light effects speed (%)",
count: "number/Test: doors cycles to run", wait: "number/Test: doors wait between moves (s)",
eyes: "select/Eyes", opening: "select/Setup: bay lights effect when the doors open",
level: "sensor/Mic: level", peak: "sensor/Mic: peak", done: "sensor/Test: doors cycles done",
listen: "binary_sensor/Word test: listening", padD: "binary_sensor/Touch: doors", padG: "binary_sensor/Touch: star gate"
};
const SHOW = "binary_sensor/Show running", PLAYING = "binary_sensor/Sound playing";
const SCENE = "select/Lights: play together", TRACK = "select/Music: track", TOGETHER = "Play together";
const STRIPS = ["light/Lights: small bays", "light/Lights: star garage", "light/Lights: top floor, star wing",
"light/Lights: top floor, back wall"];
const MOTORS = [
["Shut position", "Sets where the five doors stop when they close.", "number/Setup: doors closed position"],
["Open position", "Sets where the five doors stop when they open.", "number/Setup: doors open position"],
["Jumps per move", "Splits the movement into this many steps.", "number/Setup: doors move in jumps"],
["Pause after a jump", "Sets how long the doors wait between steps.", "number/Setup: doors pause after a jump (ms)", "ms"],
["Opening time", "Sets how long the doors take to open, with 0 for jumps. Above 0.5 s door 5 may not open fully.", "number/Setup: doors open time (s, 0 = jumps)", "s"],
["Hold at the end", "Keeps the motor in place this long after a move.", "number/Setup: doors hold at the end (ms)", "ms"],
["Ease off", "Sets how far the motor backs off after holding the doors.", "number/Setup: doors ease off at the end"],
["Shut position", "Sets where the star gate stops when it closes.", "number/Setup: gate shut position"],
["Open position", "Sets where the star gate stops when it opens.", "number/Setup: gate open position"],
["Move time", "Sets how long the gate takes to move, with 0 for one jump.", "number/Setup: gate move time (s, 0 = jump)", "s"],
["Motor rests when open", "Lets the motor relax once the gate is open.", E.rest],
["Closing time", "Sets how long the doors take to close. Longer is softer and quieter, 0 drops them in jumps.", "number/Setup: doors close time (s, 0 = jumps)", "s"]
];
const RESTART = "text_sensor/Last restart";
const FW = "text_sensor/Firmware", UPD = "binary_sensor/Update running", MAP = "text_sensor/Storage map",
UP = "sensor/Uptime", TEMP = "sensor/Board temperature", WIFI = "sensor/WiFi signal", MEM = "sensor/Free memory",
SCREENS = ["binary_sensor/Screen 1 found (GPIO 8 and 9)", "binary_sensor/Screen 2 found (GPIO 13 and 14)"],
LSHOW = "switch/Setup: light show opens doors and gate first", MEASURE = "Setup: measure sound delay",
DELAY = "sensor/Setup: measured sound delay (ms)", FALLBACK = "number/Setup: show sound delay (ms)",
VOICE = "switch/Voice commands", WORDS = "text_sensor/Voice: words", HEARD = "text_sensor/Voice: last heard", MICSW = "switch/Microphone";
const OPEN = "binary_sensor/Workshop unlocked", RUNNING = "binary_sensor/Microphone running",
SAVEFAIL = "binary_sensor/Microphone save failed", PACK = "switch/Songs: accept a new pack", CLEAR = "Weather: clear location";
const unlocked = () => isOn(OPEN), micOff = () => !isOn(MICSW), hearing = () => !micOff() && isOn(RUNNING);
const LOCKED = "Workshop locked. Hold both pads together for 5 seconds to unlock it for 10 minutes.";
const MIC_OFF = "Microphone is off. To switch it on, unlock the workshop at the garage and go to Sound.";
const micStatus = () => !has(MICSW) ? "Waiting for microphone status." : micOff() ? "Microphone is off." :
hearing() ? "Microphone is on." : "Microphone switched on. Waiting for sound input.";
const KNOWN = [...Object.values(E), ...STRIPS, ...MOTORS.map(m => m[2]), RESTART, FW];
const GAME = "text_sensor/Game", GSOUND = "switch/Games: sound", WNOW = "text_sensor/Weather: now",
WUPD = "text_sensor/Weather: updated", WSPEAK = "switch/Weather: speak", LAT = "number/Setup: weather latitude",
LON = "number/Setup: weather longitude", TZ = "select/Setup: time zone", TZNOW = "text_sensor/Clock: time zone", GTIME = "text_sensor/Parker time", ESTATE = "text_sensor/Engine: state",
ELOUD = "sensor/Engine: loudness", LSTAGE = "text_sensor/Last car home: stage", LSLEEP = "switch/Last car home: say sleep tight",
DSTATE = "text_sensor/Delivery: state", BIGF = "sensor/Big memory free", BIGS = "sensor/Big memory size";

// ---- look
const ink = "#263550", shell = "#fff8de";
const paints = ["#dd4149", "#f6c52e", "#42aa65", "#78cde9", "#3276cb", "#8654c8", "#ffe1a0"];
const names = ["Red", "Yellow", "Green", "Light blue", "Blue", "Purple", "Warm white", "Off"];
const leds = [[255, 30, 20], [255, 190, 0], [0, 200, 50], [90, 200, 255], [20, 60, 255], [153, 64, 255], [255, 170, 80]];
const PURPLE = leds[5];
const zones = ["Five bays", "Star bay", "Roof by the star", "Roof back edge"];
const counts = [6, 4, 6, 6];
const offsets = [0, 6, 10, 16];
const FX = {
None: ["Steady", "Keeps one colour lit.", "c"], "Door colours": ["Door colours", "Matches the five numbered doors.", "c"],
"Rainbow, slow": ["Slow rainbow", "Takes longer to roll through the colours.", "c"], Breathe: ["Breathe", "Gently brightens and fades.", "c"],
Ocean: ["Ocean", "Rolls slow blue and green waves.", "c"], "Colour fade": ["Colour fade", "Fades from colour to colour.", "c"],
Aurora: ["Aurora", "Drifts green and purple.", "c"],
Rainbow: ["Rainbow", "Rolls through the colours.", "l"], "Running light": ["Running light", "Sends one bright spot along the strip.", "l"],
Party: ["Party", "Changes between bright colours.", "l"], "Traffic light": ["Traffic light", "Steps through red, yellow and green.", "l"],
Police: ["Police", "Flashes red and blue.", "l"], Fire: ["Fire", "Flickers red, orange and yellow.", "l"],
"Race start": ["Race start", "Counts down in red, then goes green.", "l"],
Twinkle: ["Twinkle", "Lights little spots in turn.", "y"], Fireworks: ["Fireworks", "Spreads a burst of light from one spot.", "y"],
Scanner: ["Scanner", "Sweeps a light from end to end and back.", "y"], "Colour wipe": ["Colour wipe", "Fills the strip from one end.", "y"],
Candle: ["Candle", "Flickers like a small flame.", "y"], Comet: ["Comet", "A bright head with a fading tail.", "y"],
Sparkle: ["Sparkle", "Flashes tiny bright points.", "y"], Heartbeat: ["Heartbeat", "Beats twice, then rests.", "y"],
Theatre: ["Theatre", "Chases like a cinema sign.", "y"], Bounce: ["Bounce", "Bounces a light from end to end.", "y"]
};
const GROUPS = { c: "Calm", l: "Lively", y: "Uses your colour", m: "More" };
const fxLabel = n => n === TOGETHER ? "Playing together" : FX[n] ? FX[n][0] : n;
const moodLabel = o => o.replace(/ \(.*\)$/, "");
const tracks = [["Beep", "Two short beeps.", "Test: beep"], ["Tune", "A short melody.", "Test: tune"],
["Music", "The first song in the song pack.", "Test: music"]];
const SHOW_MS = 30000;

// ---- live state: only what Parker reported on this connection
const S = new Map();
const get = id => S.get(id);
const has = id => S.has(id);
const isOn = id => { const j = get(id); return !!j && (j.value === true || j.state === "ON"); };
const num = id => { const j = get(id); const n = j ? parseFloat(j.value) : NaN; return Number.isFinite(n) ? n : null; };
const range = id => { const j = get(id) || {};
return { min: parseFloat(j.min_value), max: parseFloat(j.max_value), step: parseFloat(j.step) }; };
function strip(k) {
const j = get(STRIPS[k]);
if (!j) return null;
const c = j.color || {};
return { on: j.state === "ON" || j.value === "ON", b: M.round((j.brightness ?? 255) / 2.55),
rgb: [c.r ?? 255, c.g ?? 255, c.b ?? 255], effect: j.effect || "None",
effects: (j.effects || ["None"]).filter(n => n !== "None") };
}
function nearestPaint(rgb) {
let best = -1, d = 1e9;
leds.forEach((l, i) => { const e = M.hypot(l[0] - rgb[0], l[1] - rgb[1], l[2] - rgb[2]); if (e < d) { d = e; best = i; } });
return d < 70 ? best : -1;
}
function scene() {
const j = get(SCENE), opts = j?.option || [];
if (!opts.some(o => o !== "Off")) return null;
const joined = [0, 1, 2, 3].filter(k => { const s = strip(k); return s && s.on && s.effect === TOGETHER; }).length;
return { opts, value: j.value, joined, playing: j.value !== "Off" && joined > 0 };
}
const txt = id => { const j = get(id); return j ? String(j.value ?? j.state ?? "") : null; };
const tracks2 = () => { const o = get(TRACK)?.option || []; return o.length ? o : null; };
const splitTitle = t => { const i = t.indexOf(": "); return i < 0 ? ["", t] : [t.slice(0, i), t.slice(i + 2)]; };

// ---- page state
let fake = null;
let page = "Play", link = "waiting", everLive = false, zone = 0, edit = null, returnTo = "";
let busy = {};
let saving = null;
let showFrom = 0, showByPage = 0, showWasOn = false;
let runFrom = 0, runWasOn = false, songMine = false, byPage = null;
let swatches = [];
let soundSent = "", test = null, lastHtml = "", lastDrive = "", dragging = false;
let level = null, peak = null, eyeFrame = "", lastRead = "";
const still = matchMedia("(prefers-reduced-motion: reduce)");
let heardAt = 0, upAt = 0, measuring = 0;
let upd = "", updDrop = false, updOff = 0, updDone = 0, fwBefore = null;
let veh = 0, listenAt = 0, invite = 0, engWas = "", places = null, openWx = false;

// ---- small builders (as in the mockup)
const esc = s => String(s).replace(/[&<>"]/g, c => ({ "&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;" })[c]);
const fmt = (n, unit) => n == null ? "-" : String(n) + (unit ? " " + unit : "");
const pressed = b => `aria-pressed="${!!b}"`;
const key = (id, act, label, attrs = "") => `<button id="${id}" data-act="${act}" ${attrs}>${label}</button>`;
const group = (label, inside, cls = "") => `<div class="${cls}" role="group" aria-label="${label}">${inside}</div>`;
const fold = (id, label, inside) => `<details id="${id}"><summary>${label}</summary><div class="foldBody">${inside}</div></details>`;
const boostWord = (id, v) => id === "volume" && v > 100 ? " boost" : "";
function slider(id, label, n, r = { min: 0, max: 100, step: 1 }, unit = "%") {
const ok = n != null && Number.isFinite(r.min) && Number.isFinite(r.max);
const v = ok ? n : r.min || 0, pct = ok ? M.round((v - r.min) / (r.max - r.min) * 100) : 0;
return `<div class="slider"><label for="${id}">${label}</label><output id="${id}Out" for="${id}">${ok ? v + unit + boostWord(id, v) : "-"}</output>
<input id="${id}" data-range="${id}" data-unit="${unit}" type="range" min="${r.min}" max="${r.max}" step="${r.step || 1}" value="${v}" style="--pct:${pct}%"${ok ? "" : " disabled"}>${id === "volume" && r.max > 100 ? `<small class="note">Above 100% is the boost: louder than the sounds were made for.</small>` : ""}</div>`;
}

const pt = (u, v, z) => [+(146 + u - .56 * v).toFixed(2), +(90 + .18 * u + .52 * v - z).toFixed(2)];
const xyz = a => a.map(p => pt(...p).join(",")).join(" ");
const face = (a, c) => `<polygon points="${xyz(a)}" fill="${c}" stroke-linejoin="round"/>`;
const wire = (a, c, w) => `<polyline points="${xyz(a)}" fill="none" stroke="${c}" stroke-width="${w}" stroke-linejoin="round" stroke-linecap="round"/>`;
const plane = (u, v, z, w, d, c) => face([[u, v, z], [u + w, v, z], [u + w, v + d, z], [u, v + d, z]], c);
const front = (u, v, z, w, h, c) => face([[u, v, z], [u + w, v, z], [u + w, v, z - h], [u, v, z - h]], c);
const side = (u, v, z, d, h, c) => face([[u, v, z], [u, v + d, z], [u, v + d, z - h], [u, v, z - h]], c);
const star = `<path d="M0 -12 3.4 -4 12 -3.5 5.3 2.4 7.3 11 0 6.4 -7.3 11 -5.3 2.4 -12 -3.5 -3.4 -4Z" fill="white"/>`;

const digits = t => `<text x="9.5" y="12.8" text-anchor="middle" font-size="${t.length > 2 ? 7.5 : 9.5}" font-weight="800" font-family="system-ui,sans-serif">${esc(t)}</text>`;
const eyeNo = (o, i) => o === "Clock" ? 18 : o === "Weather" ? 19 : i;
function eyes(m, side, phase = 0) {
const dot = (x, y, w, h, r) => `<rect x="${x}" y="${y}" width="${w}" height="${h}" rx="${r}"/>`;
const path = d => `<path d="${d}"/>`;
if (m > 11) {
const c = (x, y, r) => `<circle cx="${x}" cy="${y}" r="${r}"/>`;
switch (m) {
case 12: return side ? "" : dot(3, 8, 13, 5, 2) + dot(6, 5, 7, 4, 2) + c(6, 14, 2) + c(13, 14, 2);
case 13: return side ? path("M9.5 4l1.6 3.4 3.7.4-2.8 2.5.8 3.7-3.3-1.9-3.3 1.9.8-3.7-2.8-2.5 3.7-.4z") : path("M12 3a6 6 0 1 0 3 11a5 5 0 1 1-3-11z");
case 14: return path("M9.5 3c3 0 4.5 2.5 4.5 6v3h1.5v2h-12v-2H5V9c0-3.500 1.500-6 4.500-6z") + c(9.5, 15.5, 1.2);
case 15: return c(5, 5, 1.5) + c(13, 8, 1.5) + c(8, 12, 1.5) + dot(2, 15, 15, 2, 1);
case 16: return dot(2, 3, 15, 2, 1) + dot(4, 5, 2, 10, 1) + dot(8.5, 5, 2, 8, 1) + dot(13, 5, 2, 6, 1);
case 18: return digits((/(\d+):(\d+)/.exec(txt(GTIME)) || [0, "--", "--"])[side + 1]);
case 19: return side ? digits((/(-?\d+) C\b/.exec(txt(WNOW)) || [0, "--"])[1] + "°") : path("M5 14h9a3.5 3.5 0 0 0 0-7 4.5 4.5 0 0 0-8.6 1.2A3 3 0 0 0 5 14z");
default: return c(side ? 6 : 12, 11, 4);
}
}
switch (m) {
case 1: return dot(5, 4, 4, 8, 2) + dot(11, 7, 3, 5, 1);
case 2: return dot(phase % 2 ? 3 : 10, 5, 6, 9, 3);
case 3: return path("M2 12Q8 0 15 11L13 13Q8 7 4 14Z");
case 4: return side ? dot(3, 10, 12, 3, 1.5) : dot(5, 4, 7, 10, 3);
case 5: return `<circle cx="9" cy="9" r="6" fill="none" stroke="currentColor" stroke-width="2.8"/>`;
case 6: return path("M9 15 3 9C-1 3 5 0 9 5 13 0 19 3 15 9Z");
case 7: return path(side ? "M2 9 15 4Q15 14 7 14Q3 14 2 9Z" : "M2 4 15 9Q13 15 7 14Q2 14 2 4Z");
case 8: return path(side ? "M2 4Q7 9 15 9Q13 14 8 13Q3 12 2 4Z" : "M2 9Q8 9 15 4Q14 12 8 13Q4 14 2 9Z");
case 9: return path("M2 9Q8 12 15 8Q13 15 6 14Q3 13 2 9Z");
case 10: return dot(side ? 2 : 10, 5, 5, 9, 2);
case 11: return `<path d="M2 8C2 1 16 1 16 9S4 17 4 10Q4 5 10 6T9 11" fill="none" stroke="currentColor" stroke-width="2"/>`;
default: return dot(5, 4, 7, 10, 3);
}
}
function pair(m, phase = 0, swap = false) {
return [0, 1].map(s => `<g transform="translate(${s * 23} 0)"><rect width="19" height="18" rx="3" fill="#19253c"/>
<g fill="#f3fbff" color="#f3fbff">${eyes(m, swap ? 1 - s : s, phase)}</g></g>`).join("");
}
const eyeIcon = m => `<svg viewBox="-2 -1 46 20" aria-hidden=true>${pair(m)}</svg>`;
function model() {
const parts = [], put = (...a) => parts.push(...a);
put(`<defs><pattern id="grid" width="18" height="18" patternUnits="userSpaceOnUse"><circle cx="1" cy="1" r=".75" fill="#839de1"/></pattern></defs>
<rect x="17" y="-10" width="405" height="254" fill="url(#grid)"/>
<g fill="none" stroke="#e0e9ff" stroke-width="1.5" opacity=".8"><path d="M17 148 96 75Q102 70 115 73l58 11M322 238l98-93M318 235l100-95"/></g>`);
put(`<g id="shell">`, plane(6, 5, -11, 259, 179, "#91a7d8"), side(258, 0, 0, 180, 4, "#415372"),
front(0, 180, 0, 258, 4, ink), plane(0, 0, 0, 258, 180, "#445574"));
for (let i = 0; i < 6; i++) put(wire([[47 + i * 36, 36, 1], [47 + i * 36, 125, 1]], "#f9f4dc", 1.35));
put(wire([[48, 45, 1], [81, 45, 1], [81, 166, 1], [48, 166, 1], [48, 45, 1]], shell, 1.5));
for (let v = 51; v < 155; v += 11) put(wire([[49, v + 8, 1], [79, v - 5, 1]], shell, 1.25));
put(front(0, 35, 43, 231, 43, "#efe6c9"), side(46, 34, 43, 146, 43, "#d4cbb2"));
put(`<g class="position">`);
for (let i = 0; i < 5; i++) {
const u = 47 + 36 * i;
put(front(u, 35, 39, 35, 39, "#26344b"),
`<g transform="translate(${pt(u, 36, 39)})"><g class="doorLeaf" style="--delay:${i * 85}ms">
<rect width="34.5" height="38.5" rx="1" fill="${paints[i]}" stroke="#293754" stroke-opacity=".35"/>
<text x="17" y="27" text-anchor="middle" fill="white" stroke="#25354a" stroke-opacity=".30" stroke-width="1.5"
paint-order="stroke" font-family="system-ui,sans-serif" font-weight="850" font-size="26">${i + 1}</text></g></g>`);
}
put(side(46, 67, 40, 90, 39, "#252f45"),
`<g transform="translate(${pt(46, 156, 40)})"><g class="gateLeaf">
<rect width="88" height="39" rx="1" fill="${paints[5]}" stroke="#58398a" stroke-width="1.3"/>
<g transform="translate(44 20)">${star}</g></g></g>`);
put(`</g>`, plane(0, 0, 43, 258, 35, "#576781"), plane(0, 34, 43, 46, 146, "#576781"),
front(0, 180, 43, 46, 43, shell), front(0, 180, 39, 46, 3, ink), side(258, 0, 43, 34, 43, "#bdbba9"));
put(wire([[6, 161, 44], [38, 161, 44], [38, 42, 44]], shell, 1.2),
wire([[68, 6, 44], [68, 23, 44], [198, 23, 44], [198, 6, 44]], shell, 1.3),
wire([[134, 23, 44], [134, 12, 44]], shell, 1.3));
put(face([[227, 34, 43], [258, 34, 43], [258, 180, 1], [227, 180, 1]], "#73839a"),
face([[258, 34, 43], [258, 180, 1], [258, 180, 0], [258, 34, 0]], "#b6b5a9"),
wire([[228, 35, 44], [228, 179, 2]], shell, 3), wire([[258, 34, 45], [258, 180, 3]], shell, 4));
for (let v = 4; v < 180; v += 23) put(wire([[0, v, 43], [0, v, 48]], shell, 3));
for (let u = 4; u < 258; u += 26) put(wire([[u, 2, 43], [u, 2, 48]], shell, 3));
put(wire([[0, 179, 48], [0, 2, 48], [257, 2, 48]], shell, 4),
wire([[45, 179, 46], [45, 34, 46], [226, 34, 46]], shell, 4));
const lights = [
j => [[49 + j * 29.8, 35, 42], [70 + j * 29.8, 35, 42]],
j => [[46.4, 71 + j * 21, 40.5], [46.4, 82 + j * 21, 40.5]],
j => [[0, 24 + j * 25, 48], [0, 37 + j * 25, 48]],
j => [[68 + j * 28, 2, 48], [85 + j * 28, 2, 48]]
];
for (let k = 0; k < 4; k++) {
for (let j = 0; j < counts[k]; j++) {
const a = lights[k](j);
put(wire(a, "#788396", 3.7), `<g class="lamp" id="lamp${k}_${j}" fill="none" stroke-linecap="round">
<polyline points="${xyz(a)}" stroke="currentColor" stroke-width="7" opacity=".30"/>
<polyline points="${xyz(a)}" stroke="currentColor" stroke-width="3.1"/></g>`);
}
}
put(`<g transform="translate(${pt(108, 1, 46)}) matrix(1 .18 0 1 0 0)">
<path d="M0 0v-19q0-9 10-9h51q10 0 10 9V0" fill="none" stroke="#bdbba9" stroke-width="8"/>
<path d="M-2 0v-20q0-9 10-9h51q10 0 10 9V0" fill="none" stroke="${shell}" stroke-width="7"/></g>`,
`<g transform="translate(${pt(8, 7, 80)}) matrix(1 .18 0 1 0 0)">
<path d="M8 20v16m28-16v16" stroke="#35435a" stroke-width="4"/>
<rect x="-4" y="-3" width="50" height="24" rx="4" fill="#45536c" stroke="#28354b" stroke-width="1.5"/>
<g id="billEyes"></g></g></g>`);
$("model").innerHTML = parts.join("");
}

// ---- sections
const showRunning = (now = Date.now()) => has(SHOW) ? isOn(SHOW) : showByPage > now;
function playDrive() {
const bars = paints.slice(0, 5).map(c => `<i style="background:${c}"></i>`).join("");
return `<div class="keys">${key("gate", "gate", `<span class="starKey" aria-hidden=true>★</span><span id="gateLabel"></span>`)}
${key("five", "five", `<span class="bars" aria-hidden=true>${bars}</span><span id="fiveLabel"></span>`)}</div>` +
fold("both", "Move both", `<div class="two">${key("openBoth", "openBoth", "Open both")}${key("closeBoth", "closeBoth", "Close both")}</div>`);
}
function player(now = Date.now()) {
if (isOn(SHOW)) return "show";
if (isOn(PLAYING)) return "song";
if (!has(SHOW) && !has(PLAYING) && byPage && byPage.until > now) return byPage.kind;
return "";
}
const titleHtml = t => { const [who, what] = splitTitle(t); return `${who ? `<small>${esc(who)}</small>` : ""}<b>${esc(what)}</b>`; };
function musicPlate(list) {
const run = player(), cur = get(TRACK).value;
const top = h => `<div class="showTop"><span class="speakerDots" aria-hidden=true></span><h2>${h}</h2><span id="clock"></span></div>`;
if (run) {
const named = run === "show" || songMine || byPage;
return `<div class="showPlate music running">${top(run === "show" ? "Show running" : named ? "Song playing" : "Sound playing")}
<div class="nowPlaying">${named ? titleHtml(cur) : "<b>A sound from Parker</b>"}</div>
<div class="timetrack" aria-hidden=true><i></i></div>${key("stop", "stop", "<span class=\"stopMark\" aria-hidden=true></span>Stop")}</div>`;
}
const rows = list.map((t, i) => key("pick" + i, "pick", `<span class="no">${String(i + 1).padStart(2, "0")}</span><span>${titleHtml(t)}</span>`,
`data-v="${esc(t)}" ${pressed(t === cur)}`)).join("");
return `<div class="showPlate music">${top("Music show")}
${fold("trackFold", `<span class="nowPlaying">${list.includes(cur) ? titleHtml(cur) : "<b>Pick a track</b>"}</span>`, group("Tracks", rows, "tracklist"))}
${key("show", "playShow", "Play show", list.includes(cur) ? "" : "disabled")}
<div class="songRow"><p>Doors and star gate move. Keep fingers clear.</p>${key("song", "song", "Just the song", list.includes(cur) ? "" : "disabled")}</div>
${has("button/Music: play light show") ? `<div class="songRow"><p>Lights and screens only. No motor moves while it plays.</p>${key("lightShow", "lightShow", "Light show", list.includes(cur) ? "" : "disabled")}</div>` : ""}</div>`;
}
function play() {
const list = tracks2();
return gameBar() + `<div class="railRow"><h2>All lights</h2>${group("All lights", key("allOn", "allOn", "On") + key("allOff", "allOff", "Off"), "split")}</div>
${list ? musicPlate(list) : `<div class="showPlate"><div class="showTop"><span class="speakerDots" aria-hidden=true></span><h2>Music show</h2><span id="clock"></span></div>
<p>30 seconds of music, lights and movement.</p>
<div class="timetrack" aria-hidden=true><i id="timebar"></i></div>${key("show", "show", "Start music show")}</div>`}
${slider("volume", "Volume", num(E.vol), range(E.vol))}
${key("night", "night", `<span class="moon" aria-hidden=true>☾</span><span><b>Good night</b><small>Closes everything and turns off the lights.</small></span>`)}` + games(Date.now());
}
const lenses = k => `<span class="lenses" aria-hidden=true>${Array.from({ length: counts[k] }, (_, j) => `<i id="lens${k}_${j}"></i>`).join("")}</span>`;
const sw = (attr, n) => `<span class="sw" ${attr} aria-hidden=true>${"<i></i>".repeat(n)}</span>`;
function effects(list, selected, kind, k) {
const by = { c: [], l: [], y: [], m: [] };
list.filter(n => n !== TOGETHER).forEach(n => by[FX[n]?.[2] || "m"].push(n));
let i = 0, html = FX[selected] ? `<p class="fxNote"><b>${FX[selected][0]}</b> ${FX[selected][1]}</p>` : "";
for (const g of "clym") if (by[g].length) html += `<h4>${GROUPS[g]}${g === "y" ? `<small>${kind === "opening" ? "The bays’ own colour." : "The colour picked above."}</small>` : ""}</h4>` +
group(GROUPS[g], by[g].map(n => key(kind + i++, kind, sw(`data-fx="${esc(n)}" data-k="${k}"`, 6) + `<span>${esc(fxLabel(n))}</span>`,
`data-v="${esc(n)}" ${pressed(n === selected)}`)).join(""), "chips");
return html;
}
function togetherPlate(sc) {
const off = sc.opts.includes("Off"), cur = esc(sc.value);
const state = sc.playing ? `<b>${cur}</b> on ${sc.joined === 4 ? "all four strips" : sc.joined + " of 4 strips"}` :
sc.value !== "Off" ? `<b>${cur}</b> stopped. Each strip was changed by hand.` : "All four strips as one long line.";
return `<div class="togetherPlate"><div class="railRow"><h2>Play together</h2>${off ? key("sceneOff", "scene", "Off", `data-v="Off" ${pressed(!sc.playing)}`) : ""}</div>
<p id="sceneState">${state}</p>${sc.playing && sc.joined < 4 ? `<p class="hint">Pick it again to bring every strip back.</p>` : ""}` +
group("Light scenes", sc.opts.filter(o => o !== "Off").map((o, i) => key("scene" + i, "scene", sw(`data-scene="${esc(o)}"`, 8) + `<span>${esc(o)}</span>`,
`data-v="${esc(o)}" ${pressed(sc.playing && o === sc.value)}`)).join(""), "chips scenes") + `</div>`;
}
function lights() {
const s = strip(zone), sc = scene();
let body = (sc ? togetherPlate(sc) + slider("speed", "Effect speed", num(E.speed), range(E.speed)) : "") +
`<h2>Light strips</h2>` + group("Choose a strip", zones.map((z, k) => key("zone" + k, "zone",
`${lenses(k)}<span>${z}</span>`, `data-n="${k}" ${pressed(k === zone)}`)).join(""), "zones");
if (!s) body += `<div class="stripHead"><h3>${zones[zone]}</h3></div><p class="note">Parker does not report this strip.</p>`;
else {
const steady = s.effect === "None", pick = nearestPaint(s.rgb), joined = s.on && s.effect === TOGETHER;
body += `<div class="stripHead"><h3>${zones[zone]}</h3>${key("power", "power", s.on ? "Strip on" : "Strip off", pressed(s.on))}</div>` +
(joined ? `<p class="joined"><b>Playing together${sc && sc.value !== "Off" ? ": " + esc(sc.value) : ""}</b> Changing this strip takes it out of the scene.</p>` : "") +
slider("bright", "Brightness", s.b, { min: 1, max: 100, step: 1 }) + `<h3>Colour</h3>` +
group("Strip colour", names.map((n, k) => key("paint" + k, "paint", `<i class="swatch ${k === 7 ? "unlit" : ""}" style="--paint:${paints[k] || "#ffffff"}"></i>${n}`,
`data-n="${k}" ${pressed(k === 7 ? !s.on : s.on && steady && pick === k)}`)).join(""), "swatches") +
(s.effects.some(n => n !== TOGETHER) ? fold("stripFx", "Effect <strong>" + esc(fxLabel(s.effect)) + "</strong>", effects(["None", ...s.effects], s.effect, "effect", zone))
: `<p class="note">${zone === 1 ? "The star bay" : "This strip"} holds one colour.</p>`);
}
const o = get(E.opening);
return body + fold("openingSetup", "When the doors open", slider("normal", "Bay brightness", num(E.bayB), range(E.bayB)) +
`<h3>Bay effect</h3>` + (o?.option?.length ? effects(o.option, o.value, "opening", 0) : `<p class="note">Not reported.</p>`)) +
(sc ? "" : slider("speed", "Effect speed", num(E.speed), range(E.speed)));
}
function sound() {
const opts = get(E.eyes)?.option || [], cur = get(E.eyes)?.value;
return voice() + `<div class="soundPlate"><div class="grille" aria-hidden=true></div><div><h2>Speaker</h2><p id="speaker"></p></div></div>` + (tracks2() ? `<h3 class="checks">Songs<small>Sound only. Doors, gate and lights stay as they are.</small></h3>` +
group("Play a song", tracks2().map((t, i) => { const [who, what] = splitTitle(t); return key("songOnly" + i, "songOnly",
`<span class="notePlay" aria-hidden=true>▶</span><span><b>${esc(what)}</b>${who ? `<small>${esc(who)}</small>` : ""}</span>`, `data-v="${esc(t)}"`); }).join(""), "tracks") +
`<h3 class="checks">Sound checks<small>Short test sounds.</small></h3>` : "") +
group("Play a sound", tracks.map((t, i) => key("track" + i, "track", `<span class="notePlay" aria-hidden=true>▶</span><span><b>${t[0]}</b><small>${t[1]}</small></span>`, `data-n="${i}"`)).join(""), "tracks") +
key("quiet", "quiet", "Stop sound") + slider("volume", "Volume", num(E.vol), range(E.vol)) +
`<div class="billboard"><div id="largeEyes"></div><h2>Billboard eyes</h2></div>` +
group("Eye expression", opts.map((m, i) => key("mood" + i, "mood", eyeIcon(eyeNo(m, i)) + `<span>${esc(moodLabel(m))}</span>`, `data-v="${esc(m)}" ${pressed(cur === m)}`)).join(""), "moods") + billboardMore();
}
function motorGroup(list, title) {
return fold("motor" + list[0], title, list.map(i => {
const m = MOTORS[i], isSaving = saving && saving.id === m[2];
const shown = !has(m[2]) ? "Not reported" : isSaving ? "Saving" : m[2] === E.rest ? (isOn(m[2]) ? "On" : "Off") : fmt(get(m[2]).value, m[3]);
return key("setting" + i, "setting", `<span><b>${m[0]}</b><small>${m[1]}</small></span><strong${isSaving ? ' class="saving"' : ""}>${shown} ›</strong>`,
`class="setting" data-n="${i}"${has(m[2]) ? "" : " disabled"}`);
}).join(""));
}
// ---- round 4: garage computer, storage, shows (Workshop), voice (Sound)
const MB = 1048576;
const size = b => b < MB / 10 ? M.round(b / 1024) + " kB" : (b / MB).toFixed(1) + " MB";
const span = s => { const d = s / 86400 | 0, h = s / 3600 % 24 | 0, m = s / 60 % 60 | 0;
return d ? `${d} day${d > 1 ? "s" : ""} ${h} h` : h ? `${h} h ${m} min` : m ? m + " min" : (s | 0) + " s"; };
const STORE = { Program: "#3276cb", Page: "#78cde9", "Voice words": "#8654c8", "Test sounds": "#f6c52e", Songs: "#dd4149", Other: "#8a97ad", Free: "#d3ddef" };
const sw2 = (act, on, label) => key(act, act, on ? "On" : "Off", `role="switch" aria-checked="${on}" aria-labelledby="${label}"`);
function built(fw) {
const m = /^(\S+).*built (\d{4}-\d\d-\d\d) (\d\d:\d\d:\d\d) ?([+-]\d\d)?(\d\d)?/.exec(fw), d = m && new Date(`${m[2]}T${m[3]}${m[4] ? m[4] + ":" + (m[5] || "00") : "Z"}`);
return d && !isNaN(d) ? `Firmware built ${d.toLocaleString("en-GB", { dateStyle: "medium", timeStyle: "short" })} · ESPHome\u00a0${m[1]}` : "Firmware " + fw;
}
function computer() {
const fw = txt(FW), w = num(WIFI), t = num(TEMP), mem = num(MEM), rs = txt(RESTART), bf = num(BIGF), bs = num(BIGS);
const cell = (id, label, v, cls = "") => has(id) ? `<div class="${cls}"><small>${label}</small><b>${v}</b></div>` : "";
const cells = cell(UP, "Running for", `<span id="upTime"></span>`) + cell(TEMP, "Board", t == null ? "-" : M.round(t) + " °C") +
cell(WIFI, "Wi-Fi", w == null ? "-" : `${w >= -55 ? "Strong" : w >= -67 ? "Good" : w >= -75 ? "Weak" : "Very weak"} <small>${M.round(w)} dBm</small>`) +
cell(MEM, "Working memory, built in", mem == null ? "-" : M.round(mem / 1024) + " kB free") +
cell(BIGF, "Working memory, extra", bf == null ? "--" : size(bf) + ` free${bs ? ` <small>of ${size(bs)}</small>` : ""}`) + cell(GTIME, "Parker time", esc(cap(txt(GTIME)))) +
SCREENS.map((id, i) => cell(id, "Screen " + (i + 1), `${isOn(id) ? "Found" : "Not found"} <small>GPIO ${i ? "13, 14" : "8, 9"}</small>`, isOn(id) ? "" : "warn")).join("");
if (!fw && !cells && !rs) return "";
return `<div class="board"><div class="boardTop"><span class="chip" aria-hidden=true></span><div><h2>Parker's computer</h2>${fw ? `<small>${esc(built(fw))}</small>` : ""}</div></div>
${cells ? `<div class="facts">${cells}</div>` : ""}${rs ? `<p class="restart"><small>Last restart</small>${esc(rs)}</p>` : ""}</div>`;
}
function storage() {
const by = {}, parts = [];
let total = 0, used = 0, sum = 0, at = 0, pie = "";
for (const p of (txt(MAP) || "").split(";")) {
const i = p.lastIndexOf("="), k = p.slice(0, i).trim(), v = +p.slice(i + 1);
if (i < 1 || !(v >= 0)) continue;
if (k === "total") total = v; else if (k === "used") used = v;
else { const song = k.startsWith("Track: "), g = song ? "Songs" : STORE[k] && k !== "Free" ? k : "Other";
parts.push([song ? k.slice(7) : k, v, g]); by[g] = (by[g] || 0) + v; sum += v; }
}
if (!total) return "";
if (used - sum > 1024) { parts.push(["Other", used - sum, "Other"]); by.Other = (by.Other || 0) + used - sum; }
used = M.max(used, sum); total = M.max(total, used); by.Free = total - used;
parts.sort((a, b) => b[1] - a[1]);
const legend = Object.keys(STORE).filter(g => by[g] > 0).map(g => {
const f = by[g] / total * 100;
pie += `<circle r="15.915" cx="21" cy="21" stroke="${STORE[g]}" stroke-dasharray="${M.max(f - .5, .4).toFixed(2)} 100" stroke-dashoffset="${(-at).toFixed(2)}"/>`; at += f;
return `<li><i style="--c:${STORE[g]}"></i><span>${g}</span><b>${size(by[g])}</b></li>`; }).join("");
const top = parts[0]?.[1] || 1, pct = M.round(used / total * 100);
return `<div class="store"><div class="railRow"><h2>Storage</h2><small>${size(used)} of ${size(total)} used</small></div>
<div class="pieRow"><svg class="pie" viewBox="0 0 42 42" role="img" aria-label="${pct}% of the space used"><g transform="rotate(-90 21 21)" fill="none" stroke-width="9">${pie}</g>
<text x="21" y="22.5">${pct}%</text><text x="21" y="27.5" class="sub">used</text></svg><ul class="legend">${legend}</ul></div>
${by.Free < total / 20 ? `<p class="warn">Almost full: ${size(by.Free)} free.</p>` : ""}<h3>What uses the most</h3>
<ol class="usage">${parts.map(p => `<li><span>${esc(p[0])}</span><b>${size(p[1])}</b><i style="--w:${(p[1] / top * 100).toFixed(1)}%;--c:${STORE[p[2]]}"></i></li>`).join("")}</ol></div>`;
}
function shows() {
const btn = has("button/" + MEASURE), d = num(DELAY);
if (!has(LSHOW) && !btn && !has(DELAY) && !has(FALLBACK)) return "";
return fold("showsFold", "Shows", (has(LSHOW) ? `<div class="railRow"><span id="lshowLabel"><b>Light show opens doors and gate first</b><small>So the lights inside can be seen.</small></span>${sw2("lshow", isOn(LSHOW), "lshowLabel")}</div>` : "") +
(btn || has(DELAY) ? `<h3>Sound delay</h3><p class="note">Plays five short tones and listens for them: how long the speaker takes to sound. A check only: the shows keep time with the music by themselves. Takes about 8 s.</p>` : "") +
(btn ? key("measure", "measure", measuring ? "Measuring" : "Measure sound delay", measuring ? `disabled aria-busy="true"` : hearing() ? "" : "disabled") : "") +
(btn && !hearing() ? `<p class="note">${micOff() ? MIC_OFF : micStatus()}</p>` : "") +
(has(DELAY) ? `<div class="sensorLine">Measured <b>${d == null || d < 0 ? "Not yet, or not heard" : M.round(d) + " ms"}</b></div>` : "") +
(has(FALLBACK) ? `<div class="sensorLine">Kept value <b>${fmt(num(FALLBACK), "ms")}</b></div>` : ""));
}
function voice() {
if (![VOICE, WORDS, HEARD, MICSW].some(has)) return "";
const on = !has(VOICE) || isOn(VOICE), ear = on && isOn(E.listen) && !micOff();
const words = (txt(WORDS) || "").split("|").map(p => { const i = p.indexOf("="); return i < 0 ? [p.trim(), ""] : [p.slice(0, i).trim(), p.slice(i + 1).trim()]; }).filter(w => w[0]);
return `<div class="voicePlate">
${has(MICSW) ? swRow("micsw", isOn(MICSW), micStatus(), micOff() ? unlocked() ? "Workshop unlocked. You can turn it on now." :
"Turning it on needs approval at the garage. " + LOCKED : "Anyone can switch it off. This stops recording and listening.") : ""}
${isOn(SAVEFAIL) ? `<p class="warn" role="alert">Could not save this setting. The microphone may come back on after a restart.</p>${key("micRetry", "micRetry", "Save microphone off again")}` : ""}
${has(VOICE) ? swRow("voice", on, "Voice commands", on ? "Listen for the words below when the microphone is on." : "To enable, unlock the workshop and turn on the microphone.") : ""}
${has(VOICE) ? `<p class="ear${ear ? " live" : ""}">${micOff() ? "Microphone is off." : !on ? "Voice commands are off." : !has(E.listen) ? "It ignores words during play." : ear ? "Listening now." :
player() ? "Paused while music or a show plays." : "Waiting for the word listener."}</p>` : ""}${has(HEARD) ? `<p class="heard">Last heard <b id="heard"></b></p>` : ""}</div>` +
(words.length ? `<h3 class="checks">Words it knows<small>Say one clearly, in English, from about a metre away.</small></h3><ul class="words">${words.map(w => `<li><b>Say “${esc(w[0])}”</b><small>${esc(w[1])}</small></li>`).join("")}</ul>` : "");
}
function workshop() {
const c = range(E.count), w = range(E.wait);
return `<div class="lockPlate" role="status"><h2>${unlocked() ? "Workshop unlocked" : "Workshop locked"}</h2>
<p>${unlocked() ? "Anyone on this network can now change protected settings or send songs. Firmware updates also need the code under OPEN on the eyes or in the USB serial log. Restart to lock now." :
"Hold both pads together for 5 seconds to unlock for 10 minutes. Wi-Fi updates, song uploads, motor settings, repeat tests, weather location and turning on the microphone need this approval."}</p>
${has(PACK) ? swRow("acceptPack", isOn(PACK), "Songs: accept a new pack", "Accept one transfer while unlocked. Use the song sender on your computer.") : ""}
${DEMO ? key("demoPads", "demoPads", unlocked() ? "Simulate locking" : "Simulate a two-pad hold") : ""}</div>` +
computer() + storage() +
shows() + wxPlace() + tzPlace() + `<div class="micPlate"><div class="railRow"><h2>Microphone</h2><span class="micSlots" aria-hidden=true>ııı</span></div>
<div class="meter" aria-hidden=true><i id="levelBar"></i><b id="peakMark"></b></div>
<div class="meterRead"><span>Level <b id="level"></b></span><span>Peak <b id="peak"></b></span></div><p class="note">${micStatus()} See Sound to change it.</p></div>
${has(E.listen) ? `<div class="sensorLine">Listening for words <b id="listen"></b></div>` : ""}
<div class="pads"><div><i class="padIcon" aria-hidden=true>▲</i>Door pad<b id="padD"></b></div><div><i class="padIcon" aria-hidden=true>★</i>Star pad<b id="padG"></b></div></div>
${key("assign", "assign", `First screen is the left eye <b>${isOn(E.left) ? "On" : "Off"}</b>`, pressed(isOn(E.left)) + (has(E.left) ? "" : " disabled"))}
${fold("cycleBox", "Door test", `<div class="testInputs"><label>Cycles to run<input id="count" type="number" step="${c.step || 1}" min="${c.min}" max="${c.max}" required value="${num(E.count) ?? ""}"></label>
<label>Wait between moves (s)<input id="wait" type="number" step="${w.step || "any"}" min="${w.min}" max="${w.max}" required value="${num(E.wait) ?? ""}"></label></div>
<div class="sensorLine">Cycles done <b id="done"></b></div>
<div class="two">${key("testReview", "testReview", "Review door test")}${key("testStop", "testStop", "Stop door test")}</div>`)}
<h2 class="motorTitle">Motor settings</h2>${motorGroup([0, 1, 2, 3, 4, 11, 5, 6], "Five doors motor")}${motorGroup([7, 8, 9, 10], "Star gate motor")}`;
}
// ---- round 5: games, clock and weather, weather place
const cap = s => s ? s[0].toUpperCase() + s.slice(1) : "";
const circ = (x, y, r) => `M${x - r} ${y}a${r} ${r} 0 1 0 ${2 * r} 0a${r} ${r} 0 1 0 ${-2 * r} 0`;
const ico = d => `<svg class="ico" viewBox="0 0 24 24" aria-hidden=true><path d="${d}"/></svg>`;
const PLACES = [["Bakery", "flour", "the bakery"], ["Market", "apple", "the market"], ["Park", "ball", "the park"], ["Lake", "duck", "the lake"], ["Station", "suitcase", "the railway station"]];
const PARCEL = ["M8 8h8l3 12H5zM8 8 7 4.5h10L16 8M9.5 14h5", "M12 8C9 6 5 7 5 12s3 8 5 8c1 0 1.5-1 2-1s1 1 2 1c2 0 5-3 5-8s-4-6-7-4zm0 0c0-2 1-4 3-5",
circ(12, 12, 8) + "M4 12h16M12 4c-3.5 4-3.5 12 0 16", circ(15.5, 7, 3) + "M18.5 7H21M4 12c3 1 6 1 9-.5l2-.5c3 0 5 2 5 4 0 3-3 5-8 5s-8-3-8-8z",
"M4 9h16v10H4zM9 9V6h6v3M4 13h16"];
const CAR = "M3 15.5V12l3.5-4h8l4 4H21v3.5" + circ(7, 16, 2) + circ(17, 16, 2), HOUSE = "M3 11l9-7 9 7v10H3z";
const VEH = [["My car", "Engine: my car", CAR], ["Big lorry", "Engine: big lorry", "M2 5h12v10H2zm12 4h4l3 3v3h-7" + circ(6, 17, 2) + circ(17, 17, 2)],
["Tiny scooter", "Engine: tiny scooter", circ(6, 17, 2.5) + circ(18, 17, 2.5) + "M6 17h9l2.5-11H14m3.5 0H21"]];
const tint = i => `style="--c:${paints[i]};--t:${i % 2 ? ink : "#fff"}"`;
const padArt = star => `<div class="padArt"><svg viewBox="0 0 80 40" aria-hidden=true><path class="wall" d="M2 38V22h30v16zm30 0V3h46v35z"/>
<g${star ? "" : " class=on"} transform="translate(45 20) scale(1.5)"><circle r="5.5"/><path d="M0-3 2.8 2.2h-5.6z"/></g>
<g${star ? " class=on" : ""} transform="translate(65 20) scale(1.5)"><circle r="5.5"/><text y="3" font-size="8" text-anchor="middle">★</text></g></svg>
<span>or tap the ${star ? "star" : "door"} pad on the back</span></div>`;
const swRow = (act, on, label, sub) => `<div class="railRow"><span id="${act}L"><b>${label}</b><small>${sub}</small></span>${sw2(act, on, act + "L")}</div>`;
const GAMES = { animals: "Animals", engine: "Borrow my engine", "last car home": "Last car home", delivery: "Deliveries", count: "Counting the doors", clock: "The clock act", weather: "The weather" };
function gameBar() {
const g = txt(GAME), o = get(E.eyes)?.value, say = { engine: ESTATE, "last car home": LSTAGE, delivery: DSTATE, count: DSTATE }[g];
if (!GAMES[g] || cap(g) === o) return "";
return `<div class="showPlate music running gameBar"><div class="showTop"><span class="speakerDots" aria-hidden=true></span><h2>Game running</h2></div>
<div class="nowPlaying"><b>${g === "animals" && fruits() ? "Animals and fruits" : GAMES[g]}</b>${g === "animals" ? `<small>${txt(AST) === "guess" ? "Who is it?" : thing(txt(AST)) >= 0 ? nameOf(thing(txt(AST))) : "Waiting for a tap"}</small>` : say && txt(say) ? `<small>${esc(cap(txt(say)))}</small>` : ""}</div>${key("gameStop", "gameStop", `<span class="stopMark" aria-hidden=true></span>Stop`)}<p>Ends it at once. Nothing moves.</p></div>`;
}
function deliveries() {
const st = txt(DSTATE);
if (st == null) return "";
const m = /door (\d) (called|delivered)/.exec(st), c = +(/count (\d)/.exec(st) || [0, 0])[1], n = m ? m[1] - 1 : -1, call = m?.[2] === "called", p = PLACES[n];
const dots = `<span class="dots" aria-hidden=true>${PLACES.map((_, i) => `<i ${tint(i)}${i < c ? " class=on" : ""}></i>`).join("")}</span>`;
return `<div class="game"><div class="gameHead">${ico(PARCEL[4])}<h3>Deliveries</h3></div>
<p class="gameSay">${!m ? "Pick a parcel. Parker calls it out and lights that door." : call ? `Take the ${p[1]} to ${p[2]}, door ${n + 1}.` : `Delivered. The ${p[1]} is at ${p[2]}.`}</p>` +
group("Deliver a parcel", PLACES.map((q, i) => key("door" + i, "deliver", `<span class="leaf">${i + 1}</span>${ico(PARCEL[i])}<b>${q[0]}</b><small>${q[1]}</small>`,
`data-n="${i + 1}" ${tint(i)} ${pressed(n === i)}${n === i && !call ? " data-done" : ""}`)).join(""), "tiles") +
(fiveOpen() ? "" : `<p class="note">The doors are closed: a delivery or Count opens them first. Keep fingers clear.</p>`) +
(call ? `<div class="padRow">${key("delivered", "delivered", "Delivered")}${padArt(0)}</div>` : "") +
`<div class="countRow">${c ? `<span class="numeral" ${tint(c - 1)}>${c}</span>` : ""}<div>${dots}<small>${c ? `Stop ${c}: ${PLACES[c - 1][2]}` : "Count the doors, one stop at a time."}</small></div>
${key("countBtn", "count", c ? c < 5 ? "Next" : "Finish" : "Count")}</div>${c ? padArt(0) : ""}</div>`;
}
function engine(now) {
const st = txt(ESTATE);
if (st == null) return "";
const rec = /ready|listen|saving/.test(st), take = /saved|playing|kept/.test(st), play = st === "playing";
const say = { empty: "No engine yet. Press Record, then make an engine noise.", "get ready": "Get ready.", listening: "Listening. Make the engine noise now.",
saving: "Saving.", saved: "Saved. Pick who drives it.", playing: `Playing as ${VEH[veh][0].toLowerCase()}.` }[st] || cap(st) + ".";
return `<div class="game"><div class="gameHead">${ico(CAR)}<h3>Borrow my engine</h3></div><p class="gameSay" id="engSay">${!hearing() && !take ? micStatus() : say}</p>
${key("record", "record", `<span class="recDot" aria-hidden=true></span>${rec ? cap(st) : take ? "Record again" : "Record"}`, rec || !hearing() ? "disabled" : "")}` +
(micOff() ? `<p class="note">${take ? "Microphone is off. " : ""}Unlock the workshop and switch the microphone on under Sound to record.</p>` : "") +
(rec ? `<div class="loudRow"><div class="loud" aria-hidden=true><i id="loudBar"></i></div><span class="nuts" id="nuts" aria-hidden=true>${"<i></i>".repeat(4)}</span><b id="secs"></b></div>` : "") +
(play ? `<div class="road" aria-hidden=true><span>${ico(VEH[veh][2])}</span></div>` : "") +
group("Who drives it", VEH.map((v, i) => key("veh" + i, "veh", `${ico(v[2])}${v[0]}`, `data-n="${i}" ${pressed(play && veh === i)}${take ? "" : " disabled"}`)).join(""), "vehicles") +
key("again", "again", "Again", take ? "" : "disabled") + (take && !play && invite > now ? padArt(1) : "") +
`<p class="note">The recording is forgotten when Parker restarts.</p></div>`;
}
const STAGES = [["opening doors", "Doors", "Opening the five doors first."], ["warning", "Lights", "Lights going down to door 3’s green light."],
["waiting", "Wait", "Waiting for the last car. After 10 minutes it fades out, nothing moves."], ["going home", "Home", "Closing up softly. Good night."]];
function lastCar() {
const st = txt(LSTAGE);
if (st == null) return "";
const i = STAGES.findIndex(s => s[0] === st);
return `<div class="game"><div class="gameHead">${ico(HOUSE)}<h3>Last car home</h3></div>` + (i < 0 ?
`<p class="gameSay">Lights go down to door 3’s green light, then the screens wait for the last car.</p>
${key("lastStart", "lastStart", fiveOpen() ? "Start" : "Open doors and start")}<p class="note">${fiveOpen() ? "" : "The five doors open first. "}At the end, doors and star gate close softly. Keep fingers clear.</p>` :
`<ol class="stages">${STAGES.map((s, k) => `<li${k < i ? " class=past" : k === i ? " class=now" : ""}>${s[1]}</li>`).join("")}</ol><p class="gameSay">${STAGES[i][2]}</p>` +
(i > 1 ? `<div class="lane${i > 2 ? " in" : ""}" aria-hidden=true><span class="car">${ico(CAR)}</span><span class="house">${ico(HOUSE)}<b>3</b></span></div>` : "") +
(i < 3 ? `<div class="padRow">${key("home", "home", "Home")}${padArt(0)}</div><p class="note">Doors and star gate will close. Keep fingers clear.</p>` : "")) +
(has(LSLEEP) ? swRow("sleep", isOn(LSLEEP), "Say “Sleep tight”", "Once, as the eyes close.") : "") + `</div>`;
}
// ---- animals and fruits, and their picture page at #pictures (#kids still opens it, for old bookmarks)
// Things: key, name, picture, light "r g b", accent on every third LED ("0 0 0" = off).
const AST = "text_sensor/Animal: state";
const THINGS = [["cow", "The cow", "🐄", "255 255 255", "0 0 0"], ["chicken", "The chicken", "🐔", "255 90 10", "255 255 255"], ["pig", "The pig", "🐖", "255 70 130"],
["dinosaur", "The dinosaur", "🦖", "0 200 50"], ["dog", "The dog", "🐕", "200 80 10"], ["cat", "The cat", "🐈", "255 130 0"],
["duck", "The duck", "🦆", "255 200 0"], ["horse", "The horse", "🐎", "160 50 5"], ["sheep", "The sheep", "🐑", "255 235 200"],
["rabbit", "The rabbit", "🐇", "255 255 255"], ["goat", "The goat", "🐐", "210 170 110"], ["frog", "The frog", "🐸", "110 255 0"],
["apple", "The apple", "🍎", "255 0 0"], ["banana", "The banana", "🍌", "255 200 0"], ["orange", "The orange", "🍊", "255 110 0"],
["strawberry", "The strawberry", "🍓", "255 0 40", "0 220 0"], ["grapes", "The grapes", "🍇", "150 0 255"], ["pear", "The pear", "🍐", "170 230 20"],
["watermelon", "The watermelon", "🍉", "0 200 40", "255 0 50"], ["lemon", "The lemon", "🍋", "255 255 30"], ["cherry", "The cherry", "🍒", "220 0 20", "0 160 0"],
["pineapple", "The pineapple", "🍍", "255 170 0", "0 200 0"], ["blueberry", "The blueberry", "🫐", "30 60 255"], ["kiwi", "The kiwi", "🥝", "120 210 20", "140 70 10"],
// The second helping: plum and raspberry have no emoji (always drawn).
["lion", "The lion", "🦁", "255 160 0", "150 60 0"], ["elephant", "The elephant", "🐘", "110 140 190"], ["monkey", "The monkey", "🐒", "180 80 15"],
["bee", "The bee", "🐝", "255 200 0", "0 0 0"], ["owl", "The owl", "🦉", "150 90 40", "255 255 255"], ["fish", "The fish", "🐟", "30 90 255", "255 120 0"],
["peach", "The peach", "🍑", "255 130 80"], ["plum", "The plum", "", "110 0 190"], ["raspberry", "The raspberry", "", "255 0 90", "0 200 0"],
["mango", "The mango", "🥭", "255 150 0", "0 190 0"], ["coconut", "The coconut", "🥥", "150 85 35", "255 255 255"], ["avocado", "The avocado", "🥑", "80 170 30", "130 65 10"]];
// The two shelves: the old twelve, then the new six (a thing's group is no longer its number divided by twelve).
const GRP = [[0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 24, 25, 26, 27, 28, 29], [12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 30, 31, 32, 33, 34, 35]];
const grp = i => +GRP[1].includes(i), btn = i => (grp(i) ? "Fruit: " : "Animal: ") + THINGS[i][0];
// Drawn stand-ins when the phone has no colour picture for one: round 6's animal faces (lines, eye dots, filled parts),
// and fruits as filled shapes ("" = an ink line only).
const FACES = [["M15 14q9-5 18 0l1 13H14zM13 33a11 7 0 1 0 22 0a11 7 0 1 0-22 0M15 14q-5-2-5-8m23 8q5-2 5-8M14 17q-7-1-10 3q5 2 10 1m20-4q7-1 10 3q-5 2-10 1M25 9.5q3 3 0 6", "M19 20h.01M29 20h.01M20 33h.01M28 33h.01"],
["M26 14a10 10 0 1 1-8 16M18 30q-2 8-4 12M35 27q2 8 6 15M19 16q-3-6 2-7q1-5 6-3q3-4 6 1q4 1 2 6M17 19l-9 4 10 2M18 26q-4 6 0 8q3-1 2-7", "M25 21h.01"],
[circ(24, 26, 14) + "M14 16 10 6l10 5m14 5 4-10-10 5M17 30a7 5 0 1 0 14 0a7 5 0 1 0-14 0", "M18 21h.01M30 21h.01M21.5 30h.01M26.5 30h.01"],
["M3 38Q12 30 20 29Q28 28 30 20Q31 10 36 8Q42 7 43 10Q43 13 38 13Q35 14 35 20Q35 28 38 32V41M32 41V36Q25 37 19 36V41M14 41V36.5Q8 37 3 38", "M38 10h.01"],
["M14 18q0-7 10-7t10 7v8q0 12-10 13q-10-1-10-13zM15 14q-7-1-9 6q-1 9 3 11q4 0 5-7m19-10q7-1 9 6q1 9-3 11q-4 0-5-7M24 31v2q-2 3-5 2m5-2q2 3 5 2", "M19 22h.01M29 22h.01", "M20.5 27.5h7L24 31z"],
["M11 21 12 7l8 6h8l8-6 1 14q0 16-13 16T11 21zM5 27l9 2m-9 4 9-1m29-5-9 2m9 4-9-1m-10-2q-2 3-4 2m4-2q2 3 4 2", "M18 23h.01M30 23h.01", "M22 27.5h4L24 30z"],
[circ(28, 19, 10) + "M19 21H8q-4 0-4 3t4 3h13M22 29q-6 3-6 9q0 5 8 5h15q4-6 0-11q-4 3-8-2", "M30 16h.01"],
["M38 44q2-18-6-30l-1-8-4 6Q16 18 9 28q-2 5 3 6q4 1 8-2l5-3q1 7-1 15M33 15l5-3m-3 8 5-2m-3 8 5-1m-3 8h5", "M22 22h.01", circ(12.5, 29.5, .7)],
["M13 22q-5-6 1-9q0-6 7-5q3-4 6 0q7-1 7 5q6 3 1 9M17 20q7-3 14 0l-2 15q-5 6-10 0zM17 23q-6-1-9 2q4 2 9 1m14-3q6-1 9 2q-4 2-9 1M22 33h4", "M21 26h.01M27 26h.01"],
[circ(24, 31, 11) + "M19 21Q14 5 18 3t5 18m3 0q2-16 7-17q3 2-1 8l-3 9M15 33l-8-1m8 4-7 2m26-5 8-1m-8 4 7 2M24 35v3", "M20 29h.01M28 29h.01", "M22 33h4l-2 2z"],
["M17 14h14l-2 18q-5 6-10 0zM18 14q-5-8 1-11m11 11q5-8-1-11M17 17q-7-1-11 2q5 2 11 1m14-3q7-1 11 2q-5 2-11 1M21 34l3 9 3-9", "M20.5 20h.01M27.5 20h.01M22 29h.01M26 29h.01"],
["M7 32q0-12 17-12t17 12q0 8-17 8T7 32z" + circ(15, 18, 6) + circ(33, 18, 6) + "M13 31q11 6 22 0", "M15 18h.01M33 18h.01M22 27h.01M26 27h.01"],
["M24 8.5Q29.6 4.2 32.3 10.7Q39.2 9.8 38.3 16.8Q44.8 19.4 40.5 25Q44.8 30.6 38.3 33.3Q39.2 40.2 32.3 39.3Q29.6 45.8 24 41.5Q18.4 45.8 15.8 39.3Q8.8 40.2 9.7 33.3Q3.2 30.6 7.5 25Q3.2 19.4 9.7 16.8Q8.8 9.8 15.7 10.7Q18.4 4.2 24 8.5z" + circ(24, 26, 10.5) + "M24 31v1.5q-2 2.5-4.5 1m4.5-1q2 2.5 4.5 1", "M19.5 23h.01M28.5 23h.01", "M21.5 28h5L24 31z"],
["M15 19q0-11 9-11t9 11q0 6-4 9v6q0 5 3 6M15 19q0 6 4 9v7q0 7 6 7q5 0 7-2M15 15q-11-3-12 7 0 9 12 8m18-15q11-3 12 7 0 9-12 8M24 33v4", "M20 21h.01M28 21h.01"],
[circ(9.5, 23, 4.5) + circ(38.5, 23, 4.5) + circ(24, 24, 14) + "M24 17q-4-4-8-1-4 3-1 8-3 8 9 10 12-2 9-10 3-5-1-8-4-3-8 1zM20.5 32q3.5 2 7 0", "M20 22h.01M28 22h.01M22.5 28h.01M25.5 28h.01"],
["M9 29a14 10 0 1 0 28 0a14 10 0 1 0-28 0" + circ(39, 26, 6) + "M9 29H4M19 20q-9-14 1-15 6 1 3 15m3-1q3-13 10-11 4 4-6 12M40 20q0-6 3-8m-6 8q-1-6-4-7", "M17 21q4 8 0 16M25 20q4 9 0 18M41 25h.01"],
["M11 9l5 5q8-3 16 0l5-5 1 15q0 18-14 18T10 24z" + circ(18, 22, 5.5) + circ(30, 22, 5.5) + "M18 36l3 2 3-2 3 2 3-2", "M18 22h.01M30 22h.01", "M22 26h4l-2 4z"],
["M5 25q13-17 29-4l9-7v22l-9-7Q18 42 5 25zM15 19q4 6 0 12M22 16q5-5 10 1M25 23q2 2 0 4m6-4q2 2 0 4", "M11 23h.01"]];
const FRUITS = [[["#e8262b", "M24 16c-5-4-16-3-16 9 0 10 7 17 12 17 2 0 3-1 4-1s2 1 4 1c5 0 12-7 12-17 0-12-11-13-16-9z"], ["#3aa53a", "M25 13q5-7 11-5-3 7-11 5z"], ["", "M24 16q-1-6 2-10"]],
[["#ffd21a", "M9 10q-3 18 10 27t25 1q2-3-1-3-13 3-21-7T13 10q0-3-4 0z"], ["", "M9 10 8 6"]],
[["#ff8a00", circ(24, 27, 15)], ["#3aa53a", "M24 12q4-6 10-4-3 6-10 4z"], ["", "M19 23h.01M29 31h.01M21 34h.01"]],
[["#ee2244", "M24 15c-11 0-17 4-15 12 2 9 11 17 15 17s13-8 15-17c2-8-4-12-15-12z"], ["#2fae3a", "M13 14l7 1 4-7 4 7 7-1-5 6H18z"], ["", "M18 25h.01M24 23h.01M30 25h.01M20 31h.01M28 31h.01M24 37h.01"]],
[["#8a2be2", circ(14, 17, 5.5) + circ(24, 17, 5.5) + circ(34, 17, 5.5) + circ(19, 26, 5.5) + circ(29, 26, 5.5) + circ(24, 35, 5.5)], ["", "M24 11q0-4 3-7"]],
[["#b5e22a", "M24 9c-4 0-5 7-6 11-1 3-8 6-8 13 0 7 7 11 14 11s14-4 14-11c0-7-7-10-8-13-1-4-2-11-6-11z"], ["#3aa53a", "M25 8q5-5 10-2-5 5-10 2z"], ["", "M24 9q0-3 1-5"]],
[["#1fa53a", "M4 18a20 20 0 0 0 40 0z"], ["#ff3355", "M8 18a16 16 0 0 0 32 0z"], ["", "M16 23h.01M24 28h.01M32 23h.01M24 21h.01"]],
[["#ffe82a", "M5 26q3-2 4-5 4-7 15-7t15 7q1 3 4 5-3 2-4 5-4 7-15 7T9 31q-1-3-4-5z"]],
[["", "M15 30q3-14 13-21M33 29q-1-12-5-20"], ["#d8001c", circ(15, 35, 7) + circ(33, 34, 7)], ["#2fae3a", "M28 9q8-4 12 1-6 4-12-1z"]],
[["#ffb000", "M24 18c-8 0-11 7-11 14s4 12 11 12 11-5 11-12-3-14-11-14z"], ["", "M17 26l11 11M21 21l11 11M16 33l7 7M31 26 20 37M27 21 16 32M32 33l-7 7"], ["#2fae3a", "M24 19l-7-12 6 5 1-9 2 9 6-5z"]],
[["#2a4cff", circ(17, 30, 10) + circ(31, 21, 10)], ["", "M28 18l3 3 3-3M14 27l3 3 3-3"]],
[["#8c4a14", circ(24, 25, 17)], ["#7fd323", circ(24, 25, 14)], ["#fff6c8", circ(24, 25, 5)], ["", "M24 15h.01M31 18h.01M34 25h.01M31 32h.01M24 35h.01M17 32h.01M14 25h.01M17 18h.01"]],
[["#ffa27a", "M24 15c-9-5-18 1-17 12 1 9 8 15 17 15s16-6 17-15c1-11-8-17-17-12z"], ["*#ffd9b8", "M14 22q2-5 6-6q-5 4-4 10z"], ["", "M24 16q5 11 0 25M24 15q0-5 2-8"], ["#3aa53a", "M25 11q4-6 11-5-3 7-11 5z"]],
[["#7b1fc4", "M24 13c-11 0-16 8-16 16 0 9 7 14 16 14s16-5 16-14c0-8-5-16-16-16z"], ["*#c28cf2", "M15 24q2-6 7-7q-5 4-5 10z"], ["", "M24 13q-1 9 1 29M24 13q1-5 4-8"], ["#3aa53a", "M27 9q6-5 11-2-5 6-11 2z"]],
[["#ff1f6a", circ(17, 20, 4) + circ(24, 20, 4) + circ(31, 20, 4) + circ(13.5, 26.5, 4) + circ(20.5, 26.5, 4) + circ(27.5, 26.5, 4) + circ(34.5, 26.5, 4) + circ(17, 33, 4) + circ(24, 33, 4) + circ(31, 33, 4) + circ(20.5, 39, 4) + circ(27.5, 39, 4)], ["*#fff9", circ(15.8, 18.8, 1.1) + circ(22.8, 18.8, 1.1) + circ(12.3, 25.3, 1.1) + circ(19.3, 25.3, 1.1) + circ(15.8, 31.8, 1.1)], ["#2fae3a", "M24 17l-9-1 6-3-4-4 6 2 1-5 2 5 6-2-4 4 6 3z"], ["", "M24 9V5"]],
[["#ffb01a", "M11 33c-5-8-1-21 11-24 10-2 18 6 17 17-1 12-12 19-20 15-3-1-6-4-8-8z"], ["*#ff5d3a", "M30 13q8 4 7 14-5-9-11-12z"], ["#2fae3a", "M20 9q-6-6-12-3 5 6 12 3z"], ["", "M21 9q1-3 4-4"]],
[["#8b4a1d", circ(24, 26, 16)], ["", "M13 21l3 2M33 18l2 3M15 32l3-1M31 33l3 2M24 37v3M20 14l2 2"], ["#3b1d08", circ(20, 21, 2) + circ(28, 21, 2) + circ(24, 27, 2)]],
[["#3f7a1a", "M24 5c-6 0-8 8-10 14-3 6-6 9-6 14 0 7 7 10 16 10s16-3 16-10c0-5-3-8-6-14-2-6-4-14-10-14z"], ["#cfe96a", "M24 9c-4 0-6 7-7 12-2 5-5 8-5 12 0 5 5 7 12 7s12-2 12-7c0-4-3-7-5-12-1-5-3-12-7-12z"], ["#8a4a14", circ(24, 30, 6)], ["*#fff6", circ(22, 28, 1.6)]]];
const thing = k => THINGS.findIndex(t => t[0] === k);
const nameOf = i => THINGS[i][1];
const fruits = () => GRP[1].some(i => has("button/" + btn(i)));
// Pictures: the phone's own emoji when it draws it in colour (a plain glyph or a missing-glyph box comes out in the blue fill), centred by its ink box (canvas measure), else the drawing.
const EMO = `"Apple Color Emoji","Segoe UI Emoji","Noto Color Emoji",sans-serif`, HAND = "👇", HI = THINGS.length, GLY = [];
function glyphs() {
const c = D.createElement("canvas"), x = c.getContext("2d", { willReadFrequently: true });
c.width = c.height = 200;
for (const g of [...THINGS.map(t => t[2]), HAND]) {
let ok = false, m = null;
if (!g) { GLY.push(null); continue; }
try {
x.clearRect(0, 0, 200, 200); x.font = "100px " + EMO; x.textBaseline = "alphabetic"; x.fillStyle = "#00f"; x.fillText(g, 50, 140);
const p = x.getImageData(0, 0, 200, 200).data;
for (let i = 0; i < p.length && !ok; i += 12) ok = p[i + 3] > 200 && (p[i] > 60 || p[i + 1] > 60 || p[i + 2] < 180);
m = x.measureText(g);
} catch (e) { ok = false; }
if (!ok) { GLY.push(null); continue; }
const L = m.actualBoundingBoxLeft || 0, R = m.actualBoundingBoxRight || 0, A = m.actualBoundingBoxAscent || 0, Dd = m.actualBoundingBoxDescent || 0;
const fa = m.fontBoundingBoxAscent, base = fa == null ? null : (100 - fa - m.fontBoundingBoxDescent) / 2 + fa;
GLY.push([(m.width - R + L) / 200, base == null || !(A + Dd) ? 0 : (50 - base - (Dd - A) / 2) / 100, A + Dd && L + R ? M.min(1.1, 92 / M.max(L + R, A + Dd)) : 1]);
}
}
const glyph = (n, s) => { const g = GLY[n]; return `<i style="--dx:${g[0].toFixed(3)};--dy:${g[1].toFixed(3)};--s:${g[2].toFixed(3)}">${s}</i>`; };
function drawn(i) {
const j = GRP[grp(i)].indexOf(i);
if (!grp(i)) { const f = FACES[j]; return `<svg class="face" viewBox="0 0 48 48"><path d="${f[0]}"/><path class="eye" d="${f[1]}"/>${f[2] ? `<path class="fill" d="${f[2]}"/>` : ""}</svg>`; }
return `<svg class="fruit" viewBox="0 0 48 48">${FRUITS[j].map(([c, d]) => `<path ${c ? c[0] === "*" ? `class=hi fill="${c.slice(1)}"` : `fill="${c}"` : "class=ln"} d="${d}"/>`).join("")}</svg>`;
}
const pic = (i, cls = "") => `<span class="pic${cls}" aria-hidden=true>${GLY[i] ? glyph(i, THINGS[i][2]) : drawn(i)}</span>`;
function kidsCard() {
if (!has(AST)) return "";
const fr = fruits();
return key("kidsOpen", "kids", `<span class="kidsPics">${(fr ? [0, 2, 6, 3, 12, 13, 15, 16] : [0, 2, 6, 3, 7, 11]).map(i => pic(i)).join("")}</span>
<span><b>${fr ? "Animals and fruits" : "Animals"}</b><small>Opens the picture page: big pictures to tap, and Parker shows each one. To come back, hold the small corner button.</small></span>`, `class="kidsCard"`);
}
// The picture page: a stage (what is on show), a shelf of picture tiles, and two hold-to-use corner controls.
const RING = `<svg class="ring" viewBox="0 0 48 48" aria-hidden=true><circle cx="24" cy="24" r="21" pathLength="100"/></svg>`;
D.body.insertAdjacentHTML("beforeend", `<div id="kids" aria-label="Picture page"><div id="kTop"><button id="kStage"></button>
<div id="kCorner"><button id="kLeave" class="hold" aria-label="Back to the main page: hold 1.5 s">${RING}<svg class="ico" viewBox="0 0 24 24" aria-hidden=true><path d="M14 6l-6 6 6 6"/></svg></button>
<button id="kSound" class="hold" hidden>${RING}<svg class="ico" viewBox="0 0 24 24" aria-hidden=true><path class="spk" d="M4 9.5h4l5-4v13l-5-4H4z"/><path class="on" d="M16 9q2 3 0 6m2.5-8.5q4 5.5 0 11"/><path class="off" d="M16 9.5l5 5m0-5-5 5"/></svg></button></div></div>
<div id="kTabs"></div><div id="kShelf" role="group"></div></div>`);
let kids = false, shelf = 0, wish = null, taps = {}, kFr = false, kGrid = "", kShow = "", kSnd = "", kLast = "", holdT = 0, holdEl = null;
const kState = (now = Date.now()) => { const s = txt(AST); return wish && (wish.until > now || !has(AST)) && s !== wish.st ? wish.st : s; };
const inkOn = c => { const [r, g, b] = c.split(" ").map(Number); return .2126 * r + .7152 * g + .0722 * b > 150 ? ink : "#fff"; };
// A thing shows only if its button exists. Parker sends its ~220 entities over about 15 s (buttons before text sensors),
// so until "Animal: state" has come (or while Parker is out of reach) a shelf keeps a place for every thing it may have:
// a tile for each button seen on this page so far (tappable as soon as it is known), an empty slot for the rest.
const kSeen = new Set(), kBtn = (n, early) => has("button/" + n) ? (kSeen.add(n), 1) : early && kSeen.has(n) ? 1 : 0;
// No guess tile: the page never presses Animal: guess or Fruit: guess.
function kList(g, early) {
const ids = GRP[g], k = ids.map(i => kBtn(btn(i), early));
return early ? ids.slice(0, k.slice(12).some(x => x) ? 18 : 12).map((i, j) => k[j] ? i : -1) : ids.filter((i, j) => k[j]);
}
function kidsPaint() {
const live = link === "live", now = Date.now(), early = !live || !has(AST);
if (live) kFr = fruits() || early && kFr;
if (!kFr) shelf = 0;
const L = [kList(0, early), kFr ? kList(1, early) : []], many = M.max(L[0].length, L[1].length) > 12, list = L[shelf];
const cols = many ? 4 : 3, rest = list.length % cols, grid = JSON.stringify([shelf, kFr, list, many]);
if (grid !== kGrid) {
$("kids").classList.toggle("many", many);
$("kTabs").innerHTML = kFr ? ["Animals", "Fruits"].map((n, s) => `<button class="tab" data-shelf="${s}" aria-label="${n}" aria-pressed="${s === shelf}">${pic(GRP[s][0])}</button>`).join("") : "";
// A short last row is centred (18 in four columns: the owl and the fish, or the coconut and the avocado, in the middle).
const at = j => j === list.length - rest && rest && (cols - rest) % 2 === 0 ? `grid-column-start:${(cols - rest) / 2 + 1};` : "";
$("kShelf").innerHTML = list.map((i, j) => i < 0 ? `<span class="tile slot" style="${at(j)}"></span>` : `<button class="tile" data-k="${i}" style="${at(j)}--c:${THINGS[i][3]};--a:${THINGS[i][4] || THINGS[i][3]}" aria-label="${esc(nameOf(i))}">${pic(i)}<span class="leds" aria-hidden=true>${"<i></i>".repeat(6)}</span></button>`).join("");
$("kShelf").setAttribute("aria-label", shelf ? "Fruits" : "Animals");
kGrid = grid;
}
const st = live ? kState(now) : "", i = thing(st);
for (const b of $("kShelf").querySelectorAll("button")) b.setAttribute("aria-pressed", +b.dataset.k === i);
const mode = link === "down" ? "off" : !live ? "wake" : st === "guess" ? "guess" : i >= 0 ? "t" + i : "idle" + shelf;
if (mode !== kShow) {
const s = $("kStage"), t = THINGS[i], c = mode === "off" ? "44 58 85" : st === "guess" ? "255 214 140" : t ? t[3] : "255 233 186";
s.className = (mode === "off" ? "asleep" : mode === "wake" ? "wake" : st === "guess" ? "guess" : t ? "thing" : "idle") + (kShow && !still.matches ? " enter" : "");
s.style.cssText = `--c:${c};--a:${t ? t[4] || t[3] : c};--t:${inkOn(c)}`;
s.setAttribute("aria-label", mode === "off" ? "Parker is asleep: it does not answer right now." : mode === "wake" ? "Parker is waking up." : st === "guess" ? "A hidden one. Tap to see who it is." : t ? nameOf(i) + ". Tap to see it again." : "Tap a picture.");
s.innerHTML = mode === "off" || mode === "wake" ? asleep(mode === "wake") : st === "guess" ? `<span class="qBig" aria-hidden=true>?</span>` :
t ? `${pic(i, " big")}<b class="name" aria-hidden=true>${esc(nameOf(i))}</b><span class="strip" aria-hidden=true>${"<i></i>".repeat(22)}</span>` :
`<span class="hand" aria-hidden=true>${GLY[HI] ? glyph(HI, HAND) : `<svg viewBox="0 0 24 24"><path d="M5 9l7 7 7-7"/></svg>`}</span><span class="peek" aria-hidden=true>${[2, 6, 0].map(j => pic(GRP[shelf][j])).join("")}</span>`;
kShow = mode;
}
const snd = live && has(GSOUND) ? isOn(GSOUND) ? "on" : "off" : "";
if (snd !== kSnd) {
const b = $("kSound"); b.hidden = !snd; b.className = "hold " + snd;
b.setAttribute("aria-label", `Game sounds ${snd}: hold 1.5 s to turn them ${snd === "on" ? "off" : "on"}`); kSnd = snd;
}
}
// Parker asleep (out of reach), or waking up (connecting: its eyes open, no moon, no z).
const asleep = w => `<svg class="sleepy" viewBox="0 0 160 120" aria-hidden=true>${w ? "" : `<circle cx="136" cy="18" r="9" fill="#ffe7a0"/><circle cx="141" cy="15" r="8" fill="rgb(44 58 85)"/>`}
<path d="M12 112V58h136v54z" fill="${shell}"/><path d="M8 58h144l-10-12H18z" fill="#b6bfd0"/><rect x="50" y="18" width="60" height="26" rx="5" fill="#45536c"/><path d="M62 44v6m36-6v6" stroke="#45536c" stroke-width="4"/>
${w ? `<g fill="#f3fbff"><circle cx="67" cy="31" r="5"/><circle cx="93" cy="31" r="5"/></g>` : `<path d="M60 31q7 6 14 0m12 0q7 6 14 0" fill="none" stroke="#f3fbff" stroke-width="3" stroke-linecap="round"/>`}
${paints.slice(0, 5).map((p, k) => `<rect x="${22 + k * 18}" y="78" width="14" height="30" rx="2" fill="${p}" opacity=".8"/>`).join("")}<rect x="114" y="74" width="26" height="34" rx="2" fill="${paints[5]}" opacity=".8"/></svg>
${w ? "" : `<span class="zz" aria-hidden=true><i>z</i><i>z</i><i>Z</i></span>`}`;
function boing(el) { if (!el) return; el.classList.remove("tap"); void el.offsetWidth; el.classList.add("tap"); clearTimeout(el.tapT); el.tapT = setTimeout(() => el.classList.remove("tap"), 450); }
function kidsTap(b) {
const now = Date.now();
if (b.dataset.shelf) { shelf = +b.dataset.shelf; kidsPaint(); boing($("kTabs").children[shelf]); return; }
if (link !== "live") return;
const k = b.id || b.dataset.k + "/" + shelf;
if (now - (taps[k] || 0) < 600) return;
taps[k] = now;
if (b.id === "kStage") {
const st = txt(AST);
if (st === "guess" || thing(st) >= 0) { boing(b.querySelector(".pic,.qBig")); press("Animal: again"); } else boing(b.querySelector(".hand"));
return;
}
const i = +b.dataset.k;
wish = { st: THINGS[i][0], until: now + 2000 };
kidsPaint(); boing($("kShelf").querySelector(`[data-k="${b.dataset.k}"]`));
press(btn(i)).then(ok => { if (!ok && wish) { wish = null; kidsPaint(); } });
}
function holdEnd(e) { if (e && holdEl && e.pointerId !== holdEl.pid) return; clearTimeout(holdT); if (holdEl) holdEl.classList.remove("holding"); holdEl = null; }
function holdDone(b) {
boing(b);
if (b.id === "kLeave") { leaveKids(); return; }
if (link === "live" && has(GSOUND)) send(url(GSOUND, isOn(GSOUND) ? "turn_off" : "turn_on"));
}
function setKids(on) {
kids = on; D.body.toggleAttribute("data-kids", on); holdEnd();
vp.content = "width=device-width,initial-scale=1" + (on ? ",maximum-scale=1,user-scalable=no,viewport-fit=cover" : "");
kGrid = kShow = kSnd = ""; wish = null;
paint(true);
}
function leaveKids() { history.replaceState(null, "", location.pathname + location.search); setKids(false); scrollTo(0, 0); }
const route = () => { if ((location.hash === "#pictures" || location.hash === "#kids") !== kids) setKids(!kids); };
function kidsTick(now) {
if (link === "live" && !has(AST) && now - openedAt > 30000) leaveKids();
else if (wish && now > wish.until && has(AST)) { wish = null; kidsPaint(); }   // before Animal: state is known the tap stays marked (its POST was taken)
}
function kidsSaw() {
const s = txt(AST), i = thing(s);
if (wish && wish.st === s) wish = null;
if (s !== kLast && i >= 0) shelf = grp(i) && kFr ? 1 : 0;
kLast = s;
}
$("kids").addEventListener("pointerdown", e => {
const b = e.target.closest("button"); if (!b) return;
if (b.classList.contains("hold")) { holdEnd(); holdEl = b; b.pid = e.pointerId; b.classList.add("holding"); holdT = setTimeout(() => { holdEnd(); holdDone(b); }, 1500); }
else kidsTap(b);
});
$("kids").addEventListener("click", e => { const b = e.target.closest("button"); if (b && e.detail === 0) b.classList.contains("hold") ? holdDone(b) : kidsTap(b); });
for (const t of ["pointerup", "pointercancel"]) addEventListener(t, holdEnd);
for (const t of ["touchstart", "touchmove", "gesturestart", "contextmenu", "selectstart", "dblclick"]) D.addEventListener(t, e => { if (kids && e.cancelable) e.preventDefault(); }, { passive: false });
addEventListener("hashchange", route);
function games(now) {
const h = kidsCard() + deliveries() + engine(now) + lastCar();
return h && `<h2 class="gamesTitle">Games</h2>` + h;
}
function wxIcon(w) {
const k = ["thunder", "snow", "rain", "drizzle", "fog", "partly", "cloud", "clear"].find(x => w.includes(x));
return ico(!k ? "M6 12h12" : k === "clear" ? /night/.test(w) ? "M15 3a8.5 8.5 0 1 0 6 11 7 7 0 0 1-6-11z" : circ(12, 12, 4.5) + "M12 2v2m0 16v2M2 12h2m16 0h2" :
(k === "partly" ? circ(8, 7, 3.5) : "") + "M7 18h10a4 4 0 0 0 0-8 6 6 0 0 0-11.5 1.6A3.2 3.2 0 0 0 7 18z" +
({ rain: "M8 21l-1 2m5-2-1 2m5-2-1 2", drizzle: "M12 21l-1 2", snow: "M8 21.5h.01M12 22.5h.01M16 21.5h.01", thunder: "M13 18l-3 3h4l-3 3", fog: "M3 21h18M6 23.5h12" }[k] || ""));
}
function billboardMore() {
const w = txt(WNOW), u = txt(WUPD), cs = has("button/Clock: show"), ws = has("button/Weather: show");
const act = (id, n, b, s) => key(id, id, `<svg viewBox="-2 -1 46 20" aria-hidden=true>${pair(n)}</svg><span><b>${b}</b><small>${s}</small></span>`);
return (cs || ws ? `<div class="acts">${cs ? act("clockShow", 18, "Show the clock act", "The car tows the pigeon’s bed. 12 s.") : ""}${ws ? act("wxShow", 19, "Show the weather", "Shutter up for 6 s, with the room lights.") : ""}</div>` : "") +
(w != null ? `<div class="wx">${wxIcon(w)}<div><b>${esc(cap(w.replace(/(-?\d+) C\b/g, "$1 °C")))}</b><small>${u && u !== "never" ? "Updated " + esc(u) : "Not updated yet"}</small></div>${/no place/.test(w) ? key("toPlace", "toPlace", "Set the place") : ""}</div>` : "") +
(has(WSPEAK) || has(GSOUND) ? `<h3 class="checks">What Parker says</h3>` +
(has(WSPEAK) ? swRow("wspeak", isOn(WSPEAK), "Say the weather", "Once each time it is shown.") : "") +
(has(GSOUND) ? swRow("gsound", isOn(GSOUND), "Game sounds", "Delivery calls, counting and the two wooden notes.") : "") : "");
}
const where = (a, b) => a || b ? `${(+a).toFixed(2)}, ${(+b).toFixed(2)}` : "Not set";
function wxPlace() {
if (!has(LAT) || !has(LON)) return "";
const la = num(LAT), lo = num(LON), input = (id, l, v, r) => `<label>${l}<input id="${id}" type="number" step="${r.step || "any"}" min="${r.min}" max="${r.max}" required value="${v ?? ""}"></label>`;
return fold("wxFold", `Weather place <strong>${where(la, lo)}</strong>`, `<label class="draftLabel" for="town">Town</label>
<div class="townRow"><input id="town" type="search" placeholder="For example Lisbon">${key("lookUp", "lookUp", places?.busy ? "Looking" : "Look up", places?.busy ? "disabled" : "")}</div>` +
(places?.err ? `<p class="note">${places.err}</p>` : "") + (places?.list?.length ? group("Towns found", places.list.map((p, i) => key("place" + i, "place",
`<b>${esc(p.name)}</b><small>${esc([p.admin1, p.country].filter(Boolean).join(", "))} · ${where(p.latitude, p.longitude)}</small>`, `data-n="${i}"`)).join(""), "matches") : "") +
`<h3>Or type the numbers</h3><div class="testInputs">${input("lat", "Latitude", la, range(LAT))}${input("lon", "Longitude", lo, range(LON))}</div>${key("placeReview", "placeReview", "Review place")}
${key("clearPlace", "clearPlace", "Clear location")}
<p class="note">Unlock the workshop to save or clear a place. A town centre is enough. Open-Meteo gets the town you look up and the saved coordinates for forecasts. Anyone on this network can see the saved place. Zero and zero means no place.</p>`);
}
function tzPlace() {
if (!has(TZ)) return "";
const t = get(TZ), v = t.value, opts = t.option || [], fixed = v !== opts[0], now = txt(TZNOW);
return fold("tzFold", `Time zone <strong>${esc(fixed ? v : "From the weather place")}</strong>`, `<label class="draftLabel" for="tzPick">Time zone</label>
<select id="tzPick">${opts.map(o => `<option${o === v ? " selected" : ""}>${esc(o)}</option>`).join("")}</select>` +
(now != null ? `<p class="sensorLine">Clock <b>${esc(cap(now))}</b></p>` : "") +
`<p class="note">${fixed ? "A fixed offset has no summer time: change it by hand when the clocks change." :
"Each weather reply sets the clock, so summer time follows by itself. With no place set, the clock shows UTC."}</p>`);
}
async function lookUp() {
const q = $("town")?.value.trim();
if (!q || places?.busy) return;
places = { busy: 1 }; paint();
try {
const r = await fetch("https://geocoding-api.open-meteo.com/v1/search?name=" + encodeURIComponent(q) + "&count=5");
const list = ((await r.json()).results || []).slice(0, 5);
places = { list, err: list.length ? "" : `Nothing found for “${esc(q)}”.` };
} catch (e) { places = { err: "No answer from the town search. Type the numbers instead." }; }
paint();
}
function reviewPlace(la, lo, title, sub) {
edit = { kind: "place", la: +(+la).toFixed(2), lo: +(+lo).toFixed(2) };
dialog("Weather place", `<h3>${esc(title)}</h3>${sub ? `<p>${esc(sub)}</p>` : ""}<div class="compare"><span>Saved<b>${where(num(LAT), num(LON))}</b></span><span>Proposed<b>${where(edit.la, edit.lo)}</b></span></div>
`, key("applyPlace", "applyPlace", "Use this place"));
$("guardHint").textContent = ""; $("cancel").focus();
}
async function applyPlace() {
if (edit?.kind !== "place") return;
const { la, lo } = edit;
dismiss(); note("Sending the place to Parker.");
for (const [id, v] of [[LAT, la], [LON, lo]]) {
if (same(num(id), v, .01)) continue;
const ok = waitFor(id, j => same(j.value, v, .01));
if (!(await send(url(id, "set", { value: v })))) return;
if (!(await ok)) { if (link === "live") note("Parker did not confirm the place."); return; }
}
for (const id of ["lat", "lon"]) if ($(id)) delete $(id).dataset.dirty;
places = null; note("Weather place saved."); paint(true);
}

async function clearPlace() {
const received = [LAT, LON].map(id => num(id) === 0 || waitFor(id, j => +j.value === 0));
if (!(await press(CLEAR))) return;
if (!(await Promise.all(received)).every(Boolean)) { note("Location change unconfirmed. Check the saved numbers."); return; }
places = null;
for (const id of ["lat", "lon", "town"]) if ($(id)) delete $(id).dataset.dirty;
note("Location cleared."); paint(true);
}

function paint(force) {
const live = link === "live";
D.body.dataset.page = page;
D.body.dataset.link = link;
for (const b of D.querySelectorAll("[data-page-to]")) {
if (b.dataset.pageTo === page) b.setAttribute("aria-current", "page"); else b.removeAttribute("aria-current");
}
$("status").textContent = live ? "Live" : link === "down" ? "Unreachable" : everLive ? "Reconnecting" : "Connecting";
if (kids) { kidsPaint(); return; }
if (dragging && !force) { sync(); return; }
const drive = live && page === "Play" ? playDrive() : "";
const html = live ? ({ Play: play, Lights: lights, Sound: sound, Workshop: workshop })[page]() :
`<div class="lost"><h2>${page}</h2><p>${upd === "on" ? "Parker is updating. It restarts by itself in one to two minutes." : link === "down" ? "Parker is out of reach." : "Waiting for fresh readings."}</p><small>Controls return when Parker answers.</small></div>`;
if (html !== lastHtml || drive !== lastDrive || force) {
const focus = D.activeElement?.id;
const opened = [...D.querySelectorAll(".desk details[open]")].map(e => e.id);
const drafts = [...D.querySelectorAll("#tray input:not([type=range])")].map(i => [i.id, i.value, i.dataset.dirty]);
if (drive !== lastDrive) $("drive").innerHTML = drive;
$("tray").innerHTML = html;
lastHtml = html; lastDrive = drive;
swatches = [...D.querySelectorAll(".sw")].map(e => [e, [...e.children], e.dataset]);
opened.forEach(id => { if ($(id)) $(id).open = true; });
if (openWx && $("wxFold")) { $("wxFold").open = true; $("wxFold").scrollIntoView(); openWx = false; }
if (live) drafts.forEach(([id, v, d]) => { if (d && $(id)) { $(id).value = v; $(id).dataset.dirty = d; } });
eyeFrame = "";
if (focus && D.activeElement === D.body && $(focus)) $(focus).focus({ preventScroll: true });
}
if (DEMO) { $("lostDemo").setAttribute("aria-checked", fake.down); $("lostDemo").textContent = fake.down ? "On" : "Off"; $("showDemo").disabled = !live; }
sync();
}

const hash = (a, b) => { const v = M.sin(a * 127.1 + b * 311.7) * 43758.5; return v - M.floor(v); };
const hue = (h, l = 66) => `hsl(${(M.round(h) % 360 + 360) % 360},83%,${l}%)`;
const RED = "#ff3030", GREEN = "#2fd35a";
function glow(name, j, n, x, rgb, bay) {
const own = `rgb(${rgb.join(",")})`, a = M.floor(x), door = paints[bay];
switch (name) {
case "Door colours": return [door, 1];
case "Rainbow": return [hue(360 * j / n + x * 60), 1];
case "Rainbow, slow": return [hue(360 * j / n + x * 22), 1];
case "Running light": return [door, j === a % n ? 1 : .13];
case "Breathe": return [door, .58 + .42 * M.sin(x * 2)];
case "Party": return [paints[(a + 2 * j) % 6], 1];
case "Traffic light": return [paints[M.floor(x * .75) % 3], 1];
case "Twinkle": return [own, .18 + .82 * M.pow(.5 + .5 * M.sin(x * 2.7 + j * 11), 4)];
case "Fireworks": return [own, M.max(.12, 1 - M.abs(M.abs(j - n / 2) - (x * 2) % (n / 2 + 1)))];
case "Scanner": return [own, M.max(.12, 1 - M.abs(j - (n - 1) * (.5 + .5 * M.sin(x * 1.6))))];
case "Colour wipe": return [own, j <= a % n ? 1 : .12];
case "Candle": return [own, .6 + .2 * M.sin(x * 5 + j) + .2 * hash(j, M.floor(x * 6))];
case "Comet": { const d = (x * 3) % (n + 4) - j; return [own, d >= 0 && d < 4 ? 1 - d / 4 : .08]; }
case "Police": { const left = j < n / 2, redSide = M.floor(x * 1.5) % 2 === 0;
return [left ? RED : "#3060ff", left === redSide ? (M.floor(x * 9) % 2 ? 1 : .35) : .08]; }
case "Ocean": return [`hsl(${200 + 25 * M.sin(x * .8 + j * .7)},80%,58%)`, .55 + .45 * M.sin(x * 1.3 + j * .9)];
case "Fire": { const f = hash(j, M.floor(x * 7)); return [`hsl(${8 + f * 38},95%,55%)`, .45 + .55 * f]; }
case "Sparkle": { const on = hash(j, M.floor(x * 5)) > .78; return [on ? "#fff" : own, on ? 1 : .25]; }
case "Heartbeat": { const p = x * 1.2 % 1.6; return [own, p < .14 || (p > .28 && p < .42) ? 1 : .15]; }
case "Colour fade": return [hue(x * 40), 1];
case "Theatre": return [own, (j + M.floor(x * 2)) % 3 === 0 ? 1 : .12];
case "Bounce": return [own, M.max(.1, 1 - M.abs(j - (n - 1) * M.abs(x * .8 % 2 - 1)))];
case "Aurora": return [`hsl(${140 + 130 * (.5 + .5 * M.sin(x * .5 + j * .5))},75%,60%)`, .5 + .5 * M.sin(x * .9 + j * .4)];
case "Race start": { const s = x * .8 % 6; return s < 4 ? [RED, j < n * (M.floor(s) + 1) / 4 ? 1 : .1] : [GREEN, 1]; }
default: return [own, 1];
}
}
const SHUFFLE = ["Round and round", "Rainbow river", "Ping pong", "Fill up", "Disco", "Fireworks"];
function sceneGlow(name, p, x) {
const N = 22, a = M.floor(x), seg = p < 6 ? 0 : p < 10 ? 1 : p < 16 ? 2 : 3;
switch (name) {
case "Round and round": { const d = ((x * 5 - p) % N + N) % N; return [paints[M.floor(x * 5 / N) % 5], d < 5 ? 1 - d / 5 : .06]; }
case "Rainbow river": return [hue(p * 16 - x * 50), 1];
case "Ping pong": return [paints[3], M.max(.07, 1 - M.abs(p - (N - 1) * M.abs(x * .45 % 2 - 1)) / 1.6)];
case "Fill up": { const f = x * 4 % (2 * N); return [paints[M.min(4, M.floor(p * 5 / N))], (f < N ? p < f : p >= f - N) ? 1 : .07]; }
case "One by one": return [paints[[0, 5, 3, 1][seg]], seg === a % 4 ? 1 : .07];
case "Up and down": return [seg < 2 ? paints[1] : paints[4], (seg < 2) === (a % 2 === 0) ? 1 : .08];
case "Sunrise": { const s = x * .1 % 1; return [`hsl(${8 + 34 * s},92%,${36 + 34 * s}%)`, .2 + .8 * s]; }
case "Disco": { const b = M.floor(x * 2); return [paints[M.floor(hash(p, b) * 6)], hash(p, b + .5) > .3 ? 1 : .12]; }
case "Music meter": { const lv = N * (.45 + .3 * M.sin(x * 3.1) + .2 * M.sin(x * 7.3));
return [p < N * .55 ? GREEN : p < N * .8 ? paints[1] : RED, p < lv ? 1 : .07]; }
case "Shuffle": return sceneGlow(SHUFFLE[M.floor(x / 8) % SHUFFLE.length], p, x);
case "Fireworks": case "Sparkle": case "Heartbeat": case "Police": case "Ocean": case "Fire": case "Race start":
return glow(name, p, N, x, name === "Heartbeat" ? leds[0] : name === "Sparkle" ? leds[6] : leds[M.floor(x / 4) % 6], 0);
default: return [hue(p * 16 - x * 50), 1];
}
}
const pace = t => t * (.35 + (num(E.speed) ?? 100) / 190);
function lightAt(k, j, t) {
const s = strip(k);
if (!s || !s.on) return ["#000", 0];
const x = pace(t), [colour, power] = s.effect === TOGETHER ? sceneGlow(get(SCENE)?.value, offsets[k] + j, x) :
glow(s.effect, j, counts[k], x, s.rgb, [0, 1, 2, 2, 3, 4][M.min(5, M.floor(j * 6 / counts[k]))]);
return [colour, power * (.3 + .7 * s.b / 100)];
}
const mmss = ms => { const s = M.floor(ms / 1000); return M.floor(s / 60) + ":" + String(s % 60).padStart(2, "0"); };
const fiveOpen = () => isOn(E.doors), gateOpen = () => isOn(E.gate);
function sync(now = Date.now()) {
const live = link === "live", running = live && showRunning(now);
if (kids) kidsTick(now);
if (upd === "on" && live && !isOn(UPD) && now - updOff > 5000 || upd === "done" && now > updDone) upd = "";
const u = upd === "on" ? "Updating" : upd === "done" ? "Updated" : "";
if ($("upd").textContent !== u) { $("upd").textContent = u; D.body.dataset.upd = upd; }
const reading = live ? `Five doors ${fiveOpen() ? "open" : "shut"} · Star gate ${gateOpen() ? "open" : "shut"}${has(SHOW) && running ? " · Show running" : ""}` : "No fresh readings";
if (reading !== lastRead) { $("reading").textContent = reading; lastRead = reading; }
if (DEMO) { $("showDemo").textContent = live ? (running ? "On" : "Off") : "Unavailable"; $("showDemo").setAttribute("aria-checked", live && running); }
const scene = $("model");
if (!live) {
scene.classList.add("snap"); $("billEyes").innerHTML = "";
scene.setAttribute("aria-label", "Parker with no fresh readings"); return;
}
const timestamp = still.matches ? 0 : now / 1000;
scene.classList.toggle("openFive", fiveOpen());
scene.classList.toggle("openGate", gateOpen());
if (scene.classList.contains("snap")) { scene.querySelector(".doorLeaf").getBoundingClientRect(); scene.classList.remove("snap"); }
scene.setAttribute("aria-label", "Parker. " + reading + ".");
const opts = get(E.eyes)?.option || [], chosen = M.max(0, opts.indexOf(get(E.eyes)?.value));
let mood = chosen === 0 ? (fiveOpen() || gateOpen() ? 0 : 9) : eyeNo(opts[chosen], chosen);
if (mood === 1) mood = 2 + M.floor(timestamp / 1.6) % 10;
if (chosen === 0 && mood === 0 && !still.matches && now % 4000 < 160) mood = 9;
const phase = mood === 2 ? M.floor(timestamp) % 2 : 0;
const frame = `${mood}/${phase}/${isOn(E.left)}` + (mood > 17 ? txt(GTIME) + txt(WNOW) : "");
if (frame !== eyeFrame) {
const pixels = pair(mood, phase, !isOn(E.left));
$("billEyes").innerHTML = pixels;
if ($("largeEyes")) $("largeEyes").innerHTML = `<svg aria-hidden=true viewBox="-2 -1 46 20">${pixels}</svg>`;
eyeFrame = frame;
}
for (let k = 0; k < 4; k++) for (let j = 0; j < counts[k]; j++) {
const [col, b] = lightAt(k, j, timestamp), l = $(`lamp${k}_${j}`), chip = $(`lens${k}_${j}`);
l.style.color = col; l.style.opacity = b;
if (chip) { chip.style.color = col; chip.style.setProperty("--lit", b); }
}
const x = pace(timestamp);
for (const [el, dots, d] of swatches) {
if (!el.isConnected) continue;
const s = d.fx ? strip(+d.k) : null, rgb = s ? s.rgb : leds[6];
dots.forEach((dot, i) => {
const [c, p] = d.scene ? sceneGlow(d.scene, M.round(i * 21 / (dots.length - 1)), x) : glow(d.fx, i, dots.length, x, rgb, M.min(4, M.floor(i * 5 / dots.length)));
dot.style.color = c; dot.style.setProperty("--lit", M.max(.08, p));
});
}
if ($("gateLabel")) {
$("gateLabel").textContent = busy.gate ? "Moving star gate" : (gateOpen() ? "Close" : "Open") + " star gate";
$("fiveLabel").textContent = busy.five ? "Moving five doors" : (fiveOpen() ? "Close" : "Open") + " five doors";
$("gate").setAttribute("aria-busy", !!busy.gate); $("five").setAttribute("aria-busy", !!busy.five);
const all = [0, 1, 2, 3].map(strip).filter(Boolean);
$("allOn").setAttribute("aria-pressed", all.length > 0 && all.every(s => s.on));
$("allOff").setAttribute("aria-pressed", all.length > 0 && all.every(s => !s.on));
if (tracks2()) {
if (!!player(now) !== !!$("stop")) render();
const run = player(now), from = run && (has(SHOW) || has(PLAYING) ? runFrom : byPage?.at);
$("clock").textContent = from ? (has(SHOW) || has(PLAYING) ? "" : "About ") + mmss(now - from) : "";
} else {
const from = has(SHOW) ? showFrom : showByPage - SHOW_MS, left = running && from ? M.max(0, SHOW_MS - (now - from)) : 0;
$("clock").textContent = left ? (has(SHOW) ? "" : "About ") + M.ceil(left / 1000) + " s" : "";
$("timebar").style.width = (left ? (1 - left / SHOW_MS) * 100 : 0) + "%";
$("show").textContent = running ? "Stop show" : "Start music show";
}
}
if ($("speaker")) $("speaker").textContent = has(PLAYING) ? (isOn(PLAYING) ? "Playing" : "Quiet") : soundSent ? soundSent + " sent" : "Pick a sound to play.";
if ($("level")) {
const lv = hearing() ? num(E.level) : null, pk = hearing() ? num(E.peak) : null;
$("level").textContent = fmt(lv == null ? null : M.round(lv), "dB"); $("peak").textContent = fmt(pk == null ? null : M.round(pk), "dB");
$("levelBar").style.width = (lv == null ? 0 : M.max(0, M.min(100, (lv + 60) / 60 * 100))) + "%";
$("peakMark").style.left = (pk == null ? 0 : M.max(0, M.min(99, (pk + 60) / 60 * 100))) + "%";
$("peakMark").style.visibility = pk == null ? "hidden" : "";
const said = (id, a, b) => has(id) ? (isOn(id) ? a : b) : "-";
if ($("listen")) $("listen").textContent = said(E.listen, "On", "Off");
$("padD").textContent = said(E.padD, "Pressed", "Released"); $("padG").textContent = said(E.padG, "Pressed", "Released");
const done = num(E.done);
$("done").textContent = fmt(done) + (test ? " of " + test.total : "");
}
const up = num(UP), h = (txt(HEARD) || "").replace(/\s*#\d+$/, "");
if ($("upTime")) $("upTime").textContent = up == null ? "-" : span(up + (now - upAt) / 1000);
if ($("loudBar")) {
const t = txt(ESTATE) === "listening" && listenAt ? (now - listenAt) / 1000 : 0;
$("loudBar").style.width = 100 - M.max(0, M.min(100, num(ELOUD) ?? 0)) + "%";
[...$("nuts").children].forEach((n, k) => n.classList.toggle("gone", t >= 4 - k));
$("secs").textContent = M.max(0, M.ceil(4 - t)) + " s";
}
if (invite && now > invite) { invite = 0; render(); }
if ($("heard")) $("heard").textContent = h ? h + (heardAt ? ", " + (now - heardAt < 5000 ? "just now" : span((now - heardAt) / 1000) + " ago") : "") : "Nothing yet";
}

// ---- talking to Parker
const url = (id, action, q) => {
const i = id.indexOf("/"), qs = q ? "?" + Object.entries(q).map(([k, v]) => k + "=" + encodeURIComponent(v)).join("&") : "";
return `/${id.slice(0, i)}/${encodeURIComponent(id.slice(i + 1))}/${action}${qs}`;
};
const press = name => send(url("button/" + name, "press"));
async function send(u) {
if (link !== "live") return false;
let ok = false;
try { ok = await T.post(u); } catch (e) { ok = false; }
if (!ok && link === "live") note("Parker did not take that. Try again.");
return ok;
}
let refusalTimer;
function note(m) {
const el = $("message");
el.textContent = m;
clearTimeout(refusalTimer);
// The motor controls can be several screens away from the lock instructions.
const blocked = m === LOCKED || m === MIC_OFF;
el.classList.toggle("refusal", blocked);
if (blocked) refusalTimer = setTimeout(() => el.classList.remove("refusal"), 7000);
}
function setBusy(k, until) {
clearTimeout(busy[k]?.t);
busy[k] = { until, t: setTimeout(() => { delete busy[k]; sync(); }, 4000) };
}
function settle(id) {
for (const k of Object.keys(busy)) if (busy[k].until === id) { clearTimeout(busy[k].t); delete busy[k]; }
}
const waiters = [];
const waitFor = (id, test, ms = 4000) => new Promise(res => {
const w = { id, test, res, t: setTimeout(() => { waiters.splice(waiters.indexOf(w), 1); res(false); }, ms) };
waiters.push(w);
});
const same = (a, b, step) => M.abs(parseFloat(a) - parseFloat(b)) <= (step || 1e-6) / 2;

let conn = null, openedAt = 0, lastMsg = 0, retry = 0, retryTimer = 0, renderTimer = 0;
function render() { clearTimeout(renderTimer); renderTimer = setTimeout(() => paint(), 40); }
function onMessage(kind, data) {
if (kind !== "asked") lastMsg = Date.now(); else kind = "state";     // a direct answer is no proof that the event stream lives

if (kind !== "state") { checkLive(); return; }
let j;
try { j = JSON.parse(data); } catch (e) { try { j = JSON.parse(data.replace(/\bNaN\b/g, "null")); } catch (e2) { return; } }
if (!j || typeof j.id !== "string") return;
const old = S.get(j.id);
S.set(j.id, old ? Object.assign({}, old, j) : j);
settle(j.id);
if (j.id === UP) upAt = Date.now();
if (j.id === OPEN && !unlocked() && old?.value) { dismiss(); note(LOCKED); }
if (j.id === MICSW && micOff()) measuring = 0;
if (j.id === AST) kidsSaw();
if (j.id === DELAY && old) measuring = 0;
if (j.id === ESTATE) {
const s = txt(ESTATE);
if (s === "listening" && engWas !== s) listenAt = Date.now();
if (s === "get ready") { veh = 0; invite = 0; }
if (engWas === "playing" && s !== "playing") invite = Date.now() + 45000;
engWas = s;
}
if (j.id === HEARD && old && txt(HEARD) !== String(old.value ?? old.state ?? "")) heardAt = Date.now();
if (j.id === UPD) { if (isOn(UPD)) { if (upd !== "on") { upd = "on"; fwBefore = txt(FW); } } else if (old) updOff = Date.now(); }
if (j.id === SHOW) {
const onNow = isOn(SHOW);
if (onNow && !showWasOn) showFrom = old ? Date.now() : 0;
if (!onNow) showFrom = 0;
showWasOn = onNow;
}
if (j.id === SHOW || j.id === PLAYING) {
const onNow = isOn(SHOW) || isOn(PLAYING);
if (onNow && !runWasOn) runFrom = old ? Date.now() : 0;
if (!onNow) { runFrom = 0; if (runWasOn) songMine = false; }
runWasOn = onNow;
}
if (test && j.id === E.done) {
if (num(E.done) < test.total) test.low = true; else if (test.low) test = null;
}
for (const w of [...waiters]) if (w.id === j.id && w.test(S.get(j.id))) { clearTimeout(w.t); waiters.splice(waiters.indexOf(w), 1); w.res(true); }
checkLive();
render();
}
function checkLive() {
if (link !== "waiting" || !conn) return;
const core = has(E.doors) && has(E.gate);
if (core && (KNOWN.every(has) || Date.now() - openedAt > 1500)) {
if (upd === "on" && updDrop) { const f = txt(FW); upd = f && f !== fwBefore ? "done" : ""; updDone = Date.now() + 60000; updDrop = false; }
link = "live"; everLive = true; note(""); paint(true);
}
}
function connect() {
clearTimeout(retryTimer);
S.clear(); showFrom = 0; showWasOn = false; runFrom = 0; runWasOn = false;
openedAt = Date.now(); lastMsg = Date.now();
const me = {};
conn = me;
me.c = T.open({
open: () => { if (conn !== me) return; lastMsg = openedAt = Date.now(); retry = 0; if (link === "down") { link = "waiting"; paint(true); } },
msg: (k, d) => { if (conn === me) onMessage(k, d); },
error: () => { if (conn === me) lost(); }
});
}
function lost() {
if (conn) { conn.c.close(); conn = null; }
if (upd === "on" && !updDrop) { if (isOn(UPD) || Date.now() - updOff < 5000) updDrop = true; else upd = ""; }
S.clear(); wish = null; measuring = 0; test = null; listenAt = invite = 0; engWas = ""; showByPage = 0; soundSent = ""; byPage = null; songMine = false;
for (const k of Object.keys(busy)) clearTimeout(busy[k].t);
busy = {};
if (saving) { clearTimeout(saving.timer); saving = null; }
for (const w of waiters.splice(0)) { clearTimeout(w.t); w.res(false); }
dismiss(); dragging = false;
if (link !== "down") { link = "down"; note(""); paint(true); }
clearTimeout(retryTimer);
retryTimer = setTimeout(connect, [1500, 3000, 5000, 8000][M.min(retry++, 3)]);
}
setInterval(() => {
if (conn && Date.now() - lastMsg > 15000) lost();
else if (conn) checkLive();
}, 1000);

// ---- dialogs (motor settings and the door test)
function dismiss() { if ($("guard").open) $("guard").close(); edit = null; }
function closeGuard() { edit = null; if ($(returnTo)) $(returnTo).focus({ preventScroll: true }); returnTo = ""; }
function dialog(title, content, actions) {
$("guardTitle").textContent = title;
$("guardBody").innerHTML = content;
$("guardKeys").innerHTML = actions + key("cancel", "cancel", "Cancel");
if (!$("guard").open) $("guard").showModal();
}
const motorName = i => i < 7 || i === 11 ? "Five doors" : "Star gate";
function saved(i) { const m = MOTORS[i]; return m[2] === E.rest ? isOn(m[2]) : parseFloat(get(m[2]).value); }
const shownValue = (i, v) => typeof v === "boolean" ? (v ? "On" : "Off") : fmt(v, MOTORS[i][3]);
function editSetting(i) {
const m = MOTORS[i]; if (!has(m[2])) return;
const v = saved(i), r = range(m[2]);
edit = { kind: "motor", i, step: "edit", newValue: v };
returnTo = "setting" + i;
const control = typeof v === "boolean" ? key("binary", "binary", v ? "On" : "Off", `aria-label="${m[0]}" ${pressed(v)}`) :
`<label class="draftLabel">New value${m[3] ? " (" + m[3] + ")" : ""}<input id="draft" type="number" step="${r.step || "any"}" min="${r.min}" max="${r.max}" value="${v}" required></label>`;
dialog(motorName(i) + " motor", `<h3>${m[0]}</h3><p>${m[1]}</p><p>Saved value <b>${shownValue(i, v)}</b></p>${control}` +
(typeof v === "boolean" ? "" : `<small>From ${r.min} to ${r.max}.</small>`), key("review", "review", "Review change"));
$(typeof v === "boolean" ? "binary" : "draft").focus();
}
function reviewSetting() {
if (edit?.kind !== "motor" || edit.step !== "edit") return;
const i = edit.i, m = MOTORS[i], v = saved(i);
if (typeof v !== "boolean") {
if (!$("draft").reportValidity()) return;
edit.newValue = $("draft").valueAsNumber;
}
if (edit.newValue === v) { $("guardHint").textContent = "Choose a new value to review."; return; }
edit.step = "review";
dialog("Review motor change", `<p>${motorName(i)} motor</p><h3>${m[0]}</h3><p>${m[1]}</p>
<div class="compare"><span>Saved<b>${shownValue(i, v)}</b></span><span>Proposed<b>${shownValue(i, edit.newValue)}</b></span></div>
<p>Keep the ${i < 7 || i === 11 ? "five doors" : "star gate"} clear.</p>`, key("apply", "apply", "Apply change"));
$("guardHint").textContent = ""; $("cancel").focus();
}
async function applySetting() {
if (edit?.kind !== "motor" || edit.step !== "review") return;
const i = edit.i, m = MOTORS[i], v = edit.newValue, step = range(m[2]).step;
dismiss();
const u = typeof v === "boolean" ? url(m[2], v ? "turn_on" : "turn_off") : url(m[2], "set", { value: v });
if (saving) clearTimeout(saving.timer);
saving = { id: m[2] };
note("Sending the change to Parker."); paint();
const confirmed = waitFor(m[2], j => typeof v === "boolean" ? (j.value === true) === v : same(j.value, v, step), 6000);
if (!(await send(u))) { saving = null; paint(); return; }
const ok = await confirmed;
if (link !== "live") return;
saving = null;
note(ok ? "Motor setting saved." : "Parker did not confirm the change. The value shown is what it reports.");
paint();
}
function reviewTest() {
if (!$("count").reportValidity() || !$("wait").reportValidity()) return;
edit = { kind: "test", count: $("count").valueAsNumber, wait: $("wait").valueAsNumber }; returnTo = "testReview";
dialog("Review door test", `<p>Open and close the five doors <b>${edit.count}</b> ${edit.count === 1 ? "time" : "times"}, with <b>${edit.wait} s</b> between moves.</p>
<p>Keep the five doors clear.</p>`, key("run", "run", "Start door test"));
$("cancel").focus();
}
async function runTest() {
if (edit?.kind !== "test") return;
const { count, wait } = edit;
returnTo = "testStop"; dismiss();
note("Sending the door test to Parker.");
for (const [id, v] of [[E.count, count], [E.wait, wait]]) {
if (same(num(id), v, range(id).step)) continue;
const okEvent = waitFor(id, j => same(j.value, v, range(id).step));
if (!(await send(url(id, "set", { value: v })))) return;
if (!(await okEvent)) { if (link === "live") note("Parker did not confirm the test settings. Door test not started."); return; }
}
if (!unlocked()) { note(LOCKED); return; }
if (await press("Test: run doors cycles")) { test = { total: count }; note("Door test requested. Check the cycle count below."); }
for (const id of ["count", "wait"]) if ($(id)) delete $(id).dataset.dirty;
paint(true);
}

// ---- input
function lightCall(k, on, q) { return send(url(STRIPS[k], on ? "turn_on" : "turn_off", q)); }
D.addEventListener("click", e => {
const b = e.target.closest("button"); if (!b || b.disabled) return;
if (b.dataset.pageTo) { page = b.dataset.pageTo; dismiss(); note(""); paint(); return; }
const a = b.dataset.act, n = Number(b.dataset.n), v = b.dataset.v, now = Date.now();
if (a === "lostDemo") { fake.setDown(!fake.down); return; }
if (link !== "live" || !a) return;
if (a !== "binary") note("");
if (a === "demoPads" && DEMO) { fake.pads(); return; }
if ((a === "voice" && !isOn(VOICE) || a === "record" || a === "measure") && !hearing()) { note(micOff() ? MIC_OFF : micStatus()); return; }
if (!unlocked() && (["setting", "review", "apply", "testReview", "run", "placeReview", "place", "applyPlace", "clearPlace"].includes(a) ||
a === "micsw" && micOff() || a === "voice" && !isOn(VOICE) || a === "acceptPack" && !isOn(PACK))) {
dismiss(); note(LOCKED); return;
}
const s = strip(zone), fxOk = s && s.effects.length > 0;
switch (a) {
case "five": setBusy("five", E.doors); press(fiveOpen() ? "Close doors 1 to 5" : "Open doors 1 to 5"); break;
case "gate": setBusy("gate", E.gate); press(gateOpen() ? "Close star gate" : "Open star gate"); break;
case "openBoth": case "closeBoth": press(a === "openBoth" ? "Open everything" : "Close everything"); break;
case "allOn":
lightCall(0, true, { effect: "Door colours" });
lightCall(1, true, { r: PURPLE[0], g: PURPLE[1], b: PURPLE[2] });
lightCall(2, true, { effect: "Rainbow" });
lightCall(3, true, { effect: "Rainbow" });
break;
case "allOff": for (let k = 0; k < 4; k++) lightCall(k, false); break;
case "pick": $("trackFold").open = false; send(url(TRACK, "set", { option: v })); break;
case "playShow": case "song": case "lightShow":
songMine = a === "song";
press(a === "song" ? "Music: play song" : a === "lightShow" ? "Music: play light show" : "Music: play show").then(ok => {
if (ok && !has(SHOW) && !has(PLAYING)) { byPage = { kind: a === "song" ? "song" : "show", at: Date.now(), until: Date.now() + 600000 }; paint(); }
});
break;
case "stop": byPage = null; songMine = false; press("Stop the show"); break;
case "showDemo": if (tracks2()) { if (player(now)) press("Stop the show"); else press("Music: play show"); break; }
case "show":
if (showRunning(now)) { showByPage = 0; press("Stop the show"); }
else press("Music: play show").then(ok => { if (ok && !has(SHOW)) { showByPage = Date.now() + SHOW_MS; sync(); } });
break;
case "night": press("Good night").then(ok => ok && note("Good night sent to Parker.")); break;
case "zone": zone = n; break;
case "power": if (s) lightCall(zone, !s.on); break;
case "paint":
if (!s) break;
if (n === 7) lightCall(zone, false);
else lightCall(zone, true, Object.assign({ r: leds[n][0], g: leds[n][1], b: leds[n][2] }, fxOk ? { effect: "None" } : {}));
break;
case "effect": lightCall(zone, true, { effect: v }); break;
case "opening": send(url(E.opening, "set", { option: v })); break;
case "scene": send(url(SCENE, "set", { option: v })); break;
case "songOnly": songMine = true; Promise.resolve(send(url(TRACK, "set", { option: v }))).then(() => press("Music: play song")); break;
case "track": songMine = false; soundSent = tracks[n][0]; press(tracks[n][2]); break;
case "quiet": songMine = false; soundSent = ""; press("Test: stop sound"); break;
case "mood": send(url(E.eyes, "set", { option: v })); break;
case "voice": send(url(VOICE, isOn(VOICE) ? "turn_off" : "turn_on")); break;
case "micsw": send(url(MICSW, isOn(MICSW) ? "turn_off" : "turn_on")); break;
case "micRetry": send(url(MICSW, "turn_off")); break;
case "acceptPack": send(url(PACK, isOn(PACK) ? "turn_off" : "turn_on")); break;
case "clearPlace": clearPlace(); return;
case "lshow": send(url(LSHOW, isOn(LSHOW) ? "turn_off" : "turn_on")); break;
case "measure": measuring = now; press(MEASURE); setTimeout(() => { if (measuring === now) { measuring = 0; paint(); } }, 12000); break;
case "assign": send(url(E.left, isOn(E.left) ? "turn_off" : "turn_on")); break;
case "setting": $("guardHint").textContent = ""; editSetting(n); return;
case "binary": if (edit?.kind === "motor" && edit.step === "edit") {
edit.newValue = !edit.newValue; b.textContent = edit.newValue ? "On" : "Off"; b.setAttribute("aria-pressed", edit.newValue);
} return;
case "review": reviewSetting(); return;
case "apply": applySetting(); return;
case "cancel": dismiss(); return;
case "testReview": $("guardHint").textContent = ""; reviewTest(); return;
case "run": runTest(); return;
case "gameStop": press("Stop the show"); break;
case "kids": location.hash = "pictures"; return;
case "deliver": press("Delivery: door " + n); break;
case "delivered": press("Delivery: delivered"); break;
case "count": press("Delivery: count"); break;
case "record": veh = 0; invite = 0; press("Engine: record"); break;
case "veh": veh = n; invite = 0; press(VEH[n][1]); break;
case "again": invite = 0; press("Engine: again"); break;
case "lastStart": press("Last car home: start"); break;
case "home": press("Last car home: home"); break;
case "clockShow": press("Clock: show"); break;
case "wxShow": press("Weather: show"); break;
case "wspeak": case "gsound": case "sleep": { const id = { wspeak: WSPEAK, gsound: GSOUND, sleep: LSLEEP }[a]; send(url(id, isOn(id) ? "turn_off" : "turn_on")); break; }
case "toPlace": page = "Workshop"; openWx = true; break;
case "lookUp": lookUp(); return;
case "place": { const p = places?.list?.[n]; if (p) { returnTo = "lookUp"; reviewPlace(p.latitude, p.longitude, p.name, [p.admin1, p.country].filter(Boolean).join(", ")); } return; }
case "placeReview": if (!$("lat").reportValidity() || !$("lon").reportValidity()) return;
returnTo = "placeReview"; reviewPlace($("lat").valueAsNumber, $("lon").valueAsNumber, "Typed by hand"); return;
case "applyPlace": applyPlace(); return;
case "testStop": test = null; press("Test: stop doors cycles").then(ok => ok && note("Door test stopped.")); break;
default: return;
}
paint();
});
const RANGES = { volume: E.vol, normal: E.bayB, speed: E.speed };
D.addEventListener("pointerdown", e => { if (e.target.matches?.("input[type=range]")) dragging = true; });
D.addEventListener("input", e => {
const el = e.target, k = el.dataset.range;
if (link !== "live") return;
if (k) {
const r = (el.valueAsNumber - +el.min) / (+el.max - +el.min) * 100;
$(k + "Out").value = el.value + el.dataset.unit + boostWord(k, +el.value); el.style.setProperty("--pct", r + "%");
} else if (el.closest("#tray")) el.dataset.dirty = "1";
});
D.addEventListener("change", e => {
const el = e.target, k = el.dataset.range;
if (el.id === "tzPick") { if (link === "live") send(url(TZ, "set", { option: el.value })); return; }
if (!k) return;
dragging = false;
if (link !== "live") return;
const v = el.valueAsNumber;
if (k === "bright") lightCall(zone, true, { brightness: M.max(1, M.round(v * 255 / 100)) });
else if (RANGES[k]) send(url(RANGES[k], "set", { value: v }));
render();
});
D.addEventListener("pointerup", () => { if (dragging) setTimeout(() => { dragging = false; render(); }, 600); });
$("guard").addEventListener("close", closeGuard);
D.addEventListener("keydown", e => { if (e.key === "Enter" && e.target.id === "town") lookUp(); });

// ---- transport: the real garage, or the demo's fake one
let controlKey;
const T = DEMO ? demoTransport() : {
open(h) {
controlKey = null;
const es = new EventSource("/events");
es.onopen = h.open; es.onerror = h.error;
for (const k of ["ping", "state"]) es.addEventListener(k, e => h.msg(k, e.data));
// A message on this stream can get lost (the doors open and the page never hears it, so it goes on offering
// "Open" and cannot close them). The door, workshop and microphone states are also read directly: every 5 s, and
// shortly after every command.
const ask = () => { for (const id of [E.doors, E.gate, OPEN, MICSW, RUNNING, SAVEFAIL]) fetch(url(id, "").replace(/\/$/, "")).then(r => r.ok ? r.text() : "").then(t => { if (t && t[0] === "{") h.msg("asked", t); }).catch(() => {}); };
const iv = setInterval(ask, 5000); T.ask = ask;
return { close: () => { es.close(); clearInterval(iv); T.ask = null; } };
},
async post(u) {
// One token per boot. Share the request when a button changes all four strips at once.
if (!controlKey) controlKey = fetch("/control-key", { cache: "no-store" }).then(r => r.ok ? r.text() : "");
let token;
try { token = await controlKey; } catch { controlKey = null; return false; }
if (!/^[0-9a-f]{32}$/i.test(token)) { controlKey = null; return false; }
const r = await fetch(u, { method: "POST", headers: { "X-Garage": token } });
if (r.status === 403) controlKey = null;
for (const ms of [900, 3800]) setTimeout(() => T.ask && T.ask(), ms);
return r.ok;
}
};

function demoTransport() {
const ents = {}, subs = new Set(), timers = [];
const pub = id => { const j = ents[id]; for (const s of subs) s(JSON.stringify(j)); };
const set = (id, patch) => { ents[id] = Object.assign(ents[id] || { id }, patch); pub(id); };
const sw = (id, v) => set(id, { value: v, state: v ? "ON" : "OFF" });
const nm = (id, v, min, max, step) => ents[id] = { id, value: String(v), state: String(v), min_value: String(min), max_value: String(max), step: String(step) };
const lt = (id, on, br, rgb, effect, effects) => ents[id] = Object.assign({ id, value: on ? "ON" : "OFF", state: on ? "ON" : "OFF", color_mode: "rgb", brightness: br, color: { r: rgb[0], g: rgb[1], b: rgb[2] } },
effects ? { effect, effects: ["None", ...effects] } : {});
const later = (ms, f) => timers.push(setTimeout(f, ms)), ON = { value: "ON", state: "ON" }, OFF = { value: "OFF", state: "OFF" };
sw(E.doors, false); sw(E.gate, true); sw(E.left, true); sw(E.rest, true); sw(SHOW, false); sw(PLAYING, false);
sw(OPEN, false); sw(PACK, false); sw(MICSW, false); sw(RUNNING, false); sw(E.listen, false); sw(E.padD, false); sw(E.padG, false);
const fxNames = Object.keys(FX).slice(1), all = [...fxNames, TOGETHER];
lt(STRIPS[0], false, 255, [255, 255, 255], "None", all); lt(STRIPS[1], true, 255, PURPLE, "None", all);
lt(STRIPS[2], true, 204, [255, 255, 255], "Rainbow", all); lt(STRIPS[3], true, 204, [255, 170, 80], "None", all);
ents[SCENE] = { id: SCENE, value: "Off", option: "Off,Round and round,Rainbow river,Ping pong,Fill up,One by one,Up and down,Police,Fireworks,Heartbeat,Ocean,Fire,Sunrise,Disco,Sparkle,Race start,Music meter,Shuffle".split(",") };
ents[TRACK] = { id: TRACK, value: "Rossini: William Tell", option: "Rossini: William Tell|The wheels on the bus|Old MacDonald had a farm|Twinkle, twinkle, little star|Jingle bells|We wish you a merry Christmas|Deck the halls|Silent night|O Tannenbaum".split("|") };
nm(E.vol, 70, 0, 100, 5); nm(E.bayB, 100, 5, 100, 5); nm(E.speed, 100, 10, 400, 10); nm(E.count, 10, 1, 200, 1); nm(E.wait, 1.5, .5, 20, .5);
[[70, 10, 70, 1], [-70, -72, -10, 1], [1, 1, 10, 1], [300, 0, 1500, 50], [0, 0, 6, .1], [400, 100, 3000, 50], [2, 0, 10, 1],
[80, 10, 80, 1], [-80, -80, -10, 1], [.5, 0, 3, .1]].forEach((a, i) => nm(MOTORS[i][2], ...a)); nm(MOTORS[11][2], .6, 0, 6, .1);
ents[E.eyes] = { id: E.eyes, value: "Auto", state: "Auto", option: ["Auto", "Demo (all of them)", "Look around", "Happy", "Wink", "Surprised", "Love", "Angry", "Sad", "Sleepy", "Cross-eyed", "Dizzy"] };
ents[E.opening] = { id: E.opening, value: "Door colours", state: "Door colours", option: fxNames };
ents[E.level] = { id: E.level, value: -50, state: "-50.0 dB" }; ents[E.peak] = { id: E.peak, value: -41, state: "-41.0 dB" };
ents[E.done] = { id: E.done, value: 0, state: "0" };
let doorsTimer = 0, show = 0, sound = 0, cycles = 0;
const doors = open => {
clearTimeout(doorsTimer);
doorsTimer = setTimeout(() => {
sw(E.doors, open);
if (open) set(STRIPS[0], { ...ON, brightness: M.round(+ents[E.bayB].value * 2.55), effect: ents[E.opening].value });
else later(700, () => set(STRIPS[0], OFF));
}, 900);
};
const gate = open => later(900, () => {
sw(E.gate, open);
if (open) set(STRIPS[1], { ...ON, brightness: 255, color: { r: PURPLE[0], g: PURPLE[1], b: PURPLE[2] } });
else later(800, () => set(STRIPS[1], OFF));
});
const stopShow = () => { clearInterval(show); clearTimeout(show); show = 0; sw(SHOW, false); sw(PLAYING, false); };
const buttons = {
"Open doors 1 to 5": () => doors(true), "Close doors 1 to 5": () => doors(false),
"Open star gate": () => gate(true), "Close star gate": () => gate(false),
"Open everything": () => { doors(true); gate(true); }, "Close everything": () => { doors(false); gate(false); },
"Music: play song": () => { stopShow(); sw(PLAYING, true); show = setTimeout(stopShow, 40000); },
"Music: play show": () => buttons["Music show"](),
"Music show": () => {
stopShow(); sw(SHOW, true); sw(PLAYING, true); set(E.eyes, { value: "Surprised", state: "Surprised" });
let n = 0, t0 = Date.now();
show = setInterval(() => {
if (Date.now() - t0 >= SHOW_MS) { stopShow(); doors(false); gate(false); set(E.eyes, { value: "Auto", state: "Auto" }); return; }
n++; doors(n % 2 === 1); if (n % 3 === 0) gate(!(ents[E.gate].value));
set(STRIPS[2], { ...ON, effect: "Rainbow" }); set(STRIPS[3], { ...ON, effect: n % 2 ? "Rainbow" : "None" });
set(E.eyes, { value: ["Happy", "Love", "Surprised", "Wink"][n % 4], state: "" });
}, 3000);
},
"Stop the show": () => { stopShow(); endGame(); doors(false); gate(false); for (const k of STRIPS) set(k, OFF); set(E.eyes, { value: "Auto", state: "Auto" }); },
"Good night": () => { doors(false); gate(false); set(STRIPS[2], OFF); set(STRIPS[3], OFF); },
"Test: stop sound": () => { clearTimeout(sound); sw(PLAYING, false); },
"Test: run doors cycles": () => {
clearInterval(cycles); set(E.done, { value: 0, state: "0" });
const total = +ents[E.count].value, gap = +ents[E.wait].value * 1000 + 1000;
let done = 0, open = false;
cycles = setInterval(() => { open = !open; doors(open); if (!open) { done++; set(E.done, { value: done, state: String(done) }); if (done >= total) clearInterval(cycles); } }, gap);
},
"Test: stop doors cycles": () => { clearInterval(cycles); doors(false); }
};
const tx = (id, v) => set(id, { value: v, state: v }), hm = () => new Date().toTimeString().slice(0, 5);
ents[E.eyes].option.push("Clock", "Weather");
for (const b of ["Clock: show", "Weather: show"]) ents["button/" + b] = { id: "button/" + b };
[[GAME, "none"], [ESTATE, "empty"], [LSTAGE, "off"], [DSTATE, "idle"], [WNOW, "partly cloudy, 3 C (today -1 to 5), day"], [WUPD, hm()], [GTIME, hm()], [ELOUD, 0]].forEach(a => ents[a[0]] = { id: a[0], value: a[1], state: a[1] });
sw(GSOUND, true); sw(WSPEAK, false); sw(LSLEEP, false); nm(LAT, 0, -90, 90, .01); nm(LON, 0, -180, 180, .01);
ents[TZ] = { id: TZ, value: "From the weather place", state: "From the weather place", option: ["From the weather place", "UTC-12", "UTC-11", "UTC-10", "UTC-9:30", "UTC-9", "UTC-8", "UTC-7", "UTC-6", "UTC-5", "UTC-4", "UTC-3:30", "UTC-3", "UTC-2:30", "UTC-2", "UTC-1", "UTC", "UTC+1", "UTC+2", "UTC+3", "UTC+3:30", "UTC+4", "UTC+4:30", "UTC+5", "UTC+5:30", "UTC+5:45", "UTC+6", "UTC+6:30", "UTC+7", "UTC+8", "UTC+8:45", "UTC+9", "UTC+9:30", "UTC+10", "UTC+10:30", "UTC+11", "UTC+12", "UTC+12:45", "UTC+13", "UTC+13:45", "UTC+14"] };
const tzNow = () => { const v = ents[TZ].value; tx(TZNOW, v !== ents[TZ].option[0] ? v + ", fixed (no summer time)" :
!+ents[LAT].value && !+ents[LON].value ? "no place set: the clock shows UTC" : /asking/.test(ents[WNOW].value) ? "no weather reply yet: the clock shows UTC" :
"UTC+1, from the weather place (Europe/Paris)"); };
tzNow();
let gT = [], loud = 0, take = 0, lastV = 0;
const gl = (ms, f) => gT.push(setTimeout(f, ms));
const game = g => { gT.forEach(clearTimeout); gT = []; clearInterval(loud); set(ELOUD, { value: 0 }); tx(GAME, g); };
const endGame = () => { game("none"); tx(AST, "idle"); tx(LSTAGE, "off"); tx(DSTATE, "idle"); tx(ESTATE, take ? "saved" : "empty"); };
const playV = v => { game("engine"); lastV = v; tx(ESTATE, "playing"); gl(2600 * [1, 1.33, .74][v], () => { tx(ESTATE, "saved"); gl(45000, () => tx(GAME, "none")); }); };
const warn = () => { tx(LSTAGE, "warning"); gl(4000, () => tx(LSTAGE, "waiting")); };
Object.assign(buttons, {
[CLEAR]: () => { tx(LAT, 0); tx(LON, 0); tx(WNOW, "no place set"); tx(WUPD, "never"); tzNow(); },
"Engine: record": () => { game("engine"); tx(ESTATE, "get ready"); gl(1600, () => { tx(ESTATE, "listening"); let t = 0;
loud = setInterval(() => { t += 200; set(ELOUD, { value: t > 2800 ? 0 : M.round(20 + 75 * M.random() * M.abs(M.sin(t / 300))) });
if (t >= 3300) { clearInterval(loud); tx(ESTATE, "saving"); gl(500, () => { take = 1; tx(ESTATE, "saved"); playV(0); }); } }, 200); }); },
"Engine: again": () => take && playV(lastV),
"Last car home: start": () => { game("last car home"); if (ents[E.doors].value) warn(); else { tx(LSTAGE, "opening doors"); doors(true); gl(1600, warn); } },
"Last car home: home": () => { game("last car home"); tx(LSTAGE, "going home"); doors(false); gate(false); gl(7000, endGame); },
"Delivery: delivered": () => { const s = ents[DSTATE].value; if (/called/.test(s)) { game("delivery"); tx(DSTATE, s.replace("called", "delivered")); gl(4000, endGame); } },
"Delivery: count": () => { const n = +(/count (\d)/.exec(ents[DSTATE].value) || [0, 0])[1] + 1; if (n > 5) return endGame(); game("count"); if (!ents[E.doors].value) doors(true); tx(DSTATE, "count " + n); if (n > 4) gl(2500, endGame); },
"Clock: show": () => { game("clock"); gl(12000, endGame); }, "Weather: show": () => { game("weather"); gl(7500, endGame); }
});
VEH.forEach((v, i) => buttons[v[1]] = () => take && playV(i));
tx(AST, "idle");
const turn = k => { game("animals"); tx(AST, k); gl(45000, endGame); }, ks = THINGS.map(t => t[0]);
ks.forEach((k, i) => { const b = btn(i); ents["button/" + b] = { id: "button/" + b }; buttons[b] = () => turn(k); });
for (const b of ["Animal: again", "Animal: next"]) ents["button/" + b] = { id: "button/" + b };
Object.assign(buttons, { "Animal: again": () => { const s = ents[AST].value; if (s !== "idle") turn(s); },
"Animal: next": () => { const i = ks.indexOf(ents[AST].value); if (i >= 0) { const g = GRP[grp(i)]; turn(ks[g[(g.indexOf(i) + 1) % g.length]]); } } });
for (let i = 1; i < 6; i++) buttons["Delivery: door " + i] = () => { game("delivery"); if (!ents[E.doors].value) doors(true); tx(DSTATE, `door ${i} called`); };
setInterval(() => tx(GTIME, hm()), 15000);
for (const [b, ms] of [["Test: beep", 700], ["Test: tune", 3500], ["Test: music", 30000], ["Test: voice", 2500]])
buttons[b] = () => { clearTimeout(sound); sw(PLAYING, true); sound = setTimeout(() => sw(PLAYING, false), ms); };
setInterval(() => {
const lv = (ents[PLAYING].value ? -30 : -53) + M.random() * 8;
const pk = M.max(lv + 4, ents[E.peak].value - 1.5);
set(E.level, { value: +lv.toFixed(1), state: lv.toFixed(1) + " dB" }); set(E.peak, { value: +pk.toFixed(1), state: pk.toFixed(1) + " dB" });
}, 500);
fake = {
down: false,
pads() { sw(OPEN, !ents[OPEN].value); if (!ents[OPEN].value) sw(PACK, false); },
setDown(d) {
fake.down = d;
if (d) { for (const s of [...subs]) s(null); }
else connect();
paint(true);
}
};
return {
open(h) {
const sub = d => d === null ? (subs.delete(sub), h.error()) : h.msg("state", d);
if (fake.down) { setTimeout(h.error, 400); return { close() {} }; }
const ping = setInterval(() => h.msg("ping", "{}"), 10000);
const close = () => { clearInterval(ping); subs.delete(sub); };
setTimeout(() => {
if (fake.down) return;
h.open(); h.msg("ping", "{}");
for (const id in ents) h.msg("state", JSON.stringify(ents[id]));
subs.add(sub);
}, 500);
return { close };
},
post(u) {
if (fake.down) return Promise.resolve(false);
const [path, q] = u.split("?"), [, dom, rawName, action] = path.split("/"), name = decodeURIComponent(rawName), id = dom + "/" + name;
const p = Object.fromEntries(new URLSearchParams(q || ""));
if (dom === "button") buttons[name]?.();
else if (dom === "switch") { if (id === E.doors) doors(action === "turn_on"); else if (id === E.gate) gate(action === "turn_on"); else {
sw(id, action === "turn_on");
if (id === MICSW) { sw(RUNNING, ents[id].value); if (!ents[id].value && /ready|listen|saving/.test(ents[ESTATE].value)) endGame(); }
} }
else if (dom === "number") {
set(id, { value: String(+p.value), state: String(+p.value) });
if (id === LAT || id === LON) { tx(WNOW, "asking"); tzNow(); later(1200, () => { tx(WNOW, "rain, 4 C (today 1 to 6), night"); tx(WUPD, hm()); tzNow(); }); }
}
else if (dom === "select") {
set(id, { value: p.option, state: p.option });
if (id === TZ) tzNow();
if (id === SCENE) for (const k of STRIPS) set(k, p.option === "Off" ? OFF : { ...ON, effect: TOGETHER });
}
else if (dom === "light") {
const patch = { value: action === "turn_on" ? "ON" : "OFF", state: action === "turn_on" ? "ON" : "OFF" };
if (p.brightness) patch.brightness = +p.brightness;
if (p.r) patch.color = { r: +p.r, g: +p.g, b: +p.b };
if (p.effect && ents[id].effects) patch.effect = ents[id].effects.find(x => x.toLowerCase() === p.effect.toLowerCase()) || ents[id].effect;
set(id, patch);
}
return new Promise(r => setTimeout(() => r(true), 60));
}
};
}

glyphs(); model(); route(); paint(true); connect();
setInterval(() => sync(), 200);
