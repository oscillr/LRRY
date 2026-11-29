// SPDX-License-Identifier: GPL-3.0-only
// L/RRY editor: the pictures of the Force arrangement (owner 2026-11-23: "include graphical visualizations also"). Each picture is drawn from the patch's own values and
// is drawn again when they change. The shapes follow the Force skin's pictures (mpc/tools/gen_skin.py MODELS, LFOS, DIRTS, filter_db, env_pts, LAYOUTS), here moved by
// the values themselves (the Force shows one fixed frame a choice). They are pictures of what a setting does, not a measurement of the sound.
// A picture is an SVG string; get(id) gives { v, min, max, name } of a value (name: the shown word of a list value, else null). The colours are the editor's (editor.css .vz).
// No DOM, no I/O.
import { LAYOUTS } from "./forcepages.js";

const TAU = Math.PI * 2;
const frac = (u) => u - Math.floor(u);
const tri = (u) => { u = frac(u); return u < 0.5 ? 4 * u - 1 : 3 - 4 * u; };
const saw = (u) => 1 - 2 * frac(u);
const clamp = (x, a, b) => Math.max(a, Math.min(b, x));
const n01 = (x) => (x && x.max > x.min ? clamp((x.v - x.min) / (x.max - x.min), 0, 1) : 0);
// a fixed pseudo-random row (the same picture every time)
function rnd(seed) { let s = seed >>> 0 || 1; return () => { s ^= s << 13; s >>>= 0; s ^= s >> 17; s ^= s << 5; s >>>= 0; return s / 4294967296 * 2 - 1; }; }
const NOISE = (() => { const r = rnd(7); return Array.from({ length: 400 }, r); })();
const SH = (() => { const r = rnd(11); return Array.from({ length: 64 }, r); })();

const W = 300, H = 120;   // the stretched pictures' frame (preserveAspectRatio none; the lines keep their width: editor.css vector-effect)
const f1 = (x) => (Math.round(x * 10) / 10).toString();
function path(pts) { return pts.map(([x, y], i) => (i ? "L" : "M") + f1(x) + " " + f1(y)).join(""); }
function svg(body, vb = `0 0 ${W} ${H}`, keep = false) {
  return `<svg class="vz" viewBox="${vb}" preserveAspectRatio="${keep ? "xMidYMid meet" : "none"}" aria-hidden="true">${body}</svg>`;
}
const axis = (y = H / 2) => `<line class="vz-axis" x1="8" y1="${y}" x2="${W - 8}" y2="${y}"/>`;
const line = (pts, cls = "vz-line") => `<path class="${cls}" d="${path(pts)}"/>`;
const area = (pts, base) => `<path class="vz-area" d="${path(pts)}L${f1(pts.at(-1)[0])} ${base}L${f1(pts[0][0])} ${base}Z"/>`;
// a function of u (0 .. cycles) across the frame, -1 .. 1 up to down
function wavePts(fn, cycles = 2, amp = 0.82, n = 400) {
  const pts = [];
  for (let i = 0; i <= n; i++) { const t = i / n; pts.push([10 + (W - 20) * t, H / 2 - (H / 2 - 8) * amp * clamp(fn(cycles * t, t), -1.2, 1.2)]); }
  return pts;
}

// ---- the oscillators (MODEL and its P1 .. P3: WIDTH / RATIO / DETUNE / AMOUNT, SAWS / INDEX, SPREAD)
export function wave(get, [model, p1, p2]) {
  const m = get(model), a = n01(get(p1)), b = n01(get(p2)), name = m.name ?? "SAW";
  const fn = {
    SAW: saw, TRI: tri, SINE: (u) => Math.sin(TAU * u),
    PULSE: (u) => (frac(u) < 0.05 + 0.9 * a ? 1 : -1),
    SYNC: (u) => saw(frac(u) * (1 + a * 4)),
    SUPER: (u) => { const k = 2 + Math.round(b * 5); let s = 0; for (let j = 0; j < k; j++) s += saw(u * (1 + (j - (k - 1) / 2) * 0.03 * (0.2 + a)) + j * 0.37); return s / Math.sqrt(k) / 1.3; },
    FM: (u) => Math.sin(TAU * u + b * 5 * Math.sin(TAU * u * (1 + Math.round(a * 6)))),
    WAVEFOLD: (u) => Math.sin((1 + a * 4) * Math.sin(TAU * u) * Math.PI / 2),
  }[name] ?? saw;
  return svg(axis() + line(wavePts(fn)));
}
// the SUB OSC's wave, an octave or two down (its WAVE, OCTAVE)
export function subWave(get, [wv, oct]) {
  const w = get(wv).name ?? "SINE", o = get(oct).name ?? "-1";
  const fn = { SINE: (u) => Math.sin(TAU * u), TRI: tri, SQUARE: (u) => (frac(u) < 0.5 ? 1 : -1), PULSE: (u) => (frac(u) < 0.25 ? 1 : -1) }[w] ?? Math.sin;
  return svg(axis() + line(wavePts(fn, o === "-2" ? 1 : o === "-1" ? 2 : 4)));
}
// NOISE by its TYPE: WHITE jagged, PINK smoother, BROWN a slow walk
export function noise(get, [type]) {
  const t = get(type).name ?? "WHITE";
  let row = NOISE.slice(0, 200);
  if (t === "PINK") row = row.map((_, i) => (row[i] + (row[i - 1] ?? 0) + (row[i - 2] ?? 0) + (row[i - 3] ?? 0)) / 2.2);
  if (t === "BROWN") { let s = 0; row = row.map((x) => (s = clamp(s * 0.97 + x * 0.22, -1, 1))); }
  return svg(axis() + line(row.map((y, i) => [10 + (W - 20) * i / 199, H / 2 - (H / 2 - 8) * 0.85 * clamp(y, -1, 1)])));
}
// RING: OSC 1 x OSC 2 (their COARSE tuning sets the ratio)
export function ring(get, [c1, c2]) {
  const r = Math.pow(2, ((get(c2).v ?? 0) - (get(c1).v ?? 0)) / 12);
  return svg(axis() + line(wavePts((u) => Math.sin(TAU * u) * Math.sin(TAU * u * r), 3, 0.85, 600)));
}

// ---- the filters (filter_db of the Force skin, moved by CUTOFF and RES)
function filterDb(kind, r, res) {
  const lp = 1 / Math.sqrt(1 + r ** 4), hp = 1 / Math.sqrt(1 + r ** -4), bp = 1 / Math.sqrt(1 + (1.4 * (r - 1 / r)) ** 2);
  let mag;
  if (typeof kind === "number") { const m = kind; mag = m < 0.5 ? (1 - 2 * m) * lp + 2 * m * bp : (2 - 2 * m) * bp + (2 * m - 1) * hp; }
  else mag = { OFF: 1, LP: lp, BP: bp, HP: hp, NOTCH: Math.abs(1 - bp) + 1e-3, LADDER: 1 / Math.sqrt(1 + r ** 8), COMB: Math.hypot(1 + 0.75 * Math.cos(TAU * r * 3), 0.75 * Math.sin(TAU * r * 3)) / 1.75 }[kind] ?? 1;
  if (typeof kind === "number" || ["LP", "HP", "BP", "LADDER"].includes(kind)) mag *= 1 + (kind === "LADDER" ? res * 6 : res * 3) * Math.exp(-((Math.log(r) / 0.18) ** 2));
  return Math.max(-48, 20 * Math.log10(mag + 1e-9));
}
function curve(kind, cut, res, steep = 1) {
  const fc = 20 * Math.pow(1000, cut), pts = [];
  for (let t = 0; t <= 300; t++) { const f = 20 * Math.pow(1000, t / 300); pts.push([10 + (W - 20) * t / 300, 10 + (H - 20) * (12 - filterDb(kind, f / fc, res) * steep) / 60]); }
  return pts.map(([x, y]) => [x, clamp(y, 4, H - 2)]);
}
// MULTI FILTER: MODE (LP .. BP .. HP, a sweep), CUTOFF, RES, SLOPE
export function multi(get, [mode, cut, res, slope]) {
  const steep = (get(slope).name ?? "") === "12dB" ? 0.5 : 1;
  const pts = curve(n01(get(mode)), n01(get(cut)), n01(get(res)), steep);
  return svg(`<line class="vz-axis" x1="8" y1="${f1(10 + (H - 20) * 12 / 60)}" x2="${W - 8}" y2="${f1(10 + (H - 20) * 12 / 60)}"/>` + area(pts, H) + line(pts));
}
// TWIN FILTER: TYPE, CUTOFF (or OFFSET / TUNE), RES (or FEEDBACK); OFF: dimmed flat line
export function twin(get, [type, cut, res]) {
  const t = get(type).name ?? "OFF", pts = curve(t, n01(get(cut)), Math.max(0, n01(get(res)) * 1.5 - 0.5));
  const y0 = f1(10 + (H - 20) * 12 / 60);
  return svg(`<line class="vz-axis" x1="8" y1="${y0}" x2="${W - 8}" y2="${y0}"/>` + (t === "OFF" ? line(pts, "vz-line off") : area(pts, H) + line(pts)));
}
// LAYOUT: the Force's diagram of the chosen wiring (boxes with their words)
export function route(get, [layout]) {
  const lay = LAYOUTS[clamp(get(layout).v ?? 0, 0, LAYOUTS.length - 1)];
  // owner 2026-11-24: more room between the boxes and longer wires, the words at their size: the gaps between the boxes widened (the boxes as they are)
  // until the diagram is about 480 x 124 (the ROUTING box's shape), at most 2.5 x wide and 2 x tall; a layout already that big keeps its gaps
  const stretch = (ivs, end, want, most) => { const u = [...ivs].sort((a, b) => a[0] - b[0]).reduce((m, [a, b]) => { const l = m.at(-1); if (l && a <= l[1]) l[1] = Math.max(l[1], b); else m.push([a, b]); return m; }, []);
    const free = (v) => { let inBox = 0; for (const [a, b] of u) inBox += Math.max(0, Math.min(v, b) - a); return v - inBox; };
    const k = clamp(1 + (want - end) / Math.max(1, free(end)), 1, most);
    return (v) => v + (k - 1) * free(v); };
  const natR = Math.max(...lay[1].map(([, x, , w]) => x + w), ...lay[2].map(([, , x2]) => x2)) + 40;
  const fx = stretch(lay[1].map(([, x, , w]) => [x, x + w]), natR, 480, 2.5), fy = stretch(lay[1].map(([, , y, , h]) => [y, y + h]), lay[0], 124, 2);
  const boxes = lay[1].map(([k, x, y, w, h, words]) => [k, fx(x), fy(y), w, h, words]);
  const sums = lay[3].map(([x, y]) => [fx(x), fy(y)]);
  // owner 2026-11-26: a wire that ends on a + circle (in the layout's own numbers its end is the circle's edge) aims at the circle's centre and stops at its
  // edge, so the two wires from the filters each enter the circle where they reach it, instead of meeting in one sharp point in front of it (an arrowhead)
  // (the wire that leaves a circle starts at its edge the same way: the widened gaps had left it short of the circle)
  const onSum = (x, y) => lay[3].findIndex(([cx, cy]) => Math.abs(Math.hypot(x - cx, y - cy) - 8) < 1.5);
  const edge = (k, x, y) => { const [cx, cy] = sums[k], d = Math.hypot(x - cx, y - cy) || 1; return [Math.round((cx + 8 * (x - cx) / d) * 10) / 10, Math.round((cy + 8 * (y - cy) / d) * 10) / 10]; };
  const wires = lay[2].map(([x1, y1, x2, y2]) => {
    const a = onSum(x1, y1), b = onSum(x2, y2), p1 = [fx(x1), fy(y1)], p2 = [fx(x2), fy(y2)];
    return [...(a < 0 ? p1 : edge(a, ...p2)), ...(b < 0 ? p2 : edge(b, ...p1))];
  });
  const lh = fy(lay[0]);
  let s = wires.map(([x1, y1, x2, y2]) => `<line class="vz-wire" x1="${x1}" y1="${y1}" x2="${x2}" y2="${y2}"/>`).join("");
  for (const [k, x, y, w, h, words] of boxes) {
    s += `<rect class="vz-box ${k}" x="${x}" y="${y}" width="${w}" height="${h}" rx="3"/>`;
    s += `<text class="vz-word" x="${x + w / 2}" y="${y + h / 2 + 3.5}" text-anchor="middle">${words}</text>`;
  }
  for (const [x, y] of sums) s += `<circle class="vz-sum" cx="${x}" cy="${y}" r="8"/><text class="vz-word" x="${x}" y="${y + 4}" text-anchor="middle">+</text>`;
  const right = Math.max(...boxes.map(([, x, , w]) => x + w), ...wires.map(([, , x2]) => x2)) + 10;
  s += `<text class="vz-word dim" x="${right - 2}" y="${lh / 2 + 4}" text-anchor="start">OUT</text>`;
  return svg(s, `0 0 ${right + 30} ${lh}`, true);
}

// ---- DIRT: a sine through the unit's curve (TYPE, DRIVE; on CRUSH DRIVE is the bit depth)
export function dirt(get, [type, drive]) {
  const t = get(type).name ?? "OFF", d = n01(get(drive)), s = (u) => Math.sin(TAU * u), k = 1 + d * 5;
  const bits = 24 - Math.trunc(((get(drive).v ?? 0) * 23 + 63) / 127), lv = Math.min(2 ** Math.max(bits - 1, 0), 12);
  const fn = {
    OFF: s, SOFT: (u) => Math.tanh(k * s(u)) / Math.tanh(k), HARD: (u) => clamp(k * s(u), -1, 1),
    FOLD: (u) => Math.sin(k * s(u) * Math.PI / 2), FUZZ: (u) => (1 - Math.exp(-k * 1.4 * Math.abs(s(u)))) * (s(u) > 0 ? 1 : -0.7),
    CRUSH: (u) => Math.round(s(Math.floor(u * (8 + lv * 4)) / (8 + lv * 4)) * lv) / lv,
  }[t] ?? s;
  return svg(axis() + line(wavePts(fn, 2, 0.82, 500), t === "OFF" ? "vz-line off" : "vz-line"));
}

// ---- the envelopes (env_pts of the Force skin: a segment's width grows with the square root of its time)
function envPts(segs, shape = 1) {
  const ws = segs.map(([t]) => Math.sqrt(Math.max(t, 0.02))), tot = ws.reduce((a, b) => a + b, 0);
  let x = 10, lv = 0; const pts = [[10, H - 8]];
  segs.forEach(([, end], i) => {
    const wpx = (W - 20) * ws[i] / tot;
    for (let j = 1; j <= 40; j++) { const u = j / 40, k = end > lv ? u ** shape : 1 - (1 - u) ** shape; pts.push([x + wpx * u, H - 8 - (H - 18) * (lv + (end - lv) * k)]); }
    x += wpx; lv = end;
  });
  return pts;
}
// ADSR: ATTACK, DECAY, SUSTAIN, RELEASE; the held part is drawn as a fixed time
export function adsr(get, [a, d, s, r]) {
  const sl = n01(get(s)), pts = envPts([[n01(get(a)) + 0.01, 1], [n01(get(d)) + 0.01, sl], [0.35, sl], [n01(get(r)) + 0.01, 0]], 0.6);
  return svg(area(pts, H - 8) + line(pts));
}
// CYCLE ENV: RISE, FALL, CURVE; LOOP draws it twice
export function cycle(get, [rise, fall, crv, mode]) {
  const c = get(crv), sh = Math.pow(2, -2 * (c.v ?? 0) / 64), once = (get(mode).name ?? "LOOP") === "ONCE";
  const one = [[n01(get(rise)) + 0.05, 1], [n01(get(fall)) + 0.05, 0]];
  const pts = envPts(once ? [...one, [0.6, 0]] : [...one, ...one], sh);
  return svg(area(pts, H - 8) + line(pts));
}
// an LFO: WAVE, RATE (more cycles), FADE (grows in), PHASE, POLARITY (UNI: above the line), LEVEL (its height)
const LFOS = { SIN: (u) => Math.sin(TAU * u), TRI: tri, SAW: saw, SQR: (u) => (frac(u) < 0.5 ? 1 : -1), "S&H": (u) => SH[Math.floor(u * 4) & 63] };
function lfoFn(get, [wv, rate, fade, phase, pol, lvl]) {
  const fn = LFOS[get(wv).name] ?? LFOS.SIN, cyc = 1 + Math.round(n01(get(rate)) * 4), fd = n01(get(fade)) * 0.7, ph = n01(get(phase)), uni = get(pol).name === "UNI";
  const level = lvl != null ? Math.max(0.12, n01(get(lvl))) : 1;
  return { cyc, f: (u, t) => { const y = fn(u + ph) * (fd > 0 ? Math.min(1, t / fd) : 1); return (uni ? (y + 1) / 2 : y) * level; } };
}
export function lfo(get, ids) {
  const { cyc, f } = lfoFn(get, ids);
  return svg(axis() + line(wavePts(f, cyc)));
}
// LFO DEST: LFO 1 over LFO 2, each its own wave
export function lfo2(get, [w1, p1, l1, w2, p2, l2]) {
  const half = (ids, top, name) => {
    const { f } = lfoFn(get, [ids[0], null, null, ids[1], null, ids[2]]);
    const pts = wavePts(f, 2, 0.75).map(([x, y]) => [x, top + y / 2]);
    return `<line class="vz-axis" x1="8" y1="${top + H / 4}" x2="${W - 8}" y2="${top + H / 4}"/>` + line(pts);
  };
  return svg(half([w1, p1, l1], 0) + half([w2, p2, l2], H / 2));
}

// ---- the arpeggiator: the order the notes of a held three-note chord come in (MODE, OCT, GATE, SWING); 16 steps
export function arp(get, [mode, oct, gate, swing]) {
  const m = get(mode).name ?? "OFF", o = clamp(get(oct).v ?? 1, 1, 4), g = 0.25 + 0.7 * n01(get(gate)), sw = n01(get(swing));
  const up = []; for (let k = 0; k < o; k++) for (const n of [0, 4, 7]) up.push(n + 12 * k);
  const dn = [...up].reverse(), r = rnd(5), top = up.at(-1);
  const seq = {
    UP: up, ORD: up, DN: dn, UPDN: [...up, ...dn.slice(1, -1)], DNUP: [...dn, ...up.slice(1, -1)], REPEAT: up.flatMap((n) => [n, n]),
    "UP+8": up.flatMap((n) => [n, n + 12]), CONV: up.flatMap((_, i) => (i % 2 ? [up[up.length - 1 - (i >> 1)]] : [up[i >> 1]])),
    DIVG: up.map((_, i) => up[(up.length >> 1) + (i % 2 ? -1 : 1) * ((i + 1) >> 1)] ?? up[0]),
    PINKY: up.flatMap((n) => [n, top]), THUMB: up.flatMap((n) => [n, 0]),
    RND: Array.from({ length: 16 }, () => up[Math.floor((r() + 1) / 2 * up.length) % up.length]),
    WALK: (() => { let i = 0; return Array.from({ length: 16 }, () => up[(i = clamp(i + (r() > 0 ? 1 : -1), 0, up.length - 1))]); })(),
  }[m] ?? up;
  const span = Math.max(12 * o, 12), sw16 = (W - 20) / 16;
  let s = "";
  for (let i = 0; i < 16; i++) {
    const x = 10 + sw16 * i + (i % 2 ? sw * sw16 * 0.5 : 0), w = sw16 * g - 2;
    if (m === "OFF") { s += `<rect class="vz-bar off" x="${f1(x)}" y="${H / 2 - 2}" width="${f1(w)}" height="4"/>`; continue; }
    const notes = m === "CHORD" ? up.slice(0, 3) : m === "SEQ" ? [12 * ((i * 5) % 3)] : [seq[i % seq.length]];
    for (const n of notes) { const y = H - 10 - (H - 24) * n / span; s += `<rect class="vz-bar" x="${f1(x)}" y="${f1(y - 5)}" width="${f1(w)}" height="10" rx="2"/>`; }
  }
  return svg(s);
}

// ---- the effects
// SENDS: how much goes to CHORUS, DELAY, REVERB
export function sends(get, ids) {
  const names = ["CHORUS", "DELAY", "REVERB"];
  let s = "";
  ids.forEach((id, i) => {
    const v = n01(get(id)), y = 18 + i * 34;
    s += `<text class="vz-word" x="6" y="${y + 13}">${names[i]}</text><rect class="vz-track" x="70" y="${y}" width="220" height="18" rx="3"/><rect class="vz-fill" x="70" y="${y}" width="${f1(220 * v)}" height="18" rx="3"/>`;
  });
  return svg(s, "0 0 300 120", true);
}
// CHORUS: the wave and its moving copies (RATE: how fast they move, DEPTH: how far)
export function chorus(get, [rate, depth]) {
  const d = n01(get(depth)), r = n01(get(rate));
  let s = axis();
  for (const k of [-1, 0, 1]) s += line(wavePts((u) => Math.sin(TAU * (u + k * d * 0.12 * Math.sin(TAU * u * (0.2 + r)))), 2, 0.8), k ? "vz-line soft" : "vz-line");
  return svg(s);
}
// DELAY: the repeats (TIME: their distance, FEEDBACK: how slowly they die, MIX: their height; PING: left and right in turn)
const BEATS = { "1/1": 4, "1/2": 2, "1/4": 1, "1/8": 0.5, "1/16": 0.25, "1/32": 0.125, "2BAR": 8, "4BAR": 16, "2T": 4 / 3, "4T": 2 / 3, "8T": 1 / 3, "16T": 1 / 6, "32T": 1 / 12, "2D": 3, "4D": 1.5, "8D": 0.75, "16D": 0.375 };
export function delay(get, [mode, time, fdbk, mix]) {
  const md = get(mode).name ?? "DIGI", beats = BEATS[get(time).name] ?? 0.5, fb = n01(get(fdbk)) * 0.95, mx = 0.3 + 0.7 * n01(get(mix));
  const dx = clamp(beats * 50, 8, 140);
  let s = axis(), a = 1, x = 14, i = 0;
  while (x < W - 6 && a > 0.04) {
    const h = (H / 2 - 8) * a * (i ? mx : 1), dir = md === "PING" && i % 2 ? 1 : -1;
    s += `<line class="vz-tap${i ? "" : " dry"}" x1="${f1(x)}" y1="${H / 2}" x2="${f1(x)}" y2="${f1(H / 2 + dir * h)}"/>`;
    x += dx; a = i ? a * fb : 1; i++;
    if (!fb && i > 1) break;
  }
  return svg(s);
}
// REVERB: the tail (SIZE: how long, DAMP: how dark it grows); the SHIMMER type (stored name SHIM) rises in pitch
export function reverb(get, [type, size, damp]) {
  const sz = n01(get(size)), dp = n01(get(damp)), shim = get(type).name === "SHIM", len = 0.25 + sz * 0.72;
  const pts = [], pts2 = [];
  for (let i = 0; i <= 300; i++) {
    const t = i / 300, env = t > len ? 0 : Math.pow(1 - t / len, 1.6), sm = 1 + Math.round(dp * 6 * t / len);
    let y = 0; for (let j = 0; j < sm; j++) y += NOISE[(i + j) % 400]; y /= sm;
    const x = 10 + (W - 20) * t; pts.push([x, H / 2 - (H / 2 - 8) * env * y]);
    if (shim) pts2.push([x, H / 2 - (H / 2 - 8) * env * 0.5 * Math.sin(TAU * t * (6 + 14 * t))]);
  }
  return svg(axis() + line(pts) + (shim ? line(pts2, "vz-line soft") : ""));
}

// ---- the stereo field: each stage's place left to right from its PAN, lit while it sounds; WIDTH under it
// stages: [name, pan, sounding (true/false)] with pan 0 .. 1; width 0 .. 2 (null: not known)
export function field(stages, width, W = 180, H = 0, small = false) {   // (W x H: the box in pixels, so the rows spread over its height and the words keep their size)
  if (small) return fieldSmall(stages, width, W, H);
  const top = 14, x0 = 8, x1 = W - 8, foot = width != null ? 44 : 14;
  const rowH = H ? Math.max(22, (H - top - foot - 8) / stages.length) : 24;
  let s = `<line class="vz-axis" x1="${(x0 + x1) / 2}" y1="${top - 6}" x2="${(x0 + x1) / 2}" y2="${f1(top + rowH * stages.length - 8)}"/>`;
  stages.forEach(([name, pan, on], i) => {
    const y = top + i * rowH, x = x0 + (x1 - x0) * clamp(pan, 0, 1);
    s += `<text class="vz-word small${on ? "" : " dim"}" x="${x0}" y="${f1(y + 2)}">${name}</text>`;
    s += `<line class="vz-track-line" x1="${x0}" y1="${f1(y + 9)}" x2="${x1}" y2="${f1(y + 9)}"/><circle class="vz-dot${on ? " on" : ""}" cx="${f1(x)}" cy="${f1(y + 9)}" r="${on ? 4.5 : 3}"/>`;
  });
  const yb = top + rowH * stages.length + 8;
  s += `<text class="vz-word small dim" x="${x0}" y="${f1(yb)}">L</text><text class="vz-word small dim" x="${x1}" y="${f1(yb)}" text-anchor="end">R</text>`;
  if (width != null) {
    const half = (x1 - x0) / 2 * clamp(width / 2, 0, 1), cx = (x0 + x1) / 2;
    s += `<text class="vz-word small" x="${x0}" y="${f1(yb + 18)}">WIDTH</text><rect class="vz-fill" x="${f1(cx - half)}" y="${f1(yb + 24)}" width="${f1(2 * half)}" height="6" rx="3"/>`;
    return svg(s, `0 0 ${W} ${f1(yb + 36)}`, true);
  }
  return svg(s, `0 0 ${W} ${f1(yb + 6)}`, true);
}

// the stereo field in one short line a stage (the one page, owner 2026-11-23): the name left, its track right; WIDTH the last line
function fieldSmall(stages, width, W, H = 0) {   // wide (the one page's STEREO FIELD): the sources left, the filters and DIRT right, WIDTH under them
  const two = W > 520, half = two ? Math.ceil(stages.length / 2) : stages.length, colW = two ? (W - 12) / 2 : W;
  const lines = half + (width != null ? 1 : 0), rh = H > 60 ? Math.min(26, (H - 4) / lines) : 10, top = 2;
  let s = "";
  stages.forEach(([name, pan, on], i) => {
    const c = two && i >= half ? 1 : 0, r = c ? i - half : i, ox = c * (colW + 12), x0 = ox + (two ? 78 : 96), x1 = ox + colW - 6;
    const y = top + r * rh + rh / 2, x = x0 + (x1 - x0) * clamp(pan, 0, 1);
    if (r === 0) s += `<line class="vz-axis" x1="${f1((x0 + x1) / 2)}" y1="${top}" x2="${f1((x0 + x1) / 2)}" y2="${f1(top + rh * (c ? stages.length - half : half))}"/>`;
    s += `<text class="vz-word small${on ? "" : " dim"}" x="${f1(ox + 2)}" y="${f1(y + 3)}">${name}</text>`;
    s += `<line class="vz-track-line" x1="${f1(x0)}" y1="${f1(y)}" x2="${f1(x1)}" y2="${f1(y)}"/><circle class="vz-dot${on ? " on" : ""}" cx="${f1(x)}" cy="${f1(y)}" r="${on ? 4 : 2.5}"/>`;
  });
  let yb = top + rh * half;
  if (width != null) {
    const ox = two ? colW + 12 : 0, x0 = ox + (two ? 78 : 96), x1 = ox + colW - 6, y = top + rh * (two ? stages.length - half : half) + rh / 2;
    const half2 = (x1 - x0) / 2 * clamp(width / 2, 0, 1), cx = (x0 + x1) / 2;
    s += `<text class="vz-word small" x="${f1(ox + 2)}" y="${f1(y + 3)}">WIDTH</text><rect class="vz-fill" x="${f1(cx - half2)}" y="${f1(y - 2.5)}" width="${f1(2 * half2)}" height="5" rx="2.5"/>`;
    yb = Math.max(yb, y + rh / 2);
  }
  return svg(s, `0 0 ${W} ${f1(yb + 2)}`, true);
}

export const PICTURES = { wave, subWave, noise, ring, multi, twin, route, dirt, adsr, cycle, lfo, lfo2, arp, sends, chorus, delay, reverb };
