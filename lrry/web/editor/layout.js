// SPDX-License-Identifier: GPL-3.0-only
// L/RRY editor: the firmware's own tables (layout.json, written by tests/editordump.c) and what is derived from them: descriptors that
// depend on the sound (INSERT type, ENV SYNC, ARP target), value text, the hide-rule predicates, the tab layout.
// No DOM, no I/O here (the tests import it).
import LAYOUT from "./layout.json" with { type: "json" };

export const L = LAYOUT;
// 0.2.25: tests/editordump.c writes an enum's names from index 0, not from its min (params.c N_SLOPE {"-", "12dB", "24dB"}, SLOPE 1..2 came out as "-", "12dB": the
// editor showed "-" for 12 dB). The only enum whose range does not start at 0 is SLOPE; put its names right here until the dump is fixed (see the 0.2.25 report)
for (const d of [L.TP[48]]) if (d?.names && d.min > 0 && d.names[0] === "-" && d.names.length === d.max - d.min + 1) d.names = d.names.slice(1).concat(d.names.length === 2 && d.names[1] === "12dB" ? ["24dB"] : []);
export const ID = L.ID;
export const P_E0 = L.P_E0;
export const NPART = 1;
// the word for the sound in a text: the L/RRY unit has one part, its own word is THE SOUND
export const partWord = () => "THE SOUND";

// ---- the extension slots (cloud job I; firmware ext.h, params.c XTP; protocol scope 2): 15 stored values that have no parameter id. A part holds them in part.x[k] (k 0 .. NX-1, read through
// GET / TRACK_PARAM scope 2); a page or card refers to one by scope 2 and its slot number (pageControls: a page id of XW_BASE + k is slot k). X: the slot numbers by name (L.XID)
export const NX = L.NX ?? 0;   // (1.1: 28; X0 .. X27 are used: X27 is STRUM (item 144; it held the KEY OFFSET for a while, removed 2026-10-27, then was spare))
export const XW_BASE = L.XW_BASE ?? 128;
// 1.1: the slot numbers 15 .. 26 by name (firmware ext.h; layout.json's XID lists the first fifteen): the DEST cards and the LFO LEVELs. A unit that reports fewer slots keeps its own (unit.js reads only what INFO says).
export const X = { ...(L.XID ?? {}), X_AMPSAT: 15, X_E2BLND: 16, X_E2DRV: 17, X_E2RES: 18, X_CYTW: 19, X_CYPAN: 20, X_CYPIT: 21, X_L2TWR: 22, X_L2MOD: 23, X_L2BLND: 24, X_L1LVL: 25, X_L2LVL: 26, X_STRUM: 27,
  // the oscillator, mixer, pan and dirt slots 28 .. 63 (firmware ext.h; the pages OSC 1 .. SOURCE MIXER, GLO > MIXER, FX > DIRT A / DIRT B)
  X_O1MODEL: 28, X_O1COARSE: 29, X_O1FINE: 30, X_O1LVL: 31, X_O1PAN: 32, X_O1BAL: 33, X_O1P1: 34, X_O1P2: 35, X_O1P3: 36,
  X_O2MODEL: 37, X_O2COARSE: 38, X_O2FINE: 39, X_O2LVL: 40, X_O2PAN: 41, X_O2BAL: 42, X_O2P1: 43, X_O2P2: 44, X_O2P3: 45,
  X_NZLVL: 46, X_NZPAN: 47, X_NZBAL: 48, X_RGLVL: 49, X_RGPAN: 50, X_RGBAL: 51, X_FAPAN: 52, X_FBPAN: 53,
  X_DATYPE: 54, X_DAPAN: 55, X_DALVL: 56, X_DBTYPE: 57, X_DBDRV: 58, X_DBPAN: 59, X_DBLVL: 60, X_E2PIT: 61, X_SUBPAN: 62, X_NZTYPE: 63 };
export const xDefaults = () => (L.XTP ?? []).map((d) => d.def);
// the descriptor of slot k of this part: the stored range, CYCLE's RISE and FALL as note values while its own SYNC switch is on
// L/RRY: an oscillator's P1 P2 P3 are the chosen MODEL's own controls (firmware params.c LPD): name and display; a model without that control has none (the card is not drawn)
const LPD = [[], [], [], ["WIDTH"], ["RATIO"], ["DETUNE", "SAWS", "SPREAD"], ["RATIO", "INDEX"], ["AMOUNT"]];
const LPD_FMT = { 4: (v) => ((10 + Math.trunc((v * 70 + 63) / 127)) / 10).toFixed(1), 6: (v) => { const x = 5 + Math.trunc((v * 75 + 63) / 127); return (x / 10).toFixed(1); } };
const lpdTexts = (model, i) => {
  const f = model === 4 && i === 0 ? LPD_FMT[4] : model === 6 && i === 0 ? LPD_FMT[6] : model === 5 && i === 1 ? (v) => String(1 + Math.trunc((v * 6 + 63) / 127)) : null;
  return f ? Array.from({ length: 128 }, (_, v) => f(v)) : null;
};
const lpdMemo = new Map();
export const oscControls = (model) => LPD[Math.min(Math.max(model | 0, 0), 7)].length;
// the name of oscillator o2 (0 OSC 1, 1 OSC 2)'s control i (0..2) under its MODEL, or null where the MODEL has none (the matrix names, owner 2026-11-24: no knob numbers)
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
// the TWIN FILTER's CUTOFF 2 and RES 2 are one stored value each with two or three meanings (params.c tw_desc): CUTOFF 2 is OFFSET while LINK is on, CUTOFF with LINK off, TUNE on COMB;
// RES 2 is RES, or FDBK (the editor writes FEEDBACK) on COMB
export const twinComb = (part) => part.p[ID.P_TWTYPE] === L.TW?.COMB;
export const twinLinked = (part) => (part.x?.[X.X_LINK] ?? L.XTP?.[X.X_LINK]?.def ?? 1) !== 0;
export function twDesc(part, id) {
  const T = L.TW, comb = twinComb(part);
  if (!T) return L.TP[id];
  if (id === ID.P_CUT2) return comb ? T.TUNE : twinLinked(part) ? T.OFFSET : T.CUTOFF;
  return comb ? T.FDBK : T.RES;
}

// ---- descriptors
// part: { p: [P_COUNT values], x: the extension slots }
export function descOf(part, id) {
  const p = part.p;
  if ((id === ID.P_CUT2 || id === ID.P_RES2) && L.TW) return twDesc(part, id);
  if (p[ID.P_ESYNC]) {
    if (id === ID.P_ATK) return L.ESYNC[0];
    if (id === ID.P_DEC) return L.ESYNC[1];
    if (id === ID.P_REL) return L.ESYNC[2];
    if (id === ID.P_E2ATK) return L.ESYNC[3];
    if (id === ID.P_E2DEC) return L.ESYNC[4];
    if (id === ID.P_E2REL) return L.ESYNC[5];
  }
  return L.TP[id];
}
export const gdesc = (id) => L.GP[id];
// the globals the delay MODE changes (core.h G_DMODE: 0 DIGITAL, 1 PING-PONG, 2 RANDOM, 3 OCT UP; a value past OCT UP plays as DIGITAL). g: the unit's globals.
// In RANDOM / OCT UP the card DEPTH (G_DMDEP) is CHANCE and MRATE does nothing; in DIGITAL SPREAD does nothing: those cards are hidden. The editor's MODE list has the full names.
export const dlyMode = (g) => { const m = g?.[ID.G_DMODE] | 0; return m >= 0 && m < L.DMD.why.length ? m : 0; };
const isEv = (m) => m === 2 || m === 3;
let modeDesc = null;
export const gdescOf = (g, id) => {
  if (id === ID.G_DMDEP && isEv(dlyMode(g))) return L.DMD.chance;
  if (id === ID.G_DMODE) return (modeDesc ??= { ...L.GP[id], names: L.DMD.full });
  return L.GP[id];
};
// MODE written to v while it was `was`: what the unit does to the DEPTH / CHANCE id with it (params.c dly_mode_changed). g: the globals (already holding the new MODE),
// auto: the editor set that CHANCE itself. Returns { depth, auto }: depth the value to write (null: none)
export function dmdAfterMode(g, was, v, auto) {
  const ev = isEv, dep = g[ID.G_DMDEP];
  if (ev(v) && !ev(was) && dep === 0) return { depth: L.DMD.chanceDef, auto: true };
  if (!ev(v) && ev(was) && auto && dep === L.DMD.chanceDef) return { depth: 0, auto: false };
  return { depth: null, auto: ev(v) ? auto : false };
}
// SHIM's PITCH and MOD (core.h G_SHPITCH, G_SHMOD; the unit's page REVERB 2/2) apply only while TYPE is SHIM (3): with another model they are hidden, with the model's name as the reason.
// The unit also leaves the page out of its page cycle then (ui.c page_visible); the editor leaves the SHIMMER card out (app.js)
export const shimShown = (g) => g?.[ID.G_RTYPE] === 3;
export function ginert(g, id) {
  if ((id === ID.G_SHPITCH || id === ID.G_SHMOD) && !shimShown(g)) return L.GP[ID.G_RTYPE].names[g?.[ID.G_RTYPE] | 0] ?? "TYPE";
  const m = dlyMode(g);
  if (id === ID.G_DMRATE && isEv(m)) return L.DMD.why[m];
  return id === ID.G_PINGSPREAD && m === 0 ? L.DMD.why[0] : null;
}

// the shown text of value v: { val, unit }
export function valueText(d, v) {
  if (d.zeroText != null && v === 0) return { val: d.zeroText, unit: "" };   // a value of 0 that means "not run" (TWIN DRIVE: OFF)
  if (d.blend) {                                                            // TWIN BLEND (1.0, owner): the filters' names, the percent of the way from BOTH (the unit's twin_card): MULTI at -64, BOTH at 0, TWIN at +63
    if (v <= d.min) return { val: "MULTI", unit: "" };
    if (v >= d.max) return { val: "TWIN", unit: "" };
    return v === 0 ? { val: "BOTH", unit: "" } : { val: `${v < 0 ? "MULTI" : "TWIN"} ${Math.trunc(Math.abs(v) * 100 / (v < 0 ? 64 : 63))}%`, unit: "" };
  }
  if (d.texts) return { val: d.texts[v - d.min] ?? String(v), unit: "" };   // a number drawn as a slider whose positions have words (WAVE's STEPS: OFF, 2 .. 19)
  if (d.names) return { val: d.names[v - d.min] ?? String(v), unit: "" };
  if (d.fk >= 0) { const t = L.FMTS[d.fk][v - d.min]; if (t) return { val: panText(String(t[0]).replace(/\n/g, " ")), unit: t[1] }; }   // (a two-line name of the unit, SCALE\nROOT: one line here)
  return { val: String(v), unit: d.unit || "" };
}
// a pan in the editor (owner 2026-11-24): L23 and R52 with no space, the centre >C< (both pointing at the C); the unit reads the same since layout A (2026-11-24), this only turns an older unit's L 23 / CENTER
const panText = (t) => (t === "CENTER" ? ">C<" : t.replace(/^([LR]) (\d+)$/, "$1$2"));
export const isEnum = (d) => !!d.names;
export const clampTo = (d, v) => Math.min(d.max, Math.max(d.min, v));
// enum values in the order the unit's knob steps them (aliases left out)
export const enumOrder = (d) => d.order || Array.from({ length: d.max - d.min + 1 }, (_, i) => d.min + i);
export const unusedLabel = (d) => !d.label || d.label[0] === "-";

// ---- the hide rule: why a control of this part does nothing now (null: it applies; else it is hidden, the reason is for the tests and tooltips). Only what a selection makes impossible.
export function inertReason(part, id) {
  const p = part.p;
  if (id === ID.P_DRV2) return slotWhy(part, X.X_DATYPE + 1000);   // L/RRY: id 26 is DIRT A's DRIVE (it hides with DIRT A's own TYPE OFF, the unit's lrry_card_hidden)
  if (id === 96) return slotWhy(part, X.X_DATYPE + 1000);   // 96, 97: DIRT A / B DRY (P_DADRY, P_DBDRY, owner 2026-11-25): hidden with its unit's TYPE OFF, as the unit's lrry_card_hidden
  if (id === 97) return slotWhy(part, X.X_DBLVL);
  if (id === ID.P_CUT2 || id === ID.P_RES2 || id === ID.P_BLEND) return twinWhy(part, id);   // (cloud job I: filter 2's values; the TYPE itself is never hidden)
  if (id >= P_E0) return unusedLabel(descOf(part, id)) ? "UNUSED" : null;   // (the ids from P_E0 are spare: the unit draws no card for them)
  if (id === ID.P_LRATE && p[ID.P_LSYNC]) return "SYNC ON";
  if (id === ID.P_L2RATE && p[ID.P_L2SYNC]) return "SYNC ON";
  return null;
}
// 0.2.25 (owner: "many VOICE controls seem to do nothing"): the editor's own hide rule for the VOICE card, from the firmware (voice.c, fx.c; docs/VOICE_CONTROLS.md).
// The unit draws these cards always; the editor hides what cannot be heard in the current VOICES setting and says why. null: it applies.
//   NOTE PRIORITY: MONO, LEGATO, UNISON only (voice.c mono_pick; POLY sounds every key)
//   (VOICE ALLOCATION, id 43, was here: POLY only; the id is the TWIN FILTER's TYPE since cloud job B and no voice rule applies to it)
//   UNISON DETUNE: UNISON only (mono_play: the voices' fine offsets; one voice has none)
//   GLIDE MODE: only while GLIDE is above 0 (glide_set: no glide, no mode)
//   STEREO SPREAD: POLY and UNISON only (fx.c spread_on: one voice cannot be spread)
export const V = { POLY: 0, MONO: 1, LEGATO: 2, UNISON: 3 };
export function voiceWhy(part, id) {
  const p = part.p, vm = p[ID.P_VOICE] | 0;
  if (id === 42 && vm === V.POLY) return "VOICE POLY";
  // (id 43 was VOICE ALLOCATION; since cloud job B it is the TWIN FILTER's TYPE, which the voice mode does not touch: its two rules are gone)
  if (id === 44 && vm !== V.UNISON) return "VOICE NOT UNISON";
  if (id === ID.P_GLMODE && !(p[ID.P_GLIDE] > 0)) return "GLIDE 0";
  if (id === 95 && (vm === V.MONO || vm === V.LEGATO)) return "VOICE ONE VOICE";
  if (id === 87 && (p[ID.P_AMODE] | 0) !== 15) return "ARP NOT SEQUENCE";   // (owner 2026-11-22: DIRECTION orders the SEQUENCE's steps; ui_draw.c card_hidden_vp)
  return null;
}
// cloud job I (FILTER_PAGES_PROPOSAL 3 and 5.2): the TWIN FILTER's hide rules. ref: a part parameter id (ID.P_TWTYPE, P_CUT2, P_RES2, P_DRV2, P_BLEND) or an extension slot, written "x" + the slot number
// (twinX(X.X_LINK)). null: it applies; else the reason (shown in the card's tooltip, labels.js WHY): TWIN OFF (TYPE is OFF: only TYPE itself is drawn), TWIN COMB (the comb follows the played key itself:
// LINK and KEY TRACK are not drawn). LINK changes the label of CUTOFF 2 (twDesc) and hides nothing.
export const twinX = (k) => `x${k}`;
// L/RRY: the hide rules of the new slots (the unit's ui_draw.c lrry_card_hidden): the BALANCE and TWIN FILTER PAN cards need TWIN FILTER on, DIRT A's LEVEL / PAN / DRIVE need its TYPE,
// DIRT B's DRIVE / LEVEL / PAN need its TYPE, DIRT ROUTE needs one of them. `k` is the slot (or X_DATYPE + 1000 for DIRT A's DRIVE, the part id 26). null: it applies
export function slotWhy(part, k) {
  const x = (n) => part.x?.[n] ?? L.XTP?.[n]?.def ?? 0;
  if (k > X.X_ROUTE && k <= X.X_LFO2) return twinWhy(part, twinX(k));   // (LAYOUT, slot 0, always applies (2026-11-22); LINK, KEY TRACK, FILTER ENV DEPTH, LFO 1 DEPTH, LFO 2 DEPTH: TWIN FILTER's own)
  if (k === X.X_DATYPE + 1000 || k === X.X_DAPAN || k === X.X_DALVL) return x(X.X_DATYPE) ? null : "DIRT A OFF";
  if (k === X.X_DBDRV || k === X.X_DBLVL || k === X.X_DBPAN) return x(X.X_DBTYPE) ? null : "DIRT B OFF";
  if (k === X.X_FBPAN) return part.p[ID.P_TWTYPE] ? null : "TWIN OFF";   // (the BALANCE cards act with TWIN OFF since LAYOUT, 2026-11-22: bus A and bus B are separate lanes)
  if (k >= X.X_O1P1 && k <= X.X_O1P3) return k - X.X_O1P1 < oscControls(x(X.X_O1MODEL)) ? null : "MODEL";
  if (k >= X.X_O2P1 && k <= X.X_O2P3) return k - X.X_O2P1 < oscControls(x(X.X_O2MODEL)) ? null : "MODEL";
  return null;
}
export function twinWhy(part, ref) {
  if (ref === ID.P_TWTYPE) return null;
  if (!part.p[ID.P_TWTYPE]) return "TWIN OFF";
  return twinComb(part) && (ref === twinX(X.X_LINK) || ref === twinX(X.X_KTRK2)) ? "TWIN COMB" : null;
}
// the flow of the sound through the two filters, one line (TWIN CHAIN's flow line): SERIES MULTI then TWIN with the DRIVE between them (chain_f2.c); PARALLEL the DRIVE first, then both filters side by side (the unit draws them as two branches)
// LAYOUT (2026-11-22, firmware lrry_voice.c LRRY_LAYOUT; the unit draws it on TWIN CHAIN): "|" separates lanes side by side, "+" their sum
const LAYOUT_FLOW = [
  "A: DIRT A > MULTI | B: DIRT B > TWIN", "A: DIRT A > MULTI, + B > TWIN > DIRT B", "A: DIRT A > MULTI | B: TWIN > DIRT B",
  "A: MULTI > DIRT A | B: TWIN > DIRT B", "A: MULTI | B: TWIN, + > DIRT A > DIRT B", "A: MULTI, + B > TWIN > DIRT A > DIRT B",
  "A: MULTI | B: TWIN | A+B: DIRT A, + > DIRT B", "A: DIRT A | B: DIRT B | A+B: MULTI, + > TWIN", "A: MULTI | B: TWIN | A+B: DIRT A | A+B: DIRT B, +"];
export function twinFlow(part) {
  const v = part.x?.[X.X_ROUTE] ?? 0;
  return (LAYOUT_FLOW[v] ?? LAYOUT_FLOW[0]) + " > AMP";
}

// 1.1 item 144: STRUM (slot 27, the CHORD page's K3) acts only on a chord the keys play (firmware chord.c strum_acts, ui_draw.c card_hidden_vp): chord keys on, POLY, the arp not playing.
// The arp plays unless its MODE is OFF, or MODULES switches it off (ARP OFF; SEQ OFF for its SEQUENCE mode, 15): then the keys play the chord again and STRUM acts. null: it applies
export function strumWhy(part, menu) {
  const p = part.p;
  if (!p[ID.P_CHRD ?? 81]) return "CHORD OFF";                    // (CHRD is id 81, core.h P_CHRD: layout.json's ID does not list it; labels.js keys it 81 too)
  if ((p[ID.P_VOICE] | 0) !== V.POLY) return "VOICE ONE NOTE";
  const am = p[ID.P_AMODE] | 0, arpOff = !am || modOff(menu, 28) || (am === 15 && modOff(menu, 29));
  return arpOff ? null : "ARP ON";
}
// 0.2.25: the unit's MODULES switches (MENU 28 ARP, 29 SEQ, 30 SENDS; ui.c mods_of / mods_fade) hide what they switch off. menu: the unit's MENU items (null: not read)
const MOD_IDS = { 28: [17, 18, 19, 20, 21, 22, 23, 24, 86, 87], 29: [30, 31], 30: [34, 35, 36] };
const MOD_GLOBAL_SENDS = [10, 11, 4, 5, 6, 7, 25, 12, 13, 15, 24, 8, 9, 21, 26, 17];
const modOff = (menu, mid) => { const m = menu?.find((x) => x.id === mid); return !!m && m.names?.[m.value - m.min] === "OFF"; };
export function modulesWhy(menu, id, part = null) {
  if (!menu) return null;
  if (part == null) return MOD_GLOBAL_SENDS.includes(id) && modOff(menu, 30) ? "MODULES SENDS" : null;
  if (MOD_IDS[28].includes(id)) {
    if (id === 23 && part.p[23] !== 1) return null;                               // (HOLD: only its ARP latch needs the arpeggiator)
    if (modOff(menu, 28)) return "MODULES ARP";
    return modOff(menu, 29) && part.p[ID.P_AMODE] === 15 ? "MODULES SEQ" : null;
  }
  for (const mid of [29, 30]) if (MOD_IDS[mid].includes(id) && modOff(menu, mid)) return mid === 29 ? "MODULES SEQ" : "MODULES SENDS";
  return null;
}
// 0.2.24: the matrix stays packed (the unit's mod.c mod_compact): MATRIX 5-8 is shown only while slots 1..4 are all used (slot 4's SRC not OFF)
export const matrixSecondShown = (part) => (part.p[ID.P_M4SRC] | 0) !== 0;
// a control whose range goes below zero (0.2.24: its fill grows from the zero point; 0.2.25, owner: ONLY these): a number with a negative and a positive end (pan, tune, offsets, depths, key track).
// A 0 .. 100 or 0 .. 200 control with its default in the middle (oscillator MIX 50, WIDTH 100) is a plain slider: its fill grows from the left like any other
// A source's BUS balance (fmt 39) is one too, also SUB's, stored 0 .. 127 with BOTH at 64 (owner 2026-11-24: SUB's fills from the centre like the others)
const subBus = (d) => d.fmt === 39 && d.min === 0;
export const isBipolar = (d) => !d.names && ((d.min < 0 && d.max > 0) || subBus(d));
export const bipolarZero = (d) => (subBus(d) ? 64 : 0);
// the matrix destination dst of this part: why it does nothing (the device's mod_dst_why)
export function dstWhy(part, dst, g = null) {
  const M = L.MD;
  if (M.CUT2 != null && dst >= M.CUT2 && dst <= M.BLEND && !part.p[ID.P_TWTYPE]) return "TWIN OFF";   // (the unit's mod_dst_why: filter 2's values are offered while its TYPE is not OFF; a stored route keeps playing)
  if (dst === M.BUS + 4 && g && isEv(dlyMode(g))) return L.DMD.why[dlyMode(g)];   // (the delay modulation's RATE in RANDOM / OCT UP, as the unit's mod_dst_why)
  return null;   // (T0229, owner: FILTER RES is never dimmed or hidden by the cutoff: no CUT OPEN)
}
// 1.1.0-test2 (EDITOR_PROTOCOL.md "LOCK TARGETS past 127"): the sequencer's locks offer exactly the matrix destination list. lockKind(dst): "virtual" (PITCH, TIMBRE, VOICE AMP, the seven bus values,
// SPACE: no stored value; the lock is an AMOUNT -64..+63 added like a matrix amount), "extension" (SUB LEVEL: extension slot 6), else "parameter" (the destination's own P_ id). lockTarget(dst): the
// target id of a virtual or extension destination (192 + dst, 128 + slot); 0 for a "parameter" one (the editor already knows its P_ id), and for OFF.
const LOCK_VIRTUAL = (dst) => dst === 1 || dst === L.MD.SHP || dst === 4 || (dst >= L.MD.BUS && dst < L.MD.BUS + 7);   // (56 is DIRT A DRY since 2026-11-25: a parameter, P_ id 96)
export const lockKind = (dst) => (dst <= 0 ? null : LOCK_VIRTUAL(dst) ? "virtual" : dst === L.MD.SUBLVL ? "extension" : "parameter");
export const lockTarget = (dst) => (LOCK_VIRTUAL(dst) ? 192 + dst : dst === L.MD.SUBLVL ? 128 + 6 : 0);
// 0.2.25: the DEST list offers dst for this part (the unit's mod.c mod_dst_offered): not removed (the EQ gains, the retired LFO depths: layout.json MXH), and nothing
// the selection makes do nothing (dstWhy). The value a slot holds stays in the list (a stored route keeps working)
export function dstOffered(part, dst, g = null) {
  if (dst <= 0) return true;
  if (L.MXH?.rm?.includes(dst)) return false;
  return !dstWhy(part, dst, g);
}
// the name of matrix destination dst as the unit shows it (INS A..C by the INSERT type)
export function dstName(part, dst) {
  const M = L.MD, names = L.TP[ID.P_M1SRC + 1].names;
  return names[dst];
}

// ---- pages
export const partTabs = () => PART_TABS;
export const pageByTitle = (title, fam) => L.PAGES.find((pg) => pg.title === title && (!fam || pg.fam === fam));

// The tabs. Every firmware page appears in exactly one of: a tab (editable here), DUPLICATE (the same controls shown elsewhere), or
// NOT_EDITABLE (with the reason). test_editor.mjs fails when PAGES holds a page that is in none of them, so a new page cannot slip by.
// Each part column has its own tab strip (PART_TABS); the global column (the middle one, or the third) has GLOBAL_TABS.
export const PART_TABS = [
  // 2026-11-23 (owner: "look at force arrangement for the editor, and do it like that ... include graphical visualizations also"; design studies/editor-force-layout_2026-11-23.html):
  // the keys of L/RRY's Force pages (forcepages.js FORCE_KEYS: each key's tabs, the cards' places, the pictures), FX the FM-1's own key. pages: the unit's pages each key shows.
  { key: "sources", label: "SOURCES", pages: ["OSC 1", "OSC 2", "TUNING", "SUB + NOISE", "MIXER: OSC 1", "MIXER: OSC 2", "MIXER: SUB OSC", "MIXER: NOISE", "MIXER: RING"] },
  { key: "filters", label: "FILTERS", pages: ["MULTI FILTER 1/2", "MULTI FILTER 2/2", "TWIN FILTER", "TWIN MOD", "ROUTING"] },
  { key: "dirt", label: "DIRT", pages: ["DIRT A", "DIRT B", "MIXER: DIRT A", "MIXER: DIRT B"] },
  // the effects are the patch's (owner 2026-11-22, firmware core.h FXP_ID): the send levels, then the effects themselves
  { key: "fx", label: "FX", pages: ["FX", "CHORUS", "DELAY 1/2", "DELAY 2/2", "REVERB 1/2", "REVERB 2/2"] },
  { key: "mod", label: "MOD", pages: ["AMP ENV", "AMP DEST", "ENV 2", "ENV 2 DEST", "LFO 1", "LFO 1 TRIG", "LFO 1 DEST", "LFO 2", "LFO 2 TRIG", "LFO 2 DEST", "MATRIX"] },
  // COMMON: VOICE, GLIDE, CHORD, STEREO (the patch's master stage); ARP; SEQUENCE: the pattern piano roll with the PARAMETER LOCKS under it (owner 2026-11-22)
  { key: "common", label: "COMMON", pages: ["VOICE 1/2", "VOICE 2/2", "CHORD", "MIXER: FILTER + STEREO", "ARP 1/3", "ARP 2/3", "ARP 3/3", "STEP", "TEMPO"] },   // (TEMPO: on ARP · SEQUENCE beside the ARP, owner 2026-11-24)
];
// the title of the unit's master-stage page (COMMON's STEREO since 2026-11-23: STEREO WIDTH, BASS MONO; firmware params.c MASTER_PAGE_TITLE; this one place here)
export const MASTER_TITLE = "MIXER: FILTER + STEREO";   // (2026-11-24, the unit's layout A: STEREO MASTER's WIDTH and BASS MONO are on GLO > MIXER: FILTER + STEREO with the filters' pans)
// the unit column: what belongs to the instrument, not to a patch (TEMPO is on ARP · SEQUENCE since 2026-11-24, with the sequencer as on the unit)
export const GLOBAL_TABS = [
  { key: "patches", label: "PATCHES", pages: ["PATCHES"] },
  { key: "patterns", label: "PATTERNS", pages: ["PATTERNS"] },   // 0.2.25: the pattern slots P01..P16 through the backup objects 21..23 (stored.js)
  { key: "midi", label: "MIDI", pages: [] },
  { key: "midimap", label: "MIDI MAP", pages: ["MIDI LEARN"] },   // 1.1 (owner item 15): the assignments shown and changed on the computer (the unit has no MIDI MAP page)
  { key: "settings", label: "SETTINGS", pages: ["MODULES"] },
];
// pages whose ids are shown on another card (the same parameters)
export const DUPLICATE = {
  // L/RRY: the unit's CYCLE ENV pages, and the MATRIX pages of ENV, are shown by the editor's own boxes
  "CYCLE ENV 1/2": "MOD > CYCLE ENV (MODE, SYNC, RISE, FALL, CURVE)",
  "CYCLE ENV 2/2": "MOD > CYCLE ENV",
};
export const NOT_EDITABLE = [
  // pages the L/RRY unit does not show (hidden in its firmware: page_visible); their effects are not in the editor's view
  ["SEND FX", "not a page of the L/RRY unit (hidden in its firmware)"],
  ["SCALE", "SCALE, ROOT and OFF-SCALE are the instrument's, not parameters: the editor protocol has no command for them"],
  ["MIDI", "the MIDI CHANNEL is not reachable by the protocol; MIDI IN is on the MIDI tab"],
  ["TOOLS", "CLEAR SEQ is the SEQ tab's Clear; INITIALIZE SOUND is the Init patch... button of each part; REVERT ALL is on the PATCHES tab"],
  ["SEQUENCER HELP", "the legend of the STEP page's symbols on the unit (page 2 of the STEP family, item 118): no controls, nothing to edit"],
  ["PARAMETER LOCKS", "recorded motion and locks: not in this version (the protocol has MOTION; 1.1.0-test2: a lock can name every matrix destination, see lockTarget)"],
  ["MORPH", "the MORPH fader, ROLL and UNDO have no protocol command (End B travels inside a patch record: extension tag 4)"],
  ["MORPH SET", "SMART, ARP and PITCH of the morph have no protocol command"],
];
export function uncoveredPages() {
  const used = new Set([...PART_TABS, ...GLOBAL_TABS].flatMap((t) => t.pages));
  const dup = new Set(Object.keys(DUPLICATE).map((k) => k.split("#")[0]));
  const no = new Set(NOT_EDITABLE.map((x) => x[0]));
  return L.PAGES.filter((pg) => !used.has(pg.title) && !dup.has(pg.title) && !no.has(pg.title)).map((pg) => pg.title);
}

// the sequencer parameters that are on no firmware page (the SEQ tab's card)
export const SEQ_PARAMS = [ID.P_SLEN, ID.P_SDIV, ID.P_SSWING, ID.P_SGATE, ID.P_SQNT];
// the parameter of the head that is not the patch's: PAN, in the PATCH block (owner 2026-11-23: L/RRY has no MIXER block, MIXER LEVEL or MUTE in the editor). Before (0.2.19: a sound load keeps all three; the sound's loudness is P_TRIM, PATCH LEVEL, in the PATCH block)
export const HEAD_PARAMS = [ID.P_PAN];   // (owner 2026-11-23: no MIXER LEVEL and no MUTE on L/RRY's editor)

// the controls of one page for a part: [{id, scope}] (an empty slot is left out); a matrix page is the slot grid
export function pageControls(pg, part) {
  const out = [];
  for (const id of pg.ids) {
    if (id < 0) continue;
    if (pg.title === "FX" && id === 33) continue;   // (L/RRY 2026-11-12: id 33 SAT (P_DIST): the part's SAT never runs; the unit hides its card, the send levels close up)
    let rid = id;
    out.push(rid >= XW_BASE ? { id: rid - XW_BASE, scope: 2 } : { id: rid, scope: pg.scope === "GLOBAL" ? 1 : 0 });   // (a page id of XW_BASE + k is extension slot k: scope 2)
  }
  return out;
}
export function matrixSlots(pg) { const base = pg.ids[1]; return [0, 1, 2, 3, 4, 5, 6, 7].map((k) => ({ src: base + 3 * k, dst: base + 3 * k + 1, amt: base + 3 * k + 2, n: (base - ID.P_M1SRC) / 3 + k + 1 })); }

export const CATEGORIES = ["-", "BASS", "LEAD", "PAD", "PLUCK", "KEYS", "DRUM", "FX", "OTHER", "ARP"];
