// SPDX-License-Identifier: GPL-3.0-only
// L/RRY editor: a patch slot's STORED RECORD (firmware/src/upreset.c, "Chunk ... Record"): read, built, described. The record is the unit's own form; PATCH_RAW
// (EDITOR_PROTOCOL.md, cmd 84) moves it whole, so a patch survives a trip through a file bit for bit. Little endian:
//   0 u16 length   2 slot (the unit sets it)   3 revision (the unit sets it)   4 flags   5 reserved (written 0)   6 category (0 none)   7 name, 12 bytes, 0-padded
//   19 number of values   20 [XB the extension block: L, XV, sections; End B is its tag 4] [OLDB 7 bytes: an older record's End B seed, skipped, never written] values: pairs (id, value + 64) or, with BM, a 16 byte bitmap and one byte each
//   [PAT 32: 16 notes, 16 flags] [AK: u16 length, then the arp / keys / sequencer block]
// 1.0: the unit writes the AK block in EVERY record (the arp group and the keys group always; a patch with the arp off has the arp group with all eight values at their defaults,
// 4 bytes), and a record without it (written before 1.0, or an approximate copy by UP_PUT) loads as arp OFF, keys at their defaults: parseRecord reads both the same way (ak null = the defaults).
// Only what differs from the parameters' defaults is stored (sparse); five ids have the default 0 in the store (upreset.c up_def). No DOM, no I/O.
import { L, descOf, valueText } from "./layout.js";

export const PTF = { PAT: 1, TR: 2, FX: 4, OLDB: 8, XB: 16, AK: 32, BM: 64, CB: 128, ALL: 255 };   // FX (2026-11-22, owner: effects saved with the patch): NFXP bytes after the extension block, the patch's effect settings (core.h FXP_ID)   // TR (0.2.19): the loudness is the pair of P_TRIM and the record carries no mixer level (P_LEVEL); a record without it (0.2.14 .. 0.2.18) held it as P_LEVEL: read as the trim
export const FIX = 20, WORST = 583;                 // the fixed part; the biggest record there can be: the unit's PT_WORST (upreset.c: 20 + 251 + 18 + 16 + 110 + 168; the firmware refuses a longer one)
// the patch's effect settings (core.h FXP_ID order, a byte each): CHORUS RATE DEPTH, DELAY MODE TIME FDBK COLOR SPREAD MRATE MDEPTH MIX, REVERB TYPE SIZE DAMP LOCUT PITCH MOD (PITCH and MOD: the SHIMMER type's), BASS MONO, WIDTH
export const NFXP = 18;
// the extension block (firmware/src/up_xb.h): [L: the bytes after it][XV 1][section]..., section = [tag][n data bytes][data]; tag 1 = the extension slots off their default
// (n/2 pairs: wide id 128 + k, value + 64), tag 3 = the extension slots dense (n bytes, value + 64, slots 0 .. n-1), written instead of tag 1 when more than half are off their default;
// tag 1 and 3 never both; tag 4 = End B (xb_endb_t): AMOUNT + 1 (1..101), a 24 byte bitmap of the wide ids 0..191 (never 127), then one byte (value + 64) for each set bit in id order, at most XB_BV_MAX values.
// Any other tag is skipped by its length.
export const NX = 64, XB_VER = 1, XW_BASE = 128, XB_BM = 24, XB_BV_MAX = 156, XB_BLOCK_MAX = 2 + (2 + NX) + (2 + 1 + XB_BM + XB_BV_MAX);   // 251 (up_xb.h XB_BLOCK_MAX: tag 1 with up to half the slots or tag 3 with all of them is NX bytes either way)
export const XB_DEFS = [64, 65, 64, 64, 64, 64, 64, 65, 64, 64, 64, 74, 134, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 191, 191, 64, 64, 64, 64, 128, 64, 64, 128, 128, 128, 64, 64, 64, 64, 64, 64, 128, 128, 128, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 191, 64, 64, 64, 191, 64, 128, 128];   // slot k's default is XB_DEFS[k] - 64 (up_xb.h XB_DEFS, all 64: TWIN LINK is ON, SUB OCTAVE is -1, the two LFO LEVELs 127, OSC 1 LEVEL 64, the model controls 64, the DIRT LEVELs 127)
export const XB_NAMES = ["TWIN ROUTE", "TWIN LINK", "TWIN KEY TRACK", "TWIN FILTER ENV DEPTH", "TWIN LFO 1 DEPTH", "TWIN LFO 2 DEPTH", "SUB LEVEL", "SUB OCTAVE", "SUB WAVE", "SUB HARMONICS",
  "CYCLE MODE", "CYCLE RISE", "CYCLE FALL", "CYCLE CURVE", "CYCLE SYNC",
  "AMP ENV SATURATION", "FILTER ENV FILTER BLEND", "FILTER ENV FILTER DRIVE", "FILTER ENV MULTI RES", "CYCLE TWIN CUTOFF", "CYCLE OSC 1 PAN", "CYCLE PITCH", "LFO 2 TWIN RES", "LFO 2 MULTI MODE", "LFO 2 FILTER BLEND", "LFO 1 LEVEL", "LFO 2 LEVEL", "STRUM",
  "OSC 1 MODEL", "OSC 1 COARSE", "OSC 1 FINE", "OSC 1 LEVEL", "OSC 1 PAN", "OSC 1 BALANCE", "OSC 1 P1", "OSC 1 P2", "OSC 1 P3",
  "OSC 2 MODEL", "OSC 2 COARSE", "OSC 2 FINE", "OSC 2 LEVEL", "OSC 2 PAN", "OSC 2 BALANCE", "OSC 2 P1", "OSC 2 P2", "OSC 2 P3",
  "NOISE LEVEL", "NOISE PAN", "NOISE BALANCE", "RING LEVEL", "RING PAN", "RING BALANCE", "FILTER A PAN", "FILTER B PAN",
  "DIRT A TYPE", "DIRT A PAN", "DIRT A LEVEL", "DIRT B TYPE", "DIRT B DRIVE", "DIRT B PAN", "DIRT B LEVEL", "FILTER ENV PITCH", "SUB PAN", "NOISE TYPE"];   // (ext.h X0 .. X63)
export const CATEGORIES = ["-", "BASS", "LEAD", "PAD", "PLUCK", "KEYS", "DRUM", "FX", "OTHER", "ARP"];
const STORE_ZERO = new Set([27, 45, 48, 84, 92, 105, 111]);   // KEY TRK (0.2.22: the editor default is 32), CUT, SLOPE, LFO 2 TRIG, LFO 1 TRIG, DUCK CURVE, DUCK SRC (0.2.24: the editor default is OFF, 3; the store keeps PUMP, 0): 0 in the store (the editor defaults are 32, 82, 1, 1, 1, 1, 3)
const AK_IDS = [17, 18, 19, 20, 21, 22, 23, 24, 26, 81, 82, 29, 30, 31, 32, 94];   // the ordinals 0..15: ARP x8, SCALE (retired), CHRD, VOIC, LEN DIV SWG GATE QNT
const AK_GROUP = (o) => (o < 8 ? 1 : o < 11 ? 2 : 4);

const P_TRIM = L.ID?.P_TRIM ?? 109, P_LEVEL_STORE_DEF = 104;   // id 0 is the mixer level (default 112) but the store's default for it is the old LEVEL's 104 (upreset.c up_def); a record never writes it now
export function storeDefault(id) {
  if (id === 0) return P_LEVEL_STORE_DEF;
  if (STORE_ZERO.has(id)) return 0;
  return L.TP[id]?.def ?? 0;
}
export const storeDefaults = () => Array.from({ length: L.P_COUNT }, (_, i) => storeDefault(i));

const rd16 = (b, o) => b[o] | b[o + 1] << 8;
function layout(b) {                                // where the optional parts start (upreset.c pt_layout_x); total = the length the flags imply
  const f = b[4]; let o = FIX; const at = {};
  at.xb = o; if (f & PTF.XB) { if (o + 1 > rd16(b, 0)) return { at, total: o + 65536 }; o += 1 + b[o]; }   // (no byte for the block's length: a total that cannot be the record's)
  at.mb = o; if (f & PTF.OLDB) o += 7;   // (an older record's End B seed: skipped)
  at.fx = o; if (f & PTF.FX) o += NFXP;   // (2026-11-22: the effect settings)
  at.pr = o; o += f & PTF.BM ? 16 + b[19] : 2 * b[19];
  at.pat = o; if (f & PTF.PAT) o += 32;
  at.ak = o;
  if (f & PTF.AK) { if (o + 2 > rd16(b, 0)) return { at, total: o + 65536 }; o += 2 + rd16(b, o); }
  return { at, total: o };
}
// The extension block at bytes[at] with avail bytes there (xb_block_ok, up_xb.h): { ok, error } or { ok, length (1 + L), ext: Map slot -> value (the slots it names), endb: null | { amount (0..100), values: Map wide id -> value }, unknownTags: [tag] }.
// A wide id of tag 1 outside 128 .. 128 + NX - 1 is skipped (a newer firmware's slot); the block is damaged (the record refused) in every case the firmware lists
export function parseXBlock(bytes, at = 0, avail = bytes.length - at) {
  const b = bytes, bad = (error) => ({ ok: false, error: `The extension block is damaged (${error}).` });
  if (avail < 2 || b[at] < 1 || 1 + b[at] > avail) return bad("its length");
  if (b[at + 1] !== XB_VER) return bad("version " + b[at + 1]);
  const end = at + 1 + b[at], ext = new Map(), unknownTags = []; let endb = null, p = at + 2; const seen = new Set();
  while (p < end) {
    if (p + 2 > end) return bad("a section is cut off");
    const tag = b[p], n = b[p + 1]; p += 2;
    if (p + n > end) return bad("a section runs past the block");
    if (tag === 3) {                                 // the dense form: one byte a slot, slots 0 .. n-1 (a longer list's extra bytes are a newer firmware's slots)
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
    } else if (tag === 4) {                          // End B (xb_endb_ok): AMOUNT + 1, the bitmap, a byte (value + 64) for each set bit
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

// bytes -> { ok, error } or the record decoded: { ok, len, slot, rev, flags, cat, name, values[P_COUNT], pairs, xv[NX] (the extension slots, their defaults where the record does not name them), endb (null: no End B stored; else { amount, values: Map wide id -> value }), pat, ak | null }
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
  if (!(flags & PTF.TR)) { values[P_TRIM] = values[0]; pairs.set(P_TRIM, values[0]); values[0] = P_LEVEL_STORE_DEF; pairs.delete(0); }   // a record before 0.2.19: its LEVEL was the sound's loudness
  for (const v of pairs.values()) if (v > 127) return bad("The record stores a value out of range.");
  const out = { ok: true, len: b.length, slot: b[2], rev: b[3], flags, cat: b[6], name: nameOf(b, 7), values, pairs, xv, endb,
    pat: flags & PTF.PAT ? { note: b.slice(at.pat, at.pat + 16), flags: b.slice(at.pat + 16, at.pat + 32) } : null, ak: null,
    fx: flags & PTF.FX ? Array.from(b.slice(at.fx, at.fx + NFXP)) : null };   // (null: none stored, the unit loads its power-on effect settings)
  if (flags & PTF.AK) {                              // the block: groups present, their values (the other values of a present group are the defaults), the steps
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

// null when the unit would take bytes as a record (pt_rec_ok and up_put_raw, upreset.c; the slot and revision bytes are the unit's own and not looked at), else a short reason
export function recordProblem(bytes) {
  const b = bytes instanceof Uint8Array ? bytes : Uint8Array.from(bytes), r = parseRecord(b);
  if (!r.ok) return r.error.replace(/\.$/, "");
  let i = 0;
  while (i < 12 && b[7 + i]) { if (b[7 + i] < 32 || b[7 + i] > 126) return "the name has a character that is not printable"; i++; }
  for (; i < 12; i++) if (b[7 + i]) return "the name is not padded with 0";
  const { at } = layout(b);
  for (let j = 0; j < b[19]; j++) {                  // every stored value inside what the store reads (a byte, + 64), every id one that exists
    if (b[4] & PTF.BM) { if (b[at.pr + 16 + j] > 191) return "a value is out of range"; }
    else if (b[at.pr + 2 * j] >= L.P_COUNT || b[at.pr + 2 * j + 1] > 191) return "it stores a parameter that does not exist or a value out of range";
  }
  return null;
}

// ext (NX values or null) and endb (null, or { amount 0..100, values: Map wide id -> value }) -> the extension block bytes ([] when both are empty), as xb_block_build writes it
function buildXBlock(ext, endb) {
  if (ext && ext.length < NX) throw new Error(`The extension values are ${NX} numbers.`);
  const clamp = (v) => { if (!Number.isFinite(v)) throw new Error("An extension value is not a number."); return Math.max(-64, Math.min(127, Math.round(v))); };
  const t1 = [];
  for (let k = 0; k < NX; k++) if (ext && clamp(ext[k]) + 64 !== XB_DEFS[k]) t1.push(XW_BASE + k, clamp(ext[k]) + 64);
  let s4 = [];
  if (endb) {                                        // End B: AMOUNT + 1, the bitmap of the wide ids, the values in id order (xb_block_build)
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
  const n1 = t1.length / 2, s1 = !n1 ? [] : 2 * n1 > NX ? [3, NX, ...Array.from({ length: NX }, (_, k) => clamp(ext[k]) + 64)] : [1, t1.length, ...t1];   // (more than half off their default: the dense tag, as xb_block_build)
  const body = [XB_VER, ...s1, ...s4];
  return Uint8Array.from([body.length, ...body]);
}

// the record for a sound. values: P_COUNT numbers (each -64..127); pat {note[16], flags[16]} or null; ak: the block bytes (u16 length first) or null; ext: the NX extension
// values (-64..127) or null (all at their default); endb: End B, null or { amount 0..100, values: Map wide id -> value } (at most XB_BV_MAX values, never id 127).
// The extension block is written as xb_block_build does and only when there is something in it. Byte 5 is written 0.
// Slot and revision are 0: the unit sets them when it writes.
export function buildRecord({ name, cat = 0, values, pat = null, ak = null, ext = null, endb = null, fx = null }) {   // fx: NFXP bytes 0..255 or null (none)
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

// ---- the readable dump (for diffing): what differs from the defaults, named as the editor's pages name it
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
  // the named filter parameters say what the unit and the editor call them (1.1 naming rule), not the page title + stored code
  const nm = { P_FREEA: "MULTI CUTOFF", P_FREEB: "MULTI RES", P_FREEC: "MULTI MODE", P_FREED: "MULTI SLOPE", P_KTRK: "KEY TRACK", P_E2FLT: "FILTER ENV DEPTH",
    P_LD_FLT: "LFO 1 DEPTH", P_L2FLT: "LFO 2 DEPTH", P_CUT2: "TWIN CUTOFF", P_RES2: "TWIN RES" };
  const fix = { P_FREEA: 45, P_FREEB: 46, P_FREEC: 47, P_FREED: 48 };   // (the MULTI FILTER 1/2 ids; layout.json's ID table lists only some)
  for (const [k, v] of Object.entries(nm)) { const i = L.ID[k] ?? fix[k]; if (i != null && i < L.P_COUNT) NAMES[i] = v; }
  return NAMES;
}
export function describeRecord(r) {                  // -> { name, category, carries[], params: { "MULTI CUTOFF": "71 (6.8 kHz)" ... } }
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
  const ext = {};                                    // the extension slots off their default, by name
  r.xv?.forEach((v, k) => { if (v + 64 !== XB_DEFS[k]) ext[`X${k} ${XB_NAMES[k]}`] = String(v); });
  return { name: r.name, category: CATEGORIES[r.cat] || "-", carries: flags, params, ext, endb: r.endb ? r.endb.values.size : 0 };
}
