// SPDX-License-Identifier: GPL-3.0-only
import { L, descOf, valueText } from "./layout.js";

export const PTF = { PAT: 1, TR: 2, FX: 4, OLDB: 8, XB: 16, AK: 32, BM: 64, CB: 128, ALL: 255 };
export const FIX = 20, WORST = 583;
export const NFXP = 18;
export const NX = 64, XB_VER = 1, XW_BASE = 128, XB_BM = 24, XB_BV_MAX = 156, XB_BLOCK_MAX = 2 + (2 + NX) + (2 + 1 + XB_BM + XB_BV_MAX);
export const XB_DEFS = [64, 65, 64, 64, 64, 64, 64, 65, 64, 64, 64, 74, 134, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 191, 191, 64, 64, 64, 64, 128, 64, 64, 128, 128, 128, 64, 64, 64, 64, 64, 64, 128, 128, 128, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 191, 64, 64, 64, 191, 64, 128, 128];
export const XB_NAMES = ["ROUTING", "TWIN LINK", "TWIN KEY TRACK", "TWIN FILTER ENV DEPTH", "TWIN LFO 1 DEPTH", "TWIN LFO 2 DEPTH", "SUB OSC LEVEL", "SUB OSC OCTAVE", "SUB OSC WAVE", "SUB OSC BUS",
  "CYCLE MODE", "CYCLE RISE", "CYCLE FALL", "CYCLE CURVE", "CYCLE SYNC",
  "AMP ENV DIRT B DRIVE", "FILTER ENV ROUTING BLEND", "FILTER ENV DIRT A DRIVE", "FILTER ENV MULTI RES", "CYCLE TWIN CUTOFF", "CYCLE OSC 1 PAN", "CYCLE PITCH", "LFO 2 TWIN RES", "LFO 2 MULTI FILTER PAN", "LFO 2 ROUTING BLEND", "LFO 1 LEVEL", "LFO 2 LEVEL", "STRUM",
  "OSC 1 MODEL", "OSC 1 COARSE", "OSC 1 FINE", "OSC 1 LEVEL", "OSC 1 PAN", "OSC 1 BUS", "OSC 1 P1", "OSC 1 P2", "OSC 1 P3",
  "OSC 2 MODEL", "OSC 2 COARSE", "OSC 2 FINE", "OSC 2 LEVEL", "OSC 2 PAN", "OSC 2 BUS", "OSC 2 P1", "OSC 2 P2", "OSC 2 P3",
  "NOISE LEVEL", "NOISE PAN", "NOISE BUS", "RING LEVEL", "RING PAN", "RING BUS", "MULTI FILTER PAN", "TWIN FILTER PAN",
  "DIRT A TYPE", "DIRT A PAN", "DIRT A LEVEL", "DIRT B TYPE", "DIRT B DRIVE", "DIRT B PAN", "DIRT B LEVEL", "FILTER ENV PITCH", "SUB OSC PAN", "NOISE TYPE"];
export const CATEGORIES = ["-", "BASS", "LEAD", "PAD", "PLUCK", "KEYS", "PERC", "FX", "OTHER", "ARP"];
const STORE_ZERO = new Set([27, 45, 48, 84, 92, 105, 111]);
const AK_IDS = [17, 18, 19, 20, 21, 22, 23, 24, 26, 81, 82, 29, 30, 31, 32, 94];
const AK_GROUP = (o) => (o < 8 ? 1 : o < 11 ? 2 : 4);

const P_PATCH_LEVEL = L.ID?.P_PATCH_LEVEL ?? 109, P_LEVEL_STORE_DEF = 104;
export function storeDefault(id) {
  if (id === 0) return P_LEVEL_STORE_DEF;
  if (STORE_ZERO.has(id)) return 0;
  return L.TP[id]?.def ?? 0;
}
export const storeDefaults = () => Array.from({ length: L.P_COUNT }, (_, i) => storeDefault(i));

const rd16 = (b, o) => b[o] | b[o + 1] << 8;
function layout(b) {
  const f = b[4]; let o = FIX; const at = {};
  at.xb = o; if (f & PTF.XB) { if (o + 1 > rd16(b, 0)) return { at, total: o + 65536 }; o += 1 + b[o]; }
  at.mb = o; if (f & PTF.OLDB) o += 7;
  at.fx = o; if (f & PTF.FX) o += NFXP;
  at.pr = o; o += f & PTF.BM ? 16 + b[19] : 2 * b[19];
  at.pat = o; if (f & PTF.PAT) o += 32;
  at.ak = o;
  if (f & PTF.AK) { if (o + 2 > rd16(b, 0)) return { at, total: o + 65536 }; o += 2 + rd16(b, o); }
  return { at, total: o };
}
export function parseXBlock(bytes, at = 0, avail = bytes.length - at) {
  const b = bytes, bad = (error) => ({ ok: false, error: `The extension block is damaged (${error}).` });
  if (avail < 2 || b[at] < 1 || 1 + b[at] > avail) return bad("its length");
  if (b[at + 1] !== XB_VER) return bad("version " + b[at + 1]);
  const end = at + 1 + b[at], ext = new Map(), unknownTags = []; let endb = null, p = at + 2; const seen = new Set();
  while (p < end) {
    if (p + 2 > end) return bad("a section is cut off");
    const tag = b[p], n = b[p + 1]; p += 2;
    if (p + n > end) return bad("a section runs past the block");
    if (tag === 3) {
      if (seen.has(3)) return bad("tag 3 twice");
      if (seen.has(1)) return bad("tag 1 and tag 3 together");
      seen.add(3);
      for (let i = 0; i < n; i++) if (b[p + i] > 191) return bad("tag 3 has a value out of range");
      for (let i = 0; i < n && i < NX; i++) ext.set(i, b[p + i] - 64);
    } else if (tag === 1) {
      if (seen.has(3)) return bad("tag 1 and tag 3 together");
      if (seen.has(1)) return bad("tag 1 twice");
      if (n & 1) return bad("tag 1 has an odd length");
      seen.add(1);
      for (let i = 0; i < n; i += 2) if (b[p + i + 1] > 191) return bad("tag 1 has a value out of range");
      for (let i = 0; i < n; i += 2) { const w = b[p + i]; if (w >= XW_BASE && w < XW_BASE + NX) ext.set(w - XW_BASE, b[p + i + 1] - 64); }
    } else if (tag === 4) {
      if (seen.has(4)) return bad("tag 4 twice");
      seen.add(4);
      if (n < 1 + XB_BM || !b[p] || b[p] > 101 || (b[p + 1 + (127 >> 3)] >> (127 & 7) & 1)) return bad("the End B section is not well formed");
      const ids = []; for (let w = 0; w < 8 * XB_BM; w++) if (b[p + 1 + (w >> 3)] >> (w & 7) & 1) ids.push(w);
      if (ids.length !== n - 1 - XB_BM || ids.length > XB_BV_MAX) return bad("the End B section's bits and values do not agree");
      for (let i = 1 + XB_BM; i < n; i++) if (b[p + i] > 191) return bad("the End B section has a value out of range");
      endb = { amount: b[p] - 1, values: new Map(ids.map((w, i) => [w, b[p + 1 + XB_BM + i] - 64])) };
    } else unknownTags.push(tag);
    p += n;
  }
  return { ok: true, length: 1 + b[at], ext, endb, unknownTags };
}
const nameOf = (b, o) => { let s = ""; for (let i = 0; i < 12 && b[o + i]; i++) s += String.fromCharCode(b[o + i]); return s; };

export function parseRecord(bytes) {
  const b = bytes instanceof Uint8Array ? bytes : Uint8Array.from(bytes), bad = (error) => ({ ok: false, error });
  if (b.length < FIX || b.length > WORST) return bad("The record has the wrong size.");
  if (rd16(b, 0) !== b.length) return bad("The record's length field does not match its size.");
  if (b[4] & ~PTF.ALL) return bad("The record has flags this editor does not know.");
  if (!(b[4] & PTF.CB)) return bad("The record is in the form of a firmware before 0.2.14, which no longer loads.");
  if (!b[7]) return bad("The record has no name.");
  const { at, total } = layout(b);
  if (total !== b.length) return bad("The record's parts do not add up to its length.");
  const values = storeDefaults(), pairs = new Map(), flags = b[4], xv = XB_DEFS.map((d) => d - 64);
  let endb = null;
  if (flags & PTF.XB) {
    const x = parseXBlock(b, at.xb, b.length - at.xb);
    if (!x.ok || x.length !== 1 + b[at.xb]) return bad(x.error ?? "The extension block is damaged.");
    for (const [k, v] of x.ext) xv[k] = v;
    endb = x.endb;
  }
  if (flags & PTF.BM) {
    let j = 0;
    for (let i = 0; i < 128; i++) if (b[at.pr + (i >> 3)] >> (i & 7) & 1) {
      if (i >= L.P_COUNT) return bad("The record stores a parameter that does not exist.");
      const v = b[at.pr + 16 + j++] - 64; values[i] = v; pairs.set(i, v);
    }
    if (j !== b[19]) return bad("The record's value count does not match its bitmap.");
  } else for (let i = 0; i < b[19]; i++) {
    const id = b[at.pr + 2 * i], v = b[at.pr + 2 * i + 1] - 64;
    if (id < L.P_COUNT) { values[id] = v; pairs.set(id, v); }
  }
  if (!(flags & PTF.TR)) { values[P_PATCH_LEVEL] = values[0]; pairs.set(P_PATCH_LEVEL, values[0]); values[0] = P_LEVEL_STORE_DEF; pairs.delete(0); }
  for (const v of pairs.values()) if (v > 127) return bad("The record stores a value out of range.");
  const out = { ok: true, len: b.length, slot: b[2], rev: b[3], flags, cat: b[6], name: nameOf(b, 7), values, pairs, xv, endb,
    pat: flags & PTF.PAT ? { note: b.slice(at.pat, at.pat + 16), flags: b.slice(at.pat + 16, at.pat + 32) } : null, ak: null,
    fx: flags & PTF.FX ? Array.from(b.slice(at.fx, at.fx + NFXP)) : null };
  if (flags & PTF.AK) {
    const c = b.subarray(at.ak + 2, at.ak + 2 + rd16(b, at.ak)); let p = 2, g = c[0], vals = new Map(), nst = 0, ok = c.length >= 2 && !(g & ~15) && (g & 7);
    if (ok) {
      const grp = g & 7, def = (o) => (o === 8 ? 0 : (descOf({ p: values }, AK_IDS[o])?.def ?? 0));
      for (let o = 0; o < 16; o++) if (AK_GROUP(o) & grp) vals.set(AK_IDS[o], def(o));
      if (g & 8) { const bm = c[1] | c[2] << 8; p = 3; for (let o = 0; o < 16; o++) if (bm >> o & 1) vals.set(AK_IDS[o], c[p++] - 64); }
      else for (let i = 0; i < c[1]; i++, p += 2) vals.set(c[p], c[p + 1] - 64);
      if (grp & 4) { const map = c[p] | c[p + 1] << 8; p += 2; for (let i = 0; i < 16; i++) if (map >> i & 1) nst++; p += 9 * nst; }
      ok = p === c.length;
    }
    if (ok) { out.ak = { groups: g & 7, values: vals, steps: nst }; for (const [id, v] of vals) if (id !== 26) out.values[id] = v; }
  }
  return out;
}

export function recordProblem(bytes) {
  const b = bytes instanceof Uint8Array ? bytes : Uint8Array.from(bytes), r = parseRecord(b);
  if (!r.ok) return r.error.replace(/\.$/, "");
  let i = 0;
  while (i < 12 && b[7 + i]) { if (b[7 + i] < 32 || b[7 + i] > 126) return "the name has a character that is not printable"; i++; }
  for (; i < 12; i++) if (b[7 + i]) return "the name is not padded with 0";
  const { at } = layout(b);
  for (let j = 0; j < b[19]; j++) {
    if (b[4] & PTF.BM) { if (b[at.pr + 16 + j] > 191) return "a value is out of range"; }
    else if (b[at.pr + 2 * j] >= L.P_COUNT || b[at.pr + 2 * j + 1] > 191) return "it stores a parameter that does not exist or a value out of range";
  }
  return null;
}

function buildXBlock(ext, endb) {
  if (ext && ext.length < NX) throw new Error(`The extension values are ${NX} numbers.`);
  const clamp = (v) => { if (!Number.isFinite(v)) throw new Error("An extension value is not a number."); return Math.max(-64, Math.min(127, Math.round(v))); };
  const t1 = [];
  for (let k = 0; k < NX; k++) if (ext && clamp(ext[k]) + 64 !== XB_DEFS[k]) t1.push(XW_BASE + k, clamp(ext[k]) + 64);
  let s4 = [];
  if (endb) {
    if (!Number.isInteger(endb.amount) || endb.amount < 0 || endb.amount > 100) throw new Error("The End B amount is 0 to 100.");
    const ids = [...endb.values.keys()].sort((a, b) => a - b);
    if (ids.length > XB_BV_MAX) throw new Error(`End B holds at most ${XB_BV_MAX} values.`);
    const bm = new Array(XB_BM).fill(0);
    for (const w of ids) {
      if (!Number.isInteger(w) || w < 0 || w >= 8 * XB_BM || w === 127) throw new Error(`Parameter ${w} cannot be an End B value.`);
      bm[w >> 3] |= 1 << (w & 7);
    }
    const data = [endb.amount + 1, ...bm, ...ids.map((w) => clamp(endb.values.get(w)) + 64)];
    s4 = [4, data.length, ...data];
  }
  if (!t1.length && !s4.length) return [];
  const n1 = t1.length / 2, s1 = !n1 ? [] : 2 * n1 > NX ? [3, NX, ...Array.from({ length: NX }, (_, k) => clamp(ext[k]) + 64)] : [1, t1.length, ...t1];
  const body = [XB_VER, ...s1, ...s4];
  return Uint8Array.from([body.length, ...body]);
}

export function buildRecord({ name, cat = 0, values, pat = null, ak = null, ext = null, endb = null, fx = null }) {
  const nm = [...String(name)].map((c) => c.charCodeAt(0)).filter((c) => c >= 32 && c <= 126).slice(0, 12);
  if (!nm.length) throw new Error("A patch needs a name (1 to 12 plain characters).");
  const ids = [], vs = [];
  for (let i = 0; i < L.P_COUNT; i++) {
    const v = i === 0 ? P_LEVEL_STORE_DEF : values[i]; if (!Number.isInteger(v) || v < -64 || v > 127) throw new Error(`Parameter ${i} has a value the store cannot hold (${v}).`);
    if (v !== storeDefault(i)) { ids.push(i); vs.push(v + 64); }
  }
  const xb = buildXBlock(ext, endb);
  if (fx && (fx.length !== NFXP || fx.some((v) => !Number.isInteger(v) || v < 0 || v > 255))) throw new Error("The effect settings are not " + NFXP + " values 0..255.");
  let f = (xb.length ? PTF.XB : 0) | (fx ? PTF.FX : 0) | PTF.TR | PTF.CB | (pat ? PTF.PAT : 0) | (ak ? PTF.AK : 0) | (ids.length > 16 ? PTF.BM : 0);
  const parts = [], head = new Uint8Array(FIX);
  head[4] = f; head[5] = 0; head[6] = cat; nm.forEach((c, i) => { head[7 + i] = c; }); head[19] = ids.length;
  parts.push(head);
  if (xb.length) parts.push(xb);
  if (fx) parts.push(Uint8Array.from(fx));
  if (f & PTF.BM) { const bm = new Uint8Array(16); for (const i of ids) bm[i >> 3] |= 1 << (i & 7); parts.push(bm, Uint8Array.from(vs)); }
  else parts.push(Uint8Array.from(ids.flatMap((id, j) => [id, vs[j]])));
  if (f & PTF.PAT) parts.push(Uint8Array.from([...pat.note, ...pat.flags]));
  if (f & PTF.AK) parts.push(Uint8Array.from(ak));
  const len = parts.reduce((s, p) => s + p.length, 0), out = new Uint8Array(len); let o = 0;
  if (len > WORST) throw new Error(`The record is ${len} bytes; the unit stores at most ${WORST}.`);
  for (const p of parts) { out.set(p, o); o += p.length; }
  out[0] = len & 255; out[1] = len >> 8;
  return out;
}

let NAMES = null;
function paramNames() {
  if (NAMES) return NAMES;
  const where = new Map();
  for (const pg of L.PAGES) if (pg.scope === "TRACK") pg.ids.forEach((id) => { if (id >= 0 && !where.has(id)) where.set(id, pg.title); });
  const seen = new Set(); NAMES = [];
  for (let id = 0; id < L.P_COUNT; id++) {
    let n = `${where.get(id) ?? "PART"} ${L.TP[id]?.label ?? id}`;
    if (seen.has(n)) n += ` #${id}`;
    seen.add(n); NAMES.push(n);
  }
  const nm = { P_MF_CUTOFF: "MULTI CUTOFF", P_MF_RES: "MULTI RES", P_MF_MODE: "MULTI MODE", P_MF_SLOPE: "MULTI SLOPE", P_KTRK: "KEY TRACK", P_FE_FLT: "FILTER ENV DEPTH",
    P_LD_FLT: "LFO 1 DEPTH", P_L2FLT: "LFO 2 DEPTH", P_TW_CUTOFF: "TWIN CUTOFF", P_TW_RES: "TWIN RES" };
  const fix = { P_MF_CUTOFF: 45, P_MF_RES: 46, P_MF_MODE: 47, P_MF_SLOPE: 48 };
  for (const [k, v] of Object.entries(nm)) { const i = L.ID[k] ?? fix[k]; if (i != null && i < L.P_COUNT) NAMES[i] = v; }
  return NAMES;
}
export function describeRecord(r) {
  const names = paramNames(), params = {}, defs = storeDefaults();
  for (let id = 0; id < L.P_COUNT; id++) {
    if (r.values[id] === defs[id] && !(r.ak && r.ak.values.has(id))) continue;
    const d = L.TP[id];
    const key = names[id];
    const t = d ? valueText(d, r.values[id]) : { val: String(r.values[id]), unit: "" };
    params[key] = `${r.values[id]}${t.val !== String(r.values[id]) || t.unit ? ` (${t.val}${t.unit ? " " + t.unit : ""})` : ""}`;
  }
  const flags = ["PAT", "AK", "FX"].filter((n) => r.flags & PTF[n]).map((n) => ({ PAT: "pattern", AK: "arp/keys/sequencer", FX: "effect settings" }[n]));
  if (r.endb) flags.push("End B");
  const ext = {};
  r.xv?.forEach((v, k) => { if (v + 64 !== XB_DEFS[k]) ext[`X${k} ${XB_NAMES[k]}`] = String(v); });
  return { name: r.name, category: CATEGORIES[r.cat] || "-", carries: flags, params, ext, endb: r.endb ? r.endb.values.size : 0 };
}
