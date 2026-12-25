// SPDX-License-Identifier: GPL-3.0-only
import { BACKUP_CMD, bkU32, bkR32, bkPack, bkUnpack, bkCrc } from "../fm1backup.js";
import { PS as PATS, buildPatObject, nslotOf } from "./patslot.js";
import { checkObject, LRRY_IDS, CAPS_PATCH_RECORDS, PATCH_ID, PATCH_PAGE, PATCH_PAGES, PATCH_MAX } from "./lrrybackup.js";
import { CMD, v14, rv14, cstr, rstr } from "./proto.js";
import { PUSH } from "./link.js";
import { L, ID, X, NX, descOf, xdescOf, xDefaults, clampTo, MSLOT_IDS } from "./layout.js";
import { dstOfTarget, VIRT_DESC, SUB_SLOT } from "./locks.js";
import { buildRecord, parseRecord, recordProblem, storeDefaults, FIX as REC_FIX, WORST as REC_WORST, NX as REC_NX } from "./patchrecord.js";
const fullX = (x) => { const d = xDefaults(); return x ? d.map((v, i) => x[i] ?? v) : d; };

const put16 = (b, o, v) => { b[o] = v & 255; b[o + 1] = v >> 8 & 255; };
const putName = (b, o, s) => { for (let i = 0; i < 12; i++) b[o + i] = i < s.length ? s.charCodeAt(i) : 0; };
const PIECE = 112;

export function buildPatchRecord({ name, cat = 0, values = null, ...more }) {
  return buildRecord({ name, cat, values: values ?? storeDefaults(), ...more });
}
const DEFAULT_PATTERNS = [["MORODER OCT", 16, 2], ["ACID LINE", 16, 2], ["OFFBEAT", 16, 2], ["TECHNO RUMBL", 16, 2], ["TRANCE ROLL", 16, 2], ["8TH PULSE", 16, 2], ["GLASS LOOP", 16, 2], ["BERLIN RUN", 16, 2],
  ["DETROIT STAB", 16, 2], ["FUNK 16TH", 16, 2], ["DUB HALFTIME", 16, 2], ["SKANK", 16, 2], ["GALLOP", 16, 2], ["PENTA RIFF", 16, 2], ["BOOGIE BASS", 16, 2], ["DOTTED HOOK", 16, 2], ["SUB DROP", 16, 2],
  ["TUMBAO", 16, 2], ["MOTORIK", 16, 2], ["WALK LINE", 8, 1], ["2-STEP SUB", 16, 2], ["GHOST FUNK", 16, 2], ["TRIPLET SWAY", 12, 4], ["TRANCE GATE", 16, 2], ["RAVE STABS", 16, 2], ["EP COMP", 16, 2],
  ["NEON HOOK", 16, 2], ["NIGHT CALL", 32, 2], ["PAD BREATH", 16, 2], ["DX OSTINATO", 16, 2], ["DX BELLS", 16, 2], ["SEVEN EIGHT", 14, 2]];
export function mockPatternRecord({ name, len = 16, div = 2, changed = 0 }) {
  const r = new Uint8Array(PATS.REC); r.set([PATS.USED, PATS.VER, len, div, 0, 64, 1, changed]); putName(r, 8, name);
  for (let k = 0; k < 64; k++) { const t = 20 + k * 9; if (k < len && k % 4 === 0) { r[t] = 48 + (k % 12); r[t + 4] = 1; r[t + 5] = 100; } else r[t + 4] = 2 << 3; }
  return r;
}
export function buildPatternObject(o, over = {}) {
  return buildPatObject(o, Array.from({ length: nslotOf(o) }, (_, i) => { const d = DEFAULT_PATTERNS[o * PATS.PER + i]; return mockPatternRecord({ name: d[0], len: d[1], div: d[2], ...(over[i] || {}) }); }));
}
const filler = (n, seed, magic) => { const b = Uint8Array.from({ length: n }, (_, i) => (i * 31 + seed * 7 + (i >> 4)) & 255); b.set(magic, 0); return b; };

const MENU = [
  [0, "COLOR", 0, L.PALETTES.LIST.map((p) => p.name), 0, L.PALETTES.LIST.length - 1, L.PALETTES.DEFAULT, 0],
  [3, "ANIMATION", 0, ["ON", "OFF", "IDLE"], 0, 2, 0, 0], [4, "LEDS", 0, ["OFF", "LOW", "MEDIUM", "MAX"], 0, 3, 2, 0],
  [5, "BUTTON HOLD", 0, ["0.3 s", "0.4 s", "0.5 s", "0.6 s"], 0, 3, 1, 1], [6, "KNOB ACCEL", 0, ["OFF", "ON"], 0, 1, 1, 1],
  [11, "USB SERIAL", 0, ["ON", "OFF"], 0, 1, 1, 3], [12, "CLICK", 0, ["OFF", "REC", "ON"], 0, 2, 1, 2],
  [13, "CLICK LEVEL", 0, ["LOW", "MID", "HIGH"], 0, 2, 1, 2], [14, "COUNT-IN", 0, ["OFF", "1 BAR", "2 BARS"], 0, 2, 0, 2],
  [15, "RESTORE LAST", 0, ["ON", "OFF"], 0, 1, 0, 3], [16, "SCALE LEDS", 0, ["AUTO", "OFF"], 0, 1, 0, 0],
  [17, "SCREEN OFF", 0, ["NEVER", "5 MIN", "15 MIN", "30 MIN", "60 MIN"], 0, 4, 0, 0], [19, "STEP PREVIEW", 0, ["OFF", "ON"], 0, 1, 0, 1],
  [20, "STEP KEYS", 0, ["WRITE", "ADD"], 0, 1, 0, 1], [22, "TUNE", 2, "Hz", 4153, 4662, 4400, 2],
  [28, "ARP", 0, ["OFF", "FOLLOWS PATCH", "KEEPS RUNNING"], 0, 2, 1, 4], [29, "SEQ", 0, ["OFF", "FOLLOWS PATCH", "KEEPS RUNNING"], 0, 2, 1, 4],
  [30, "EFFECTS", 0, ["OFF", "PATCH", "GLOBAL"], 0, 2, 1, 4],
  [33, "BASS MONO", 0, ["OFF", "40Hz", "50Hz", "63Hz", "80Hz", "100Hz", "125Hz", "160Hz", "200Hz", "250Hz", "315Hz", "400Hz"], 0, 11, 0, 5],
  [42, "WIDTH", 1, "%", 0, 200, 100, 5],
  [64, "HISS", 0, ["OFF", "ON"], 0, 1, 1, 5],
];
const TABS = ["DISPLAY", "CONTROL", "AUDIO", "SYSTEM", "MODULES", "MASTER", "MORPH"];
const MACRO_LIST = [["MACROS", "WIDTH"], ["MACROS", "RES DRIVE"], ["MACROS", "PAN"], ["MACROS", "FILTER SWEEP"], ["MACROS", "OSC MIX"], ["MACROS", "MOVEMENT"], ["MULTI FILTER 1/2", "MULTI CUTOFF"], ["MULTI FILTER 1/2", "MULTI RES"], ["REVERB 2/2", "REVERB MIX"], ["TEMPO", "TEMPO"]];
for (let k = 0; k < 4; k++) MENU.push([66 + k, `MACRO KNOB ${k + 1}`, 3, MACRO_LIST, 0, MACRO_LIST.length - 1, k, 6]);
const KEEP = new Set([0, 39, 40]);
const keepsOnLoad = (id) => KEEP.has(id) || (id >= 17 && id <= 32);

export function defaultPart(old) {
  const p = [];
  for (let i = 0; i < L.P_COUNT; i++) p.push(i < L.P_E0 ? L.TP[i].def : 0);
  if (old) for (let i = 0; i < L.P_COUNT; i++) if (keepsOnLoad(i)) p[i] = old.p[i];
  preselectMatrix(p);
  return { preset: 0, p, x: xDefaults() };
}
export const PRESELECT = [["AT", "SAT"], ["AENV", "REV"], ["LFO2", "SPACE"], ["CYCLE", "L1RATE"], ["RAND", "PAN"], ["KEY", "AREL"], ["VEL", "AATK"], ["MODW", "VIB"]];
export function preselectMatrix(p) {
  const sn = L.TP[ID.P_M1SRC].names, dn = L.TP[ID.P_M1SRC + 1].names, pairs = PRESELECT.map(([s, d]) => [sn.indexOf(s), dn.indexOf(d)]);
  const held = (s, d) => MSLOT_IDS.some(([a, b]) => p[a] === s && p[b] === d);
  let next = 0;
  for (const [a, b, c] of MSLOT_IDS) {
    if (p[a] !== 0 || p[b] !== 0 || p[c] !== 0) continue;
    while (next < pairs.length && held(...pairs[next])) next++;
    if (next >= pairs.length) break;
    p[a] = pairs[next][0]; p[b] = pairs[next][1]; p[c] = 0; next++;
  }
}
const storedDesc = (q, id) => (id === ID.P_TW_CUTOFF || id === ID.P_TW_RES ? L.TP[id] : descOf(q, id));

export function unitBrowse() {
  const fb = L.SOUNDS.map(([name, cat], idx) => ({ idx, name, cat }));
  while (fb.length < 128) fb.push({ idx: 0, name: "INIT", cat: 8 });
  return fb;
}
const BROWSE = unitBrowse();

const twRound = (x) => (x < 0 ? -Math.floor(-x + 0.5) : Math.floor(x + 0.5));
export class MockUnit {
  constructor({ caps = 63, playing = false, version = "L/RRY 0.2.25 bet", seed = true, savedFlags = true, patchRaw = true, scope2 = true, pat32 = false, bypassCap = true, locksCap = true, morphView = false, morphFader = true } = {}) {
    this.nparts = 1;
    this.morphFader = morphFader; this.fader = 0; this.faderOn = false; this.loudOn = false;
    this.morphView = morphView; this.shift = [new Map()];
    this.locksCap = locksCap; this.motion = []; this.bypassCap = bypassCap; this.pat32 = pat32; this.scope2 = scope2; this.savedFlags = savedFlags; this.patchRaw = patchRaw; this.prStage = null; this.version = version; this.caps = caps; this.playing = playing;
    this.objs = new Map(); this.log = []; this.fail = null; this.listed = false; this.staged = null; this.settingsSize = 584;
    this.parts = [defaultPart()];
    this.g = L.GP.map((d) => d.def); this.selected = 0; this.watching = false; this.onpush = null; this.watchTime = 0;
    this.patches = new Map();
    this.menu = MENU.map((m) => m.slice()); this.learn = []; this.steps = [0].map(() => Array.from({ length: 64 }, (_, i) => ({ index: i, n: i % 4 === 0 ? 1 : 0, notes: [i % 4 === 0 ? 48 + (i % 12) : 0, 0, 0, 0], time: i % 4 === 0 ? 0 : 2, flags: 0, vel: 100, hits: [0, 0, 0], chance: 100, ratchet: 1, nudge: 8 })));
    for (const st of this.steps) {
      Object.assign(st[8], { n: 2, notes: [55, 59, 0, 0], time: 0, vel: 90 }); Object.assign(st[9], { n: 0, notes: [0, 0, 0, 0], time: 1 }); Object.assign(st[10], { n: 0, notes: [0, 0, 0, 0], time: 1 });
      Object.assign(st[12], { flags: 2, notes: [52, 0, 0, 0] }); Object.assign(st[13], { n: 1, notes: [57, 0, 0, 0], time: 0, vel: 70 });
      Object.assign(st[4], { notes: [50, 0, 0, 0], flags: 1, vel: 127 }); Object.assign(st[14], { n: 1, notes: [60, 0, 0, 0], time: 0, ratchet: 3, chance: 60, vel: 80 });
    }
    this.objs.set(0, filler(3840, 1, [0x42, 0x4E, 0x55, 0x46])); { const o = this.objs.get(0); o[63] = 1; o[66] = 127; o[67] = 8; }
    this.objs.set(1, filler(this.settingsSize, 2, [0x34, 0x52, 0x45, 0x50]));
    if (seed) {
      for (const [slot, name, cat] of [[0, "WARM PAD", 3], [1, "SUB BASS", 1], [5, "BELL", 5], [64, "HIGH LEAD", 2]])
        this.patches.set(slot, { name, cat, ...defaultPart() });
    }
    if (caps & 4) for (let o = 0; o < PATS.NOBJ; o++) this.objs.set(21 + o, buildPatternObject(o, seed && !pat32 && o === 0 ? { 2: { name: "PAT THREE", len: 12, changed: 1 } } : {}));
  }
  recordOf(v) {
    if (!v.rec) {
      let vals = v.p.slice(); for (let i = 0; i < vals.length; i++) vals[i] = Math.max(-64, Math.min(127, vals[i]));
      v.rec = buildRecord({ name: v.name, cat: v.cat, values: vals, ext: v.x ? v.x.slice(0, REC_NX) : null });
    }
    return v.rec;
  }
  withPos(slot, v) { const b = this.recordOf(v).slice(); b[2] = slot; b[3] = v.rev ?? 0; return b; }
  setRecord(slot, bytes) {
    const r = parseRecord(bytes), old = this.patches.get(slot);
    this.patches.set(slot, { name: r.name, cat: r.cat, p: r.values.slice(), x: fullX(r.xv), preset: 0, rec: Uint8Array.from(bytes).fill(0, 2, 4), rev: old ? ((old.rev ?? 0) + 1) & 255 : 0 });
  }
  info() {
    const s = (t) => [...t].map((c) => c.charCodeAt(0)).concat(0);
    return [...s(this.version), 0, L.P_COUNT, L.G_COUNT, L.NSTEP, L.P_E0, this.nparts, 0, 0x55, 1, 9, 0x4d, 1, 64, 1, 0x42, 1, this.caps,
      0x46, 1, 8, 0, 0x53, 1, 3, 0x50, 1, 3, 0x4e, 1, this.menu.length, 0x43, 1, 16, ...(this.caps & 16 ? [0x58, 1, this.capacity & 127, this.capacity >> 7] : []), ...(this.patchRaw ? [0x5a, 1, 1] : []), ...(this.scope2 ? [0x59, 1, NX] : []), ...(this.locksCap ? [0x4c, 1, 3, 0x41, 1, 0, 1] : []), ...(this.bypassCap ? [0x5b, 1, 1] : []), ...(this.morphView ? [0x4f, 1, 1] : []), ...(this.morphFader ? [0x5c, 1, 3] : [])];
  }
  shown(t, id) { return this.parts[t].p[id] + (this.morphView ? this.shift[t].get(id) ?? 0 : 0); }
  deviceFader(t, offs) {
    const ids = new Set([...this.shift[t].keys(), ...Object.keys(offs).map(Number)]);
    this.shift[t] = new Map(Object.entries(offs).map(([k, v]) => [+k, v]));
    for (const id of ids) {
      if (t === this.selected) this.push(CMD.CHANGED, [0, id, ...v14(this.shown(t, id))]);
    }
  }
  get capacity() { return this.caps & 16 ? 128 : 48; }
  get records() { return (this.caps & CAPS_PATCH_RECORDS) !== 0; }
  has(id) {
    const pat = id >= 21 && id <= 23 && (this.caps & 4) !== 0;
    return id === 0 || id === 1 || pat;
  }
  patchBytes(slot) { const v = slot < 128 ? this.patches.get(slot) : null; return v ? this.recordOf(v).slice().fill(0, 2, 4) : null; }
  push(cmd, args) { if (this.watching && this.onpush) this.onpush(cmd, args); }
  deviceTurn(part, id, v) {
    this.parts[part].p[id] = v;
    if (part === this.selected) this.push(CMD.CHANGED, [0, id, ...v14(v)]);
  }
  demoTwinOn(q) { if (this.demoTwin && !q.p[ID.P_TWTYPE]) q.p[ID.P_TWTYPE] = 5; }
  deviceMorph(f) { this.fader = f; if (this.faderOn) this.push(CMD.MORPH_CHANGED, [f]); }
  deviceLoud(v) { if (this.loudOn) this.push(CMD.LOUD_CHANGED, [v]); }
  deviceSelect(part) { this.selected = part; this.push(CMD.RELOAD, [0, this.parts[part].preset, part]); }
  deviceLoadSlot(slot) { this.edit(CMD.UP_LOAD, [slot]); this.push(CMD.RELOAD, [0, this.parts[this.selected].preset, this.selected]); }
  devicePalette(i) { this.menu.find((m) => m[0] === 0)[6] = i; }
  deviceMenu(id, v) { this.menu.find((m) => m[0] === id)[6] = v; }
  deviceGlobalQuiet(id, v) { this.g[id] = v; }
  deviceGlobal(id, v) { this.g[id] = v; this.push(CMD.CHANGED, [1, id, ...v14(v)]); }
  async request([cmd, a], opt = {}) {
    this.log.push(`cmd ${cmd}`);
    if (cmd <= 100 && cmd !== 65 && cmd !== 66 && cmd !== 67) { const r = this.edit(cmd, a); if (r !== undefined) return r; }
    if (cmd === 1) return this.info();
    if (cmd === BACKUP_CMD.LIST && a.length === 1) {
      const pg = a[0], rc = !this.records || pg < 1 || pg > PATCH_PAGES ? 1 : !this.listed ? 5 : this.playing ? 3 : 0;
      const slots = rc ? [] : [...this.patches.keys()].filter((k) => k >= PATCH_PAGE * (pg - 1) && k < PATCH_PAGE * pg).sort((x, y) => x - y);
      return [1, rc, slots.length, ...slots.flatMap((k) => { const b = this.patchBytes(k); return [k, ...bkU32(b.length), ...bkU32(bkCrc(b))]; })];
    }
    if (cmd === BACKUP_CMD.LIST) {
      if (a.length) return [1, 1, 0];
      if (this.playing) return [1, 3, 0];
      this.listed = true;
      const ids = [0, 1, ...(this.caps & 4 ? [21, 22, 23] : [])];
      return [1, 0, ids.length, ...ids.flatMap((id) => { const v = this.objs.get(id); return [id, ...bkU32(v ? v.length : 0), ...bkU32(v && v.length ? bkCrc(v) : 0)]; })];
    }
    if (cmd === BACKUP_CMD.GET) {
      const patch = a[0] === PATCH_ID, id = a[0], off = bkR32(a, 1), n = a[6] | a[7] << 7;
      const v = patch ? (a.length === 9 && this.records ? this.patchBytes(a[8]) : null) ?? new Uint8Array(0) : this.objs.get(id) || new Uint8Array(0);
      const rc = !this.listed ? 5 : this.playing ? 3 : a.length !== (patch ? 9 : 8) || (patch ? !this.records : !this.has(id)) || !n || n > 256 || off > v.length || n > v.length - off ? 1 : 0;
      return [id, rc, ...bkU32(off), rc ? 0 : n & 127, rc ? 0 : n >> 7, ...(rc ? [] : bkPack(v.subarray(off, off + n)))];
    }
    if (cmd === BACKUP_CMD.PUT) return this.put(a);
    if (cmd >= 11 && cmd <= 14) return cmd === 12 ? [a[0], a[1], a[2], a[3], 6] : [a[0], cmd === 14 ? 0 : 6];
    throw new Error(`mock unit: unexpected command ${cmd}`);
  }
  motionCmd(a) {
    if (!this.locksCap || a[0] > 1) return undefined;
    const t = a[0], op = a[1], mine = () => this.motion.filter((e) => e.track === t), MAX = 128;
    this.motionOn ||= [1, 1];
    const reply = (rc, all) => {
      const m = all ? mine() : mine().slice(0, 64);
      return all ? [t, rc, this.motionOn[t], m.length & 127, m.length >> 7, MAX & 127, MAX >> 7, ...m.flatMap((e) => [e.step, e.tid & 127, ...v14(e.v)]), ...m.map((e) => (e.lock ? 1 : 0)), ...m.map((e) => (e.tid >= 128 ? 1 : 0))]
        : [t, rc, this.motionOn[t], m.length, 64, ...m.flatMap((e) => [e.step, e.tid & 127, ...v14(e.v)]), ...m.map((e) => (e.lock ? 1 : 0)), ...m.map((e) => (e.tid >= 128 ? 1 : 0))];
    };
    if (op === 7 && a.length === 2) return reply(0, false);
    if (op === 8 && a.length === 2) return reply(0, true);
    if (op === 1 && a.length === 3) { this.motionOn[t] = a[2] & 1; return reply(0, false); }
    if (op === 2 && a.length === 2) { this.motion = this.motion.filter((e) => e.track !== t); return reply(0, false); }
    if (op === 6 && a.length === 3) { this.motion = this.motion.filter((e) => e.track !== t || !e.lock || (a[2] < 64 && e.step !== a[2])); return reply(0, false); }
    const wide = op === 9 || op === 10 || op === 11, del = op === 4 || op === 10, set = op === 3 || op === 5 || op === 9 || op === 11;
    if (!del && !set) return undefined;
    const step = a[2], tid = wide ? 128 * a[4] + a[3] : a[3], o = wide ? 5 : 4;
    if (del) { this.motion = this.motion.filter((e) => !(e.track === t && e.step === step && e.tid === tid)); return reply(0, false); }
    const v = rv14(a, o), lock = op === 5 || op === 11, dst = dstOfTarget(tid), q = this.parts[t];
    const d = tid >= 192 ? VIRT_DESC : tid === 128 + SUB_SLOT ? xdescOf(q, SUB_SLOT) : tid < 128 ? descOf(q, tid) : null;
    if (step > 63 || !dst || !d || v < d.min || v > d.max || v < -64) return reply(1, false);
    const i = this.motion.findIndex((e) => e.track === t && e.step === step && e.tid === tid);
    if (i < 0 && this.motion.length >= MAX) return reply(2, false);
    const rec = { track: t, step, tid, v, lock };
    if (i < 0) this.motion.push(rec); else this.motion[i] = rec;
    return reply(0, false);
  }
  edit(cmd, a) {
    const P = L.P_COUNT, G = L.G_COUNT, part = () => this.parts[this.selected];
    const dump = (t, raw = false) => [...v14(0).slice(0, 0), ...Array.from({ length: P }, (_, i) => v14(raw ? this.parts[t].p[i] : this.shown(t, i))).flat()];
    switch (cmd) {
      case CMD.PING: return [0];
      case CMD.WATCH: this.watching = !!(a[0] & 1); this.watchBits = a[0] & (this.morphView ? 7 : 3); return [this.watchBits];
      case CMD.TRACK:
        if (a.length) { if (a[0] >= this.nparts) return undefined; this.selected = a[0]; }
        return [this.selected, this.nparts, ...[0].flatMap((t) => { const q = this.parts[t]; return [0, q.preset, ...v14(q.p[0]), q.p[40], 0]; })];
      case CMD.TRACK_DUMP: { const t = a[0]; if (t >= this.nparts) return undefined; const q = this.parts[t]; return [t, 0, q.preset, ...dump(t, this.morphView && a[1] === 1), ...(this.noSlot ? [] : [q.slot != null ? 1 : 0, q.slot ?? 0])]; }
      case CMD.DUMP: return [0, part().preset, ...dump(this.selected), ...this.g.flatMap((x) => v14(x))];
      case CMD.GET:
        if (a[0] > 2) return undefined;
        if (a[0] === 2) return this.scope2 && a[1] < NX ? [2, a[1], ...v14(part().x[a[1]])] : undefined;
        return a[0] ? [1, a[1], ...v14(this.g[a[1]])] : [0, a[1], ...v14(this.shown(this.selected, a[1]))];
      case CMD.SET: return a[0] > 2 ? undefined : this.setScoped(a[0], a[1], rv14(a, 2));
      case CMD.TRACK_PARAM: {
        const t = a[0], id = a[1], sb = a.length & 1 ? a[a.length - 1] : 0;
        const raw = this.morphView && (sb & 4) !== 0, sc = raw ? sb & ~4 : sb;
        if (t >= this.nparts || (sc !== 0 && sc !== 2) || id >= (sc === 2 ? NX : P) || a.length > 5 || (sc === 2 && !this.scope2)) return undefined;
        const q = this.parts[t];
        if (sc === 2) {
          if (a.length === 5) this.putX(q, id, rv14(a, 2), t === this.selected);
          return [t, id, ...v14(q.x[id]), 2];
        }
        const off = raw ? 0 : this.shown(t, id) - q.p[id];
        if (a.length >= 4) this.putP(q, id, rv14(a, 2) - off, t === this.selected);
        return [t, id, ...v14(raw ? q.p[id] : this.shown(t, id)), ...(a.length & 1 ? [sb] : [])];
      }
      case CMD.DESC: {
        if (a[0] > 2 || (a[0] === 2 && !(this.scope2 && a[1] < NX))) return undefined;
        const d = a[0] === 2 ? xdescOf(part(), a[1]) : a[0] ? L.GP[a[1]] : descOf(part(), a[1]);
        return [a[0], a[1], d.fmt, ...v14(d.min), ...v14(d.max), ...v14(d.def), ...cstr(d.label), ...cstr(d.unit || ""), ...(d.names ? d.names.flatMap(cstr) : [])];
      }
      case CMD.NAMES: return [0, L.SOUNDS.length, ...L.SOUNDS.flatMap(([n]) => cstr(n))];
      case CMD.PRESET: { this.fader = 0; const q = defaultPart(part()); q.preset = a[1]; const r = BROWSE.findIndex((f) => f.idx === a[1]); q.slot = r >= 0 && !this.patches.has(r) ? r : null; this.demoTwinOn(q); this.parts[this.selected] = q; return [0, a[1]]; }
      case CMD.UP_LIST: {
        const start = a[0], count = Math.min(a[1], 16, 128 - start), rows = [], cats = [], saved = [];
        for (let i = 0; i < count; i++) {
          const v = this.patches.get(start + i), f = BROWSE[start + i];
          rows.push([1, 0, ...cstr(v ? v.name : f.name)]); cats.push(v ? v.cat : f.cat); saved.push(v ? 1 : 0);
        }
        return [start, count, 127, ...rows.flat(), ...cats, ...(this.savedFlags ? saved : [])];
      }
      case CMD.UP_LOAD: {
        if (a[0] > 127) return [a[0], 1];
        this.fader = 0;
        const v = this.patches.get(a[0]);
        if (!v) { const f = BROWSE[a[0]], q = defaultPart(part()); q.preset = f.idx; q.slot = a[0]; this.demoTwinOn(q); this.parts[this.selected] = q; return [a[0], 0]; }
        const cur = part(), kept = (i) => i === 0 || i === 39 || i === 40 || (i >= 17 && i <= 32 && i !== 28) || i === 81 || i === 82 || i === 94;
        const q = { ...defaultPart(cur), p: v.p.map((x, i) => (kept(i) ? cur.p[i] : x)), x: fullX(v.x) };
        preselectMatrix(q.p);
        q.slot = a[0]; this.demoTwinOn(q); this.parts[this.selected] = q; return [a[0], 0];
      }
      case CMD.UP_STORE: {
        if (this.playing || a[0] > 127) return [a[0], 2];
        const [nm] = rstr(a, 1), q = part();
        if (nm.length > 12) return [a[0], 1];
        this.patches.set(a[0], { name: nm || `PATCH ${String(a[0] + 1).padStart(2, "0")}`, cat: 8, p: q.p.map((v, i) => (i === ID.P_LEVEL ? L.TP[i].def : v)), x: q.x.slice(), preset: q.preset, rev: (this.patches.get(a[0])?.rev ?? -1) + 1 & 255 });
        q.slot = a[0]; this.log.push(`store ${a[0]}`); return [a[0], 0];
      }
      case CMD.UP_ERASE:
        if (a[0] > 127) return [a[0], 1];
        if (!this.patches.has(a[0])) return [a[0], 0];
        if (this.playing) return [a[0], 2];
        this.patches.delete(a[0]); this.log.push(`restore ${a[0]}`); return [a[0], 0];
      case CMD.UP_GET: {
        if (a.length !== 1 || a[0] > 127) return undefined;
        const v = this.patches.get(a[0]), f = BROWSE[a[0]], e = v || { name: f.name, cat: f.cat, p: defaultPart().p };
        return [a[0], 1, 0, ...cstr(e.name), ...e.p.flatMap(v14), ...new Array(32).fill(0), 0, e.cat, v ? 1 : 0];
      }
      case CMD.UP_PUT: {
        const n = L.P_COUNT, [nm, at] = rstr(a, 2), end = at + 2 * n + 32, ret = (rc) => [a[0], rc];
        if (a[0] > 127 || !/^[ -~]{1,12}$/.test(nm) || (a.length !== end && !((a.length === end + 17 || a.length === end + 18) && a[end] === 0))) return ret(1);
        const vals = Array.from({ length: n }, (_, i) => rv14(a, at + 2 * i));
        if (vals.some((x) => x < -64 || x > 127)) return ret(1);
        if (this.playing) return ret(2);
        this.patches.set(a[0], { name: nm, cat: a.length === end + 18 ? a[end + 17] : 0, p: vals, preset: 0, rev: (this.patches.get(a[0])?.rev ?? -1) + 1 & 255 });
        this.log.push(`put ${a[0]}`); this.listed = false; return ret(0);
      }
      case CMD.PATCH_RAW: return this.patchRaw ? this.rawCmd(a) : undefined;
      case CMD.MENU_DESC: {
        const m = this.menu[a[0]]; if (!m) return [a[0], 127];
        if (a.length === 3) { if (m[2] !== 3) return undefined; const from = rv14(a, 1); return [...a, ...m[3].slice(from, from + 4).flatMap(([p, n], i, r) => [...cstr(i && r[i - 1][0] === p ? "" : p), ...cstr(n)])]; }
        return [a[0], m[0], m[2], ...v14(m[6]), ...v14(m[4]), ...v14(m[5]), ...cstr(m[1]), ...(m[2] === 0 ? m[3].flatMap(cstr) : m[2] === 3 ? cstr(m[3][m[6]][1]) : cstr(m[3])), m[7], ...cstr(TABS[m[7]])];
      }
      case CMD.MENU_SET: {
        const m = this.menu.find((x) => x[0] === a[0]); if (!m) return [1, a[0], ...v14(rv14(a, 1))];
        const was = m[6];
        m[6] = Math.min(m[5], Math.max(m[4], rv14(a, 1)));
        if (m[2] === 3) for (const o of this.menu) if (o !== m && o[2] === 3 && o[6] === m[6]) o[6] = was;
        return [0, m[0], ...v14(m[6])];
      }
      case CMD.LOUD: if (!this.morphFader || a.length !== 1 || a[0] > 1) return undefined; this.loudOn = !!a[0]; return [0];
      case CMD.MORPH: {
        if (!this.morphFader || a.length > 1 || (a.length === 1 && a[0] > 127)) return undefined;
        if (a.length === 1) this.fader = a[0];
        this.faderOn = true; return [this.fader];
      }
      case CMD.BYPASS: {
        if (!this.bypassCap) return undefined;
        if (a[0] === 0 && a.length === 1) { const m = this.parts.map((q) => q.byp | 0); return [0, m[0] & 127, m[0] >> 7 & 127, m[1] & 127, m[1] >> 7 & 127, this.bypG | 0]; }
        if (a[0] === 1 && a.length === 4 && a[1] < 2) { const m = ((a[2] & 127) | (a[3] & 127) << 7) & 2047; this.parts[a[1]].byp = m; return [1, a[1], m & 127, m >> 7]; }
        if (a[0] === 2 && a.length === 2) { this.bypG = a[1] & 31; return [2, this.bypG]; }
        return undefined;
      }
      case CMD.MOTION: return this.motionCmd(a);
      case CMD.LEARN_GET: return this.learnReply(false);
      case CMD.LEARN_SET: {
        if (a[0] === 2) this.learn = [];
        else if (a[0] === 1) this.learn = this.learn.filter((x) => x.cc !== a[1]);
        else if (a[0] === 0) {
          if ([0, 1, 6, 11, 32, 38, 64].includes(a[1]) || a[1] > 127) return [1, ...this.learnReply(false)];
          this.learn = this.learn.filter((x) => x.cc !== a[1] && !(x.track === a[2] && x.id === a[3]));
          if (this.learn.length >= 16) return [5, ...this.learnReply(false)];
          this.learn.push({ cc: a[1], track: a[2], id: a[3] });
        }
        return [0, ...this.learnReply(false)];
      }
      case CMD.TRACK_STEP: return a[0] >= this.nparts ? undefined : this.stepCmd(a[0], a[0], a.slice(1), 1);
      case CMD.STEP_GET: case CMD.STEP_SET: return this.stepCmd(this.selected, this.selected, a, 0);
      default: return undefined;
    }
  }
  rawCmd(a) {
    const op = a[0], slot = a[1], ret = (rc) => [op, slot ?? 127, rc];
    if (a.length < 2) return [a[0] ?? 127, 127, 1];
    if (op === 0 || op === 1) {
      const v = slot < 128 ? this.patches.get(slot) : null, bytes = v ? this.recordOf(v).slice().fill(0, 2, 4) : null;
      if (op === 0) {
        const rc = slot >= 128 || a.length !== 2 ? 1 : 0;
        return [0, slot, rc, bytes ? 1 : 0, ...(bytes ? [bytes.length & 127, bytes.length >> 7] : [0, 0]), ...bkU32(bytes ? bkCrc(bytes) : 0)];
      }
      const off = a[2] | a[3] << 7, n = a[4], rc = a.length !== 5 || slot >= 128 || !bytes || !n || n > PIECE || off > bytes.length || n > bytes.length - off ? 1 : 0;
      return [1, slot, rc, off & 127, off >> 7, rc ? 0 : n, ...(rc ? [] : bkPack(bytes.subarray(off, off + n)))];
    }
    if (op < 2 || op > 5 || slot >= 128) return ret(1);
    if (this.fail && this.fail.cmd === 84 && this.fail.op === op) return ret(this.fail.rc);
    if (op === 2) {
      const len = a[2] | a[3] << 7;
      if (a.length !== 9 || a[8] > 15 || len < REC_FIX || len > REC_WORST) return ret(1);
      if (this.playing) return ret(3);
      this.prStage = { slot, len, crc: bkR32(a, 4), bytes: new Uint8Array(len), pos: 0 }; this.staged = null;
      return ret(0);
    }
    const st = this.prStage;
    if (!st || st.slot !== slot) return ret(5);
    if (op === 5) { this.prStage = null; return ret(a.length === 2 ? 0 : 1); }
    if (op === 3) {
      const off = a[2] | a[3] << 7, nb = a.length - 4;
      if (a.length < 6 || off !== st.pos) return ret(1);
      let bytes; try { bytes = bkUnpack(a.slice(4), Math.floor(nb / 8) * 7 + Math.max(0, nb % 8 - 1)); } catch { return ret(1); }
      if (!bytes.length || bytes.length > PIECE || bytes.length > st.len - st.pos) return ret(1);
      if (this.playing) return ret(3);
      st.bytes.set(bytes, st.pos); st.pos += bytes.length;
      return ret(0);
    }
    if (a.length !== 2) return ret(1);
    if (this.playing) return ret(3);
    this.prStage = null;
    if (st.pos !== st.len || bkCrc(st.bytes) !== st.crc) return ret(2);
    if (recordProblem(st.bytes)) return ret(1);
    this.setRecord(slot, st.bytes);
    this.log.push(`raw write ${slot}`); this.listed = false;
    return ret(0);
  }
  stepCmd(t, trackByte, a, withTrack) {
    const s = this.steps[t]?.[a[0]]; if (!s || a[0] > 63) return undefined;
    if (a.length > 1) {
      const noReply = () => { throw new Error("mock unit: no reply (a bad step)"); };
      if (a.length < 9 || a.length > 15 || a.some((x) => !(x >= 0 && x <= 127))) noReply();
      const [, n, n0, n1, n2, n3, time, flags, vel] = a, hits = a.length >= 12 ? a.slice(9, 12) : s.hits, chance = a.length >= 13 ? a[12] : s.chance, ratchet = a.length >= 14 ? a[13] : s.ratchet, nudge = a.length >= 15 ? a[14] : s.nudge;
      if (n > 4 || time > 2 || chance > 100 || ratchet < 1 || ratchet > 4 || nudge > 15) noReply();
      Object.assign(s, { n, notes: [n0, n1, n2, n3], time, flags, vel, hits, chance, ratchet, nudge });
      this.log.push(`step ${t}:${s.index}`);
    }
    return [...(withTrack ? [trackByte] : []), s.index, s.n, ...s.notes, s.time, s.flags, s.vel, ...s.hits, s.chance, s.ratchet, s.nudge];
  }
  deviceStep(part, i, patch) { Object.assign(this.steps[part][i], patch); this.push(CMD.STEP_CHANGED, [i, part]); }
  learnReply() { const r = [16]; for (let i = 0; i < 16; i++) { const e = this.learn[i]; r.push(...(e ? [1, e.cc, e.track, e.id] : [0, 0, 0, 0])); } return r; }
  setScoped(scope, id, v) {
    if (scope === 1) {
      if (id >= L.G_COUNT) return undefined;
      this.g[id] = clampTo(L.GP[id], v); return [1, id, ...v14(this.g[id])];
    }
    if (scope === 2) {
      if (!this.scope2 || id >= NX) return undefined;
      const q = this.parts[this.selected]; this.putX(q, id, v, false); return [2, id, ...v14(q.x[id])];
    }
    const q = this.parts[this.selected]; this.putP(q, id, v, false); return [0, id, ...v14(q.p[id])];
  }
  putP(q, id, v, push) {
    if (id === ID.P_TWTYPE) { this.twinType(q, clampTo(L.TP[id], v), push); return; }
    const d = storedDesc(q, id); if (d.max > d.min) q.p[id] = clampTo(d, v);
  }
  putX(q, k, v, push) {
    const d = xdescOf(q, k); if (!(d.max > d.min)) return;
    v = clampTo(d, v);
    if (k === X.X_LINK) this.twinLink(q, v, push); else q.x[k] = v;
  }
  twinLink(q, on, push) {
    const knob = Math.min(Math.max(q.p[ID.P_MF_CUTOFF], 0), 82), c = q.p[ID.P_TW_CUTOFF];
    on = on ? 1 : 0;
    if (on !== (q.x[X.X_LINK] ? 1 : 0) && q.p[ID.P_TWTYPE] !== L.TW.COMB) q.p[ID.P_TW_CUTOFF] = on ? Math.min(36, Math.max(-36, twRound((c - knob) * 5423 / 4096))) : Math.min(82, Math.max(0, knob + twRound(Math.min(36, Math.max(-36, c)) * 3093 / 4096)));
    q.x[X.X_LINK] = on;
    if (push && this.parts[this.selected] === q) this.push(CMD.CHANGED, [0, ID.P_TW_CUTOFF, ...v14(q.p[ID.P_TW_CUTOFF])]);
  }
  twinType(q, type, push) {
    if ((q.p[ID.P_TWTYPE] === L.TW.COMB) !== (type === L.TW.COMB)) {
      q.p[ID.P_TW_RES] = 0; q.p[ID.P_TW_CUTOFF] = type === L.TW.COMB || q.x[X.X_LINK] ? 0 : 82;
      if (push && this.parts[this.selected] === q) { this.push(CMD.CHANGED, [0, ID.P_TW_RES, ...v14(0)]); this.push(CMD.CHANGED, [0, ID.P_TW_CUTOFF, ...v14(q.p[ID.P_TW_CUTOFF])]); }
    }
    q.p[ID.P_TWTYPE] = type;
  }
  deviceTurnX(part, k, v) {
    this.parts[part].x[k] = v;
    if (part === this.selected) this.push(CMD.CHANGED, [2, k, ...v14(v)]);
  }
  put(a) {
    const [op, id] = a, ret = (rc) => [op, id, rc];
    if (this.fail && this.fail.id === id && this.fail.op === op) return ret(this.fail.rc);
    if (op === 0) {
      if (id === PATCH_ID) {
        const size = bkR32(a, 2), crc = bkR32(a, 7), slot = a[12];
        if (!this.records || a.length !== 13 || a[6] > 15 || a[11] > 15 || slot >= 128 || (size && (size < REC_FIX || size > PATCH_MAX))) return ret(1);
        if (this.playing) return ret(3);
        this.staged = { id, slot, size, crc, bytes: new Uint8Array(size), pos: 0 };
        return ret(0);
      }
      if (!LRRY_IDS.includes(id) || !this.has(id)) return ret(1);
      const size = bkR32(a, 2), crc = bkR32(a, 7);
      const bad = size > 3840 || (id === 0 && size !== 3840) || (id === 1 && size !== this.settingsSize) ||
        (id >= 21 && id <= 23 && size && (size < 8 || size > 3584));
      if (bad) return ret(1);
      if (this.playing) return ret(3);
      this.staged = { id, size, crc, bytes: new Uint8Array(size), pos: 0 };
      return ret(0);
    }
    const st = this.staged;
    if (!st || st.id !== id) return ret(5);
    if (op === 3) { this.staged = null; return ret(0); }
    if (op === 1) {
      const off = bkR32(a, 2);
      if (off !== st.pos) return ret(1);
      const piece = a.slice(7), n = Math.min(256, st.size - st.pos);
      let bytes; try { bytes = bkUnpack(piece, n); } catch { return ret(1); }
      st.bytes.set(bytes, st.pos); st.pos += n;
      return ret(0);
    }
    if (op === 2) {
      this.staged = null;
      if (st.pos !== st.size || (st.size ? bkCrc(st.bytes) : 0) !== st.crc) return ret(2);
      if (id === PATCH_ID) {
        if (st.size && recordProblem(st.bytes)) return ret(2);
        if (st.size) { this.setRecord(st.slot, st.bytes); this.log.push(`write patch ${st.slot}`); } else { this.patches.delete(st.slot); this.log.push(`remove patch ${st.slot}`); }
        this.listed = false;
        return ret(0);
      }
      if (checkObject(id, st.bytes)) return ret(2);
      this.log.push(`write ${id}`);
      if (st.size) this.objs.set(id, st.bytes); else if (id >= 21 && id <= 23) this.objs.set(id, buildPatternObject(id - 21)); else this.objs.delete(id);
      this.listed = false;
      return ret(0);
    }
    return ret(1);
  }
}
const CATS = ["-", "BASS", "LEAD", "PAD", "PLUCK", "KEYS", "PERC", "FX", "OTHER", "ARP"];

export class MockLink {
  constructor(unit, delay = 0) { this.unit = unit; this.delay = delay; this.onpush = null; this.closed = false; unit.onpush = (c, a) => { if (PUSH.has(c)) this.onpush?.(c, a); }; }
  async request(r, opt) {
    if (this.closed) throw new Error("The connection is closed");
    if (this.delay) await new Promise((res) => setTimeout(res, this.delay));
    return this.unit.request(r, opt);
  }
  keepAlive() {}
  close() { this.closed = true; this.unit.watching = false; }
}
