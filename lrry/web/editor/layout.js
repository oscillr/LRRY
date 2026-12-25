// SPDX-License-Identifier: GPL-3.0-only
import LAYOUT from "./layout.json" with { type: "json" };

export const L = LAYOUT;
for (const d of [L.TP[48]]) if (d?.names && d.min > 0 && d.names[0] === "-" && d.names.length === d.max - d.min + 1) d.names = d.names.slice(1).concat(d.names.length === 2 && d.names[1] === "12dB" ? ["24dB"] : []);
export const ID = L.ID;
export const P_E0 = L.P_E0;
export const NPART = 1;
export const partWord = () => "THE SOUND";

export const NX = L.NX ?? 0;
export const XW_BASE = L.XW_BASE ?? 128;
export const X = { ...(L.XID ?? {}), X_AMPSAT: 15, X_FE_BLND: 16, X_FE_DRV: 17, X_FE_MF_RES: 18, X_CYTW: 19, X_CYPAN: 20, X_CYPIT: 21, X_L2TWR: 22, X_L2MOD: 23, X_L2BLND: 24, X_L1LVL: 25, X_L2LVL: 26, X_STRUM: 27,
  X_O1MODEL: 28, X_O1COARSE: 29, X_O1FINE: 30, X_O1LVL: 31, X_O1PAN: 32, X_O1BUS: 33, X_O1P1: 34, X_O1P2: 35, X_O1P3: 36,
  X_O2MODEL: 37, X_O2COARSE: 38, X_O2FINE: 39, X_O2LVL: 40, X_O2PAN: 41, X_O2BUS: 42, X_O2P1: 43, X_O2P2: 44, X_O2P3: 45,
  X_NZLVL: 46, X_NZPAN: 47, X_NZBUS: 48, X_RGLVL: 49, X_RGPAN: 50, X_RGBUS: 51, X_MF_PAN: 52, X_TW_PAN: 53,
  X_DATYPE: 54, X_DAPAN: 55, X_DALVL: 56, X_DBTYPE: 57, X_DBDRV: 58, X_DBPAN: 59, X_DBLVL: 60, X_FE_PIT: 61, X_SUBPAN: 62, X_NZTYPE: 63 };
export const xDefaults = () => (L.XTP ?? []).map((d) => d.def);
const LPD = [[], [], [], ["WIDTH"], ["RATIO"], ["DETUNE", "SAWS", "SPREAD"], ["RATIO", "INDEX"], ["AMOUNT"]];
const LPD_FMT = { 4: (v) => ((10 + Math.trunc((v * 70 + 63) / 127)) / 10).toFixed(1), 6: (v) => { const x = 5 + Math.trunc((v * 75 + 63) / 127); return (x / 10).toFixed(1); } };
const lpdTexts = (model, i) => {
  const f = model === 4 && i === 0 ? LPD_FMT[4] : model === 6 && i === 0 ? LPD_FMT[6] : model === 5 && i === 1 ? (v) => String(1 + Math.trunc((v * 6 + 63) / 127)) : null;
  return f ? Array.from({ length: 128 }, (_, v) => f(v)) : null;
};
const lpdMemo = new Map();
export const oscControls = (model) => LPD[Math.min(Math.max(model | 0, 0), 7)].length;
export const oscControlName = (part, o2, i) => LPD[Math.min(Math.max(part.p[XW_BASE + (o2 ? X.X_O2MODEL : X.X_O1MODEL)] | 0, 0), 7)][i] ?? null;
export function xdescOf(part, k) {
  const o1 = k >= X.X_O1P1 && k <= X.X_O1P3, o2 = k >= X.X_O2P1 && k <= X.X_O2P3;
  if (o1 || o2) {
    const m = Math.min(Math.max((part?.x?.[o2 ? X.X_O2MODEL : X.X_O1MODEL] ?? 0) | 0, 0), 7), i = k - (o2 ? X.X_O2P1 : X.X_O1P1), name = LPD[m][i];
    if (name) {
      const key = `${m}|${i}`; let d = lpdMemo.get(key);
      if (!d) { const texts = lpdTexts(m, i); d = { ...L.XTP[k], label: name, ...(texts ? { texts } : {}) }; lpdMemo.set(key, d); }
      return d;
    }
  }
  if (part?.x?.[X.X_CYSYNC] && (k === X.X_CYRISE || k === X.X_CYFALL)) return L.XSYNC[k - X.X_CYRISE];
  return L.XTP[k];
}
export const twinComb = (part) => part.p[ID.P_TWTYPE] === L.TW?.COMB;
export const twinLinked = (part) => (part.x?.[X.X_LINK] ?? L.XTP?.[X.X_LINK]?.def ?? 1) !== 0;
export function twDesc(part, id) {
  const T = L.TW, comb = twinComb(part);
  if (!T) return L.TP[id];
  if (id === ID.P_TW_CUTOFF) return comb ? T.TUNE : twinLinked(part) ? T.OFFSET : T.CUTOFF;
  return comb ? T.FDBK : T.RES;
}

export function descOf(part, id) {
  const p = part.p;
  if ((id === ID.P_TW_CUTOFF || id === ID.P_TW_RES) && L.TW) return twDesc(part, id);
  if (p[ID.P_ESYNC]) {
    if (id === ID.P_ATK) return L.ESYNC[0];
    if (id === ID.P_DEC) return L.ESYNC[1];
    if (id === ID.P_REL) return L.ESYNC[2];
    if (id === ID.P_FE_ATK) return L.ESYNC[3];
    if (id === ID.P_FE_DEC) return L.ESYNC[4];
    if (id === ID.P_FE_REL) return L.ESYNC[5];
  }
  return L.TP[id];
}
export const gdesc = (id) => L.GP[id];
export const dlyMode = (g) => ((g?.[ID.G_DMODE] | 0) >= 1 ? 1 : 0);
let modeDesc = null;
export const gdescOf = (g, id) => {
  if (id === ID.G_DMODE) return (modeDesc ??= { ...L.GP[id], names: L.DMD.full });
  return L.GP[id];
};
export function dmdAfterMode() {
  return { depth: null, auto: false };
}
export const shimShown = () => false;
export function ginert(g, id) {
  if (id === ID.G_SHPITCH || id === ID.G_SHMOD) return "TYPE";
  return id === ID.G_PINGSPREAD && dlyMode(g) === 0 ? L.DMD.why[0] : null;
}

export function valueText(d, v) {
  if (d.zeroText != null && v === 0) return { val: d.zeroText, unit: "" };
  if (d.blend) {
    if (v <= d.min) return { val: "MULTI", unit: "" };
    if (v >= d.max) return { val: "TWIN", unit: "" };
    return v === 0 ? { val: "BOTH", unit: "" } : { val: `${v < 0 ? "MULTI" : "TWIN"} ${Math.trunc(Math.abs(v) * 100 / (v < 0 ? 64 : 63))}%`, unit: "" };
  }
  if (d.texts) return { val: d.texts[v - d.min] ?? String(v), unit: "" };
  if (d.names) return { val: d.names[v - d.min] ?? String(v), unit: "" };
  if (d.fk >= 0) { const t = L.FMTS[d.fk][v - d.min]; if (t) return { val: panText(String(t[0]).replace(/\n/g, " ")), unit: t[1] }; }
  return { val: String(v), unit: d.unit || "" };
}
const panText = (t) => (t === "CENTER" ? ">C<" : t.replace(/^([LR]) (\d+)$/, "$1$2"));
export const isEnum = (d) => !!d.names;
export const clampTo = (d, v) => Math.min(d.max, Math.max(d.min, v));
export const enumOrder = (d) => d.order || Array.from({ length: d.max - d.min + 1 }, (_, i) => d.min + i);
export const unusedLabel = (d) => !d.label || d.label[0] === "-";

export function inertReason(part, id) {
  const p = part.p;
  if (id === ID.P_DA_DRIVE) return slotWhy(part, X.X_DATYPE + 1000);
  if (id === 96) return slotWhy(part, X.X_DATYPE + 1000);
  if (id === 97) return slotWhy(part, X.X_DBLVL);
  if (id === ID.P_TW_CUTOFF || id === ID.P_TW_RES || id === ID.P_BLEND) return twinWhy(part, id);
  if (id >= P_E0) return unusedLabel(descOf(part, id)) ? "UNUSED" : null;
  if (id === ID.P_LRATE && p[ID.P_LSYNC]) return "SYNC ON";
  if (id === ID.P_L2RATE && p[ID.P_L2SYNC]) return "SYNC ON";
  return null;
}
export const V = { POLY: 0, MONO: 1, LEGATO: 2, UNISON: 3 };
export function voiceWhy(part, id) {
  const p = part.p, vm = p[ID.P_VOICE] | 0;
  if (id === 42 && vm === V.POLY) return "VOICE POLY";
  if (id === 44 && vm !== V.UNISON) return "VOICE NOT UNISON";
  if (id === ID.P_GLMODE && !(p[ID.P_GLIDE] > 0)) return "GLIDE 0";
  if (id === 95 && (vm === V.MONO || vm === V.LEGATO)) return "VOICE ONE VOICE";
  if (id === 87 && (p[ID.P_AMODE] | 0) !== 15) return "ARP NOT SEQUENCE";
  return null;
}
export const twinX = (k) => `x${k}`;
export function slotWhy(part, k) {
  const x = (n) => part.x?.[n] ?? L.XTP?.[n]?.def ?? 0;
  if (k > X.X_ROUTE && k <= X.X_TW_LFO2) return twinWhy(part, twinX(k));
  if (k === X.X_DATYPE + 1000 || k === X.X_DAPAN || k === X.X_DALVL) return x(X.X_DATYPE) ? null : "DIRT A OFF";
  if (k === X.X_DBDRV || k === X.X_DBLVL || k === X.X_DBPAN) return x(X.X_DBTYPE) ? null : "DIRT B OFF";
  if (k === X.X_TW_PAN) return part.p[ID.P_TWTYPE] ? null : "TWIN OFF";
  if (k >= X.X_O1P1 && k <= X.X_O1P3) return k - X.X_O1P1 < oscControls(x(X.X_O1MODEL)) ? null : "MODEL";
  if (k >= X.X_O2P1 && k <= X.X_O2P3) return k - X.X_O2P1 < oscControls(x(X.X_O2MODEL)) ? null : "MODEL";
  return null;
}
export function twinWhy(part, ref) {
  if (ref === ID.P_TWTYPE) return null;
  if (!part.p[ID.P_TWTYPE]) return "TWIN OFF";
  return twinComb(part) && (ref === twinX(X.X_LINK) || ref === twinX(X.X_TW_KTRK)) ? "TWIN COMB" : null;
}
const LAYOUT_FLOW = [
  "A: DIRT A > MULTI | B: DIRT B > TWIN", "A: DIRT A > MULTI, + B > TWIN > DIRT B", "A: DIRT A > MULTI | B: TWIN > DIRT B",
  "A: MULTI > DIRT A | B: TWIN > DIRT B", "A: MULTI | B: TWIN, + > DIRT A > DIRT B", "A: MULTI, + B > TWIN > DIRT A > DIRT B",
  "A: MULTI | B: TWIN | A+B: DIRT A, + > DIRT B", "A: DIRT A | B: DIRT B | A+B: MULTI, + > TWIN", "A: MULTI | B: TWIN | A+B: DIRT A | A+B: DIRT B, +"];
export function twinFlow(part) {
  const v = part.x?.[X.X_ROUTE] ?? 0;
  return (LAYOUT_FLOW[v] ?? LAYOUT_FLOW[0]) + " > AMP";
}

export function strumWhy(part, menu) {
  const p = part.p;
  if (!p[ID.P_CHRD ?? 81]) return "CHORD OFF";
  if ((p[ID.P_VOICE] | 0) !== V.POLY) return "VOICE ONE NOTE";
  const am = p[ID.P_AMODE] | 0, arpOff = !am || modOff(menu, 28) || (am === 15 && modOff(menu, 29));
  return arpOff ? null : "ARP ON";
}
const MOD_IDS = { 28: [17, 18, 19, 20, 21, 22, 23, 24, 86, 87], 29: [30, 31], 30: [34, 35, 36] };
const MOD_GLOBAL_SENDS = [10, 11, 4, 5, 6, 7, 25, 12, 13, 15, 24, 8, 9, 21, 26, 17];
const modOff = (menu, mid) => { const m = menu?.find((x) => x.id === mid); return !!m && m.names?.[m.value - m.min] === "OFF"; };
export function modulesWhy(menu, id, part = null) {
  if (!menu) return null;
  if (part == null) return MOD_GLOBAL_SENDS.includes(id) && modOff(menu, 30) ? "MODULES SENDS" : null;
  if (MOD_IDS[28].includes(id)) {
    if (id === 23 && part.p[23] !== 1) return null;
    if (modOff(menu, 28)) return "MODULES ARP";
    return modOff(menu, 29) && part.p[ID.P_AMODE] === 15 ? "MODULES SEQ" : null;
  }
  for (const mid of [29, 30]) if (MOD_IDS[mid].includes(id) && modOff(menu, mid)) return mid === 29 ? "MODULES SEQ" : "MODULES SENDS";
  return null;
}
export const matrixSecondShown = (part) => (part.p[ID.P_M4SRC] | 0) !== 0;
export const isBipolar = (d) => !d.names && d.min < 0 && d.max > 0;
export const bipolarZero = (d) => 0;
export function dstWhy(part, dst, g = null) {
  const M = L.MD;
  if (M.TW_CUTOFF != null && dst >= M.TW_CUTOFF && dst <= M.BLEND && !part.p[ID.P_TWTYPE]) return "TWIN OFF";
  return null;
}
const LOCK_VIRTUAL = (dst) => dst === 1 || dst === L.MD.TIMBRE || dst === 4 || (dst >= L.MD.BUS && dst < L.MD.BUS + 7);
export const lockKind = (dst) => (dst <= 0 ? null : LOCK_VIRTUAL(dst) ? "virtual" : dst === L.MD.SUBLVL ? "extension" : "parameter");
export const lockTarget = (dst) => (LOCK_VIRTUAL(dst) ? 192 + dst : dst === L.MD.SUBLVL ? 128 + 6 : 0);
export function dstOffered(part, dst, g = null) {
  if (dst <= 0) return true;
  if (L.MXH?.rm?.includes(dst)) return false;
  return !dstWhy(part, dst, g);
}
export function dstName(part, dst) {
  const M = L.MD, names = L.TP[ID.P_M1SRC + 1].names;
  return names[dst];
}

export const partTabs = () => PART_TABS;
export const pageByTitle = (title, fam) => L.PAGES.find((pg) => pg.title === title && (!fam || pg.fam === fam));

export const PART_TABS = [
  { key: "sources", label: "SOURCES", pages: ["OSC 1", "OSC 2", "TUNING", "SUB + NOISE", "MIXER: OSC 1", "MIXER: OSC 2", "MIXER: SUB OSC", "MIXER: NOISE", "MIXER: RING"] },
  { key: "filters", label: "FILTERS", pages: ["MULTI FILTER 1/2", "MULTI FILTER 2/2", "TWIN FILTER", "TWIN CUTOFF MOD", "ROUTING"] },
  { key: "dirt", label: "DIRT", pages: ["DIRT A", "DIRT B", "MIXER: DIRT A", "MIXER: DIRT B"] },
  { key: "fx", label: "FX", pages: ["FX", "CHORUS", "DELAY 1/2", "DELAY 2/2", "REVERB 1/2", "REVERB 2/2"] },
  { key: "mod", label: "MOD", pages: ["AMP ENV", "AMP ENV DEST", "FILTER ENV", "FILTER ENV DEST", "LFO 1", "LFO 1 TRIG", "LFO 1 DEST", "LFO 2", "LFO 2 TRIG", "LFO 2 DEST", "MATRIX"] },
  { key: "common", label: "COMMON", pages: ["VOICE 1/2", "VOICE 2/2", "CHORD", "MIXER: FILTER + STEREO", "ARP 1/3", "ARP 2/3", "ARP 3/3", "SEQUENCER", "TEMPO"] },
];
export const MASTER_TITLE = "MIXER: FILTER + STEREO";
export const GLOBAL_TABS = [
  { key: "patches", label: "PATCHES", pages: ["PATCHES"] },
  { key: "patterns", label: "PATTERNS", pages: ["PATTERNS"] },
  { key: "midi", label: "MIDI", pages: [] },
  { key: "midimap", label: "MIDI MAP", pages: ["MIDI LEARN"] },
  { key: "settings", label: "SETTINGS", pages: ["MODULES"] },
];
export const DUPLICATE = {
  "CYCLE ENV 1/2": "MOD > CYCLE ENV (MODE, SYNC, RISE, FALL, CURVE)",
  "CYCLE ENV 2/2": "MOD > CYCLE ENV",
};
export const NOT_EDITABLE = [
  ["SENDS", "not a page of the L/RRY unit (hidden in its firmware)"],
  ["SCALE", "SCALE, ROOT and OFF-SCALE are the instrument's, not parameters: the editor protocol has no command for them"],
  ["MIDI", "the MIDI CHANNEL is not reachable by the protocol; MIDI IN is on the MIDI tab"],
  ["TOOLS", "CLEAR SEQ is the SEQ tab's Clear; INITIALIZE SOUND is the Init patch... button of each part; REVERT ALL is on the PATCHES tab"],
  ["SEQUENCER HELP", "the legend of the STEP page's symbols on the unit (page 2 of the STEP family, item 118): no controls, nothing to edit"],
  ["PARAMETER LOCKS", "recorded motion and locks: not in this version (the protocol has MOTION; 1.1.0-test2: a lock can name every matrix destination, see lockTarget)"],
  ["MORPH", "the MORPH fader, ROLL and UNDO have no protocol command (End B travels inside a patch record: extension tag 4)"],
  ["MACRO", "the macros are the unit's own knobs, back to 0 with every patch: no protocol command; a parameter on a knob is the patch's, shown on its own page here; what each knob has is in SETTINGS (MACRO KNOB 1..4)"],
  ["MORPH SET", "SMART, ARP and PITCH of the morph have no protocol command"],
];
export function uncoveredPages() {
  const used = new Set([...PART_TABS, ...GLOBAL_TABS].flatMap((t) => t.pages));
  const dup = new Set(Object.keys(DUPLICATE).map((k) => k.split("#")[0]));
  const no = new Set(NOT_EDITABLE.map((x) => x[0]));
  return L.PAGES.filter((pg) => !used.has(pg.title) && !dup.has(pg.title) && !no.has(pg.title)).map((pg) => pg.title);
}

export const SEQ_PARAMS = [ID.P_SLEN, ID.P_SDIV, ID.P_SSWING, ID.P_SGATE, ID.P_SQNT];
export const HEAD_PARAMS = [ID.P_PAN];

export function pageControls(pg, part) {
  const out = [];
  for (const id of pg.ids) {
    if (id < 0) continue;
    if (pg.title === "FX" && id === 33) continue;
    let rid = id;
    out.push(rid >= XW_BASE ? { id: rid - XW_BASE, scope: 2 } : { id: rid, scope: pg.scope === "GLOBAL" ? 1 : 0 });
  }
  return out;
}
export const MSLOT_IDS = [0, 1, 2, 3, 4, 5, 6, 7].map((k) => [ID.P_M1SRC + 3 * k, ID.P_M1SRC + 3 * k + 1, ID.P_M1SRC + 3 * k + 2]).concat([[88, 89, 90], [103, 104, 105], [111, 112, 113], [107, 108, 110]]);
export const isMatrixId = (id) => MSLOT_IDS.some((t) => t.includes(id));
export function matrixSlots(pg) { void pg; return MSLOT_IDS.map(([src, dst, amt], k) => ({ src, dst, amt, n: k + 1 })); }

export const CATEGORIES = ["-", "BASS", "LEAD", "PAD", "PLUCK", "KEYS", "PERC", "FX", "OTHER", "ARP"];
