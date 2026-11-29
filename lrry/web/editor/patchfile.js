// SPDX-License-Identifier: GPL-3.0-only
// L/RRY editor: the "lrry-patches" file and the "item" the librarian works with. No DOM, no I/O (the page reads and saves the text).
//
// A file is JSON: { format: "lrry-patches", version: 1, firmware, created, source, patches: [ ... ] }. Each patch:
//   number     the slot it came from, as the unit shows it (#NN, 1..128), or absent
//   name, category (its name). (Files written before 2026-11 also have "engine", a name: it is read past and no longer written: a record's byte 5 is reserved now.)
//   saved      true: the patch is a saved record of the slot; false: the slot held the unit's sound (a copy of its values only: "approximate")
//   record     base64 of the unit's STORED RECORD, lossless (PATCH_RAW; patchrecord.js), with its CRC-32 in crc32 (8 hex digits)
//   values     (approximate patches only) the P_COUNT parameter values, a numbers array
//   params     the readable dump: what differs from the defaults, named as the editor's pages name it. For reading and diffing; never read back
// The record is authoritative. An item (below) is what the page holds for a patch from a unit or a file.
import { L } from "./layout.js";
import { bkCrc } from "../fm1backup.js";
import { parseRecord, describeRecord, CATEGORIES } from "./patchrecord.js";

export const FORMAT = "lrry-patches", FILE_VERSION = 1;
export const hex8 = (n) => (n >>> 0).toString(16).padStart(8, "0");
export function toBase64(bytes) { let s = ""; for (let i = 0; i < bytes.length; i += 0x8000) s += String.fromCharCode(...bytes.subarray(i, i + 0x8000)); return btoa(s); }
export function fromBase64(text) {
  if (typeof text !== "string" || !/^[A-Za-z0-9+/]*={0,2}$/.test(text.replace(/\s+/g, ""))) throw new Error("not base64");
  const s = atob(text.replace(/\s+/g, "")), out = new Uint8Array(s.length);
  for (let i = 0; i < s.length; i++) out[i] = s.charCodeAt(i);
  return out;
}

// ---- items
// { number (1..128 | null), name, cat (index), catName, kind: "record" | "approx", record (Uint8Array) | null, crc, values (approx) | null,
//   source, params, warnings: [], error: null | text }
export function itemFromRecord(record, { number = null, source = "unit", warnings = [] } = {}) {
  const r = parseRecord(record);
  if (!r.ok) return { number, name: "?", cat: 0, catName: "-", kind: "record", record: null, crc: 0, values: null, source, params: {}, warnings, error: r.error };
  return { number, name: r.name, cat: r.cat, catName: CATEGORIES[r.cat] || "-", kind: "record", record: Uint8Array.from(record),
    crc: bkCrc(record), values: null, source, params: describeRecord(r).params, warnings, error: null, carries: describeRecord(r).carries };
}
export function itemApprox({ number = null, name, cat = 0, values, source = "unit" }) {
  return { number, name, cat, catName: CATEGORIES[cat] || "-", kind: "approx", record: null, crc: 0, values: values.slice(), source,
    params: {}, warnings: ["The unit's sound: a copy of its values (its arp block and pattern are not copied)."], error: null };
}

// ---- writing a file
function fileEntry(it) {
  const e = { number: it.number ?? undefined, name: it.name, category: it.catName, saved: it.kind === "record" };
  if (it.kind === "record") { e.crc32 = hex8(it.crc); e.record = toBase64(it.record); }
  else { e.approximate = true; e.values = it.values; }
  e.params = it.params;
  return e;
}
export function buildFile(items, { firmware = "", source = "" } = {}) {
  return { format: FORMAT, version: FILE_VERSION, app: "L/RRY editor", firmware, created: new Date().toISOString().slice(0, 19) + "Z", source, patches: items.map(fileEntry) };
}
export const stringifyFile = (f) => JSON.stringify(f, null, 1) + "\n";
export function fileName(items, kind = "") {
  const stamp = new Date().toISOString().slice(0, 10);
  if (items.length === 1) return `${items[0].name.replace(/[^A-Za-z0-9 _.-]/g, "").trim().replace(/ +/g, "-") || "patch"}.lrry-patches.json`;
  return `lrry-${kind || "patches"}-${items.length}-${stamp}.lrry-patches.json`;
}

// ---- reading a file: { ok, error, items, problems: [text], firmware, source }
export function parseFile(text) {
  let j;
  try { j = JSON.parse(text); } catch { return { ok: false, error: "This is not a JSON file." }; }
  if (!j || j.format !== FORMAT) return { ok: false, error: "This is not a L/RRY patch file." };
  if (!Number.isInteger(j.version) || j.version > FILE_VERSION) return { ok: false, error: `This patch file is version ${j.version}; this editor reads version ${FILE_VERSION}.` };
  if (!Array.isArray(j.patches)) return { ok: false, error: "The file has no list of patches." };
  const items = [], problems = [];
  j.patches.forEach((p, i) => {
    const where = `Patch ${i + 1}${typeof p?.name === "string" ? ` (${p.name})` : ""}`;
    const number = Number.isInteger(p?.number) && p.number >= 1 && p.number <= 128 ? p.number : null;
    const bad = (why) => { problems.push(`${where}: ${why}`); };
    if (!p || typeof p !== "object") return bad("not a patch.");
    if (typeof p.record === "string") {
      let bytes;
      try { bytes = fromBase64(p.record); } catch { return bad("the record is damaged (not base64)."); }
      if (p.crc32 != null && hex8(bkCrc(bytes)) !== String(p.crc32).toLowerCase().padStart(8, "0")) return bad("the record fails its checksum, so it was damaged or edited.");
      const it = itemFromRecord(bytes, { number, source: "file" });
      if (it.error) return bad(it.error);
      items.push(it);
    } else if (p.approximate && Array.isArray(p.values)) {
      if (typeof p.name !== "string" || !/^[ -~]{1,12}$/.test(p.name)) return bad("the name is not usable.");
      if (p.values.length !== L.P_COUNT || p.values.some((v) => !Number.isInteger(v) || v < -64 || v > 127)) return bad("the values are not this unit's parameters.");
      items.push(itemApprox({ number, name: p.name, cat: Math.max(0, CATEGORIES.indexOf(p.category)), values: p.values, source: "file" }));
    } else bad("it has neither a record nor values.");
  });
  return { ok: true, items, problems, firmware: String(j.firmware ?? ""), source: String(j.source ?? "") };
}

// a dropped file's kind from its bytes: "patches" (JSON), or "unknown"
export function sniff(bytes, name = "") {
  if (bytes[0] === 0x7b || bytes[0] === 0x20 || bytes[0] === 0x0a || bytes[0] === 0xef) {
    const head = new TextDecoder().decode(bytes.subarray(0, 400));
    if (head.includes('"lrry-patches"')) return "patches";
    return /\.json$/i.test(name) ? "patches" : "unknown";
  }
  return "unknown";
}
