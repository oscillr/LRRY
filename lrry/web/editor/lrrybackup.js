// SPDX-License-Identifier: GPL-3.0-only
// L/RRY editor, Backup page: the "lrry-backup" file, its checks and decoders, and the capture / restore / verify steps.
// No DOM here (editor/index.html applies it; test_lrrybackup.mjs runs it against a simulated unit). The transport is the
// editor protocol's BACKUP_LIST / BACKUP_GET / BACKUP_PUT (EDITOR_PROTOCOL.md "v7: full backup"); requests name objects, never addresses.
//
// The objects (firmware editor_backup.c; ids are the unit's, kept as they are):
//   0         the music (FUN11, 3840 B; one part; restoring it replaces what plays, RAM only)
//   1         the settings record (palette, LEDs, HOLD, button map, favourites, MENU, MIDI learn)
//   40 + slot the saved patches, ONE PATCH AT A TIME as logical records (job A of the cloud plan, INFO 42 01 caps bit 5, value 32): the record PATCH_RAW moves, 20..583 bytes (patchrecord.js WORST),
//             its slot and revision bytes 0 (a patch is the same bytes in any slot). The wire id is 40 and the slot a byte after it; in memory a patch is the Map key 1000 + slot
//             (patchKey / patchSlot), so the rest of the code keeps numeric ids. A slot that holds one of L/RRY's sounds has no record. Listed by LIST page 1..4, not by the plain LIST
//   21..23    the pattern slots, 11 + 11 + 10 to an object, P01-11 P12-22 P23-32 (magic PTS3, compact objects: patslot.js; INFO 42 01 caps bit 2)
// The unit lists exactly these: 0, 1, 21..23 and the patches.
// "version 5" carries the patches as logical records (objects {id: 40, slot, size, crc, data}, only the saved patches, sorted by slot, any number of them, even none). The editor reads
// version 5 and the installer's file (version 1: the five objects 0, 1, 21..23, no patches); no other version.
import { BACKUP_CMD, bkU32, bkR32, bkPack, bkUnpack, bkCrc, readBackup } from "../fm1backup.js";
import { recordProblem, WORST, FIX as REC_FIX } from "./patchrecord.js";
import { PS, parsePatObject } from "./patslot.js";

export const FORMAT = "lrry-backup";
export const VERSION = 5;                      // 5 carries the patches as logical records (id 40 + slot); 1 is the installer's file (the five objects, no patches)
export const CAPS_PATTERNS = 4;                // INFO 42 01 caps, bit 2: the pattern slots (ids 21..23)
export const CAPS_PATCH16 = 16;                // bit 4: the unit holds 128 patches (INFO tag 58 01)
export const CAPS_PATCH_RECORDS = 32;          // bit 5: the patches are backed up and restored one at a time, as records (id 40, LIST page)
export const PATCH_ID = 40;                    // the wire id of a patch record (the slot is a byte after it)
export const PATCH_KEY0 = 1000;                // the Map key of the patch in slot k is PATCH_KEY0 + k
export const PATCH_SLOTS = 128, PATCH_PAGE = 32, PATCH_PAGES = PATCH_SLOTS / PATCH_PAGE, PATCH_MAX = WORST;
export const patchKey = (slot) => PATCH_KEY0 + slot;
export const isPatchKey = (key) => Number.isInteger(key) && key >= PATCH_KEY0 && key < PATCH_KEY0 + PATCH_SLOTS;
export const patchSlot = (key) => key - PATCH_KEY0;

export const GROUPS = [
  { key: "patches", label: "Patches", ids: [], dynamic: true, caps: CAPS_PATCH_RECORDS },   // the patch keys the file holds: any subset, even none (no group-completeness rule)
  { key: "patterns", label: "Pattern slots", ids: [21, 22, 23], caps: CAPS_PATTERNS },
  { key: "settings", label: "Settings", ids: [1], caps: 0 },
  { key: "music", label: "Current music", ids: [0], caps: 0 },
];
export const LRRY_IDS = [0, 1, 21, 22, 23];   // the objects other than the patches
export const RESTORE_ORDER = [21, 22, 23, 1, 0];   // after the patches (by slot); live music last
const KNOWN_IDS = LRRY_IDS;   // what a file may carry (the plain LIST of a unit has 0, 1, 21..23)
const MAX_OBJ = 3840;
const MUSIC_PARTS = 1, MUSIC_REV = 8;               // the music object: NPART 1 (byte 63) and the revision 8 (byte 67, project.c PROJ_REV: End B as its values); anything else is refused
const P_COUNT = 127;
const CATEGORIES = ["-", "BASS", "LEAD", "PAD", "PLUCK", "KEYS", "PERC", "FX", "OTHER", "ARP"];

const u16 = (b, o) => b[o] | b[o + 1] << 8;
const u32 = (b, o) => (b[o] | b[o + 1] << 8 | b[o + 2] << 16 | b[o + 3] << 24) >>> 0;
const printable = (b, from, n) => { for (let i = 0; i < n; i++) if (b[from + i] && (b[from + i] < 32 || b[from + i] > 126)) return false; return true; };
const text = (b, from, n) => { let s = ""; for (let i = 0; i < n && b[from + i]; i++) s += String.fromCharCode(b[from + i]); return s; };
export const groupOf = (id) => isPatchKey(id) ? GROUPS[0] : GROUPS.find((g) => g.ids.includes(id)) || null;
const idsOf = (g, objects) => (g.dynamic ? [...objects.keys()].filter(isPatchKey).sort((a, b) => a - b) : g.ids);

// ---- object checks: the shapes the unit insists on at commit (the unit checks again; a file that fails here is never sent)
// null when the object is acceptable for id, else a short reason
export function checkObject(id, b) {
  const n = b.length;
  if (n > MAX_OBJ) return "too large";
  if (id === 0) {                                      // the music: FUNB, 3840 B; byte 63 the parts (2), 66 P_COUNT, 67 the revision (firmware project.c PROJ_REV)
    if (n !== MAX_OBJ || u32(b, 0) !== 0x46554E42) return "not the current music of a L/RRY unit";
    if (b[63] !== MUSIC_PARTS || b[66] !== P_COUNT || b[67] !== MUSIC_REV) return "the music of an older L/RRY version; make a new backup with this version";
    return null;
  }
  if (id === 1) return n >= 64 && (u32(b, 0) === 0x4C525931 || u32(b, 0) === 0x50455234) ?  /* "LRY1" (L/RRY 0.2.1 on), "PER4" (older backups) */ null : "not a settings record";
  if (isPatchKey(id)) {                                // a patch record: as the unit reads it (up_put_raw, pt_rec_ok), and in the form PATCH_RAW moves (slot and revision 0)
    if (n < REC_FIX || n > PATCH_MAX) return "not a patch record (its size)";
    if (b[2] || b[3]) return "not a patch record as it is backed up (the slot and revision bytes are not 0)";
    const why = recordProblem(b);
    return why ? `damaged patch record (${why})` : null;
  }
  if (groupOf(id)?.key === "patterns") {
    if (!n) return null;
    return parsePatObject(id - 21, b).error ?? null;       // PTS3: the compact object of patslot.js (a PTS2 object of the 16-slot firmware is refused)
  }
  return "not an object of a L/RRY backup";
}

// ---- decoders for the preview (what is in an object), pure
// patch records (Map key -> bytes) -> [{slot, name, category}] by slot
export function decodePatches(objects) {
  const out = [];
  for (const [key, b] of objects) if (isPatchKey(key) && b && b.length >= REC_FIX) out.push({ slot: patchSlot(key), name: text(b, 7, 12), category: CATEGORIES[b[6]] || "-" });
  return out.sort((a, c) => a.slot - c.slot);
}
// a short name of what object id holds, for the messages ("patch #01 NAME"); bytes (a patch record) adds the patch's name
export function objectLabel(id, bytes = null) {
  if (isPatchKey(id)) return `patch #${String(patchSlot(id) + 1).padStart(2, "0")}${bytes && bytes.length >= REC_FIX && bytes[7] ? " " + text(bytes, 7, 12) : ""}`;
  if (id === 0) return "the current music";
  if (id === 1) return "the settings";
  if (id >= 21 && id <= 23) { const a = 11 * (id - 21) + 1, b = Math.min(32, a + 10); return `pattern slots P${String(a).padStart(2, "0")} to P${String(b).padStart(2, "0")}`; }
  return `object ${id}`;
}
// pattern objects (index = id - 21) -> [{label: "P01", name, length}]
export function decodePatterns(objects) {
  const out = [];
  objects.forEach((b, o) => {
    const r = b && parsePatObject(o, b);
    if (r?.recs) r.recs.forEach((rec, i) => out.push({ label: "P" + String(o * PS.PER + i + 1).padStart(2, "0"), name: text(rec, 8, PS.NAME), length: rec[2] }));
  });
  return out;
}
// the whole content of an archive (objects: Map id -> bytes) for the page
export function describe(objects) {
  const get = (ids) => ids.map((id) => objects.get(id) || null);
  return {
    patches: decodePatches(objects),
    patterns: decodePatterns(get(GROUPS[1].ids)),
    has: Object.fromEntries(GROUPS.map((g) => [g.key, idsOf(g, objects).some((id) => objects.has(id) && objects.get(id).length > 0)])),
    notes: [],
  };
}

// ---- INFO (cmd 1): version, and the capability tags. caps: the `42 01 caps` tag (null: a unit without it)
const TAG_LEN = { 0x55: 3, 0x4d: 4, 0x42: 3, 0x46: 4, 0x53: 3, 0x50: 3, 0x4e: 3, 0x52: 3, 0x4c: 3, 0x41: 4, 0x54: 3, 0x56: 3, 0x43: 3, 0x57: 3, 0x58: 4, 0x59: 3, 0x5a: 3, 0x5b: 3, 0x4b: 3, 0x4f: 3, 0x5c: 3, 0x5d: 3 };   // (2026-11-29: the editor's whole list, proto.js, so the reading reaches 5D)
export function parseInfo(a) {
  let pos = a.indexOf(0);
  if (pos < 1) throw new Error("The unit sent an unreadable INFO");
  const version = String.fromCharCode(...a.slice(0, pos)); pos++;
  const nNames = a[pos]; pos += 5;                     // a count of names (0 now), P_COUNT, G_COUNT, NSTEP, P_E0
  for (let i = 0; i < nNames; i++) {                   // (a longer list, of an older firmware, is stepped over)
    const end = a.indexOf(0, pos);
    if (end < 0) throw new Error("The unit sent an unreadable INFO");
    pos = end + 1;
  }
  pos += 2;                                            // NPART, song rows
  let caps = null, patchCap = null, startArea;
  while (pos < a.length && TAG_LEN[a[pos]]) {
    if (a[pos] === 0x42 && a[pos + 1] === 1) caps = a[pos + 2];
    if (a[pos] === 0x58 && a[pos + 1] === 1) patchCap = a[pos + 2] | a[pos + 3] << 7;   // the patch capacity (0.2.15)
    if (a[pos] === 0x5d && a[pos + 1] === 1) startArea = a[pos + 2];   // (2026-11-29) the official version this unit takes back: 1 V15, 2 V16, 0 neither (ota.c ota_head_kind)
    pos += TAG_LEN[a[pos]];
  }
  return { version, caps, patchCap, startArea };
}

// ---- the file
const base64 = (bytes) => { let s = ""; for (const b of bytes) s += String.fromCharCode(b); return btoa(s); };
const B64 = /^(?:[A-Za-z0-9+/]{4})*(?:[A-Za-z0-9+/]{2}==|[A-Za-z0-9+/]{3}=)?$/;
// objects: [{id (a patch: its key), bytes, raw?, problem?}] (raw: kept as read, not checked: 0.2.25). opt.patchRecords: the unit gave its patches as records (the file says so even with
// none: a file without the flag and without patches leaves a unit's patches alone); opt.notes: lines for the user
export function objectsToFile(objects, info, opt = {}) {
  const wire = (o) => (isPatchKey(o.id) ? { id: PATCH_ID, slot: patchSlot(o.id) } : { id: o.id });
  const ordered = [...objects.filter((o) => !isPatchKey(o.id)), ...objects.filter((o) => isPatchKey(o.id)).sort((a, b) => a.id - b.id)];
  const problems = ordered.filter((o) => o.raw).map((o) => ({ ...wire(o), problem: o.problem || "not checked" }));
  return {
    format: FORMAT, version: VERSION, firmware: info.version, created: new Date().toISOString(),
    patchRecords: opt.patchRecords ?? objects.some((o) => isPatchKey(o.id)),
    ...(opt.notes?.length ? { notes: opt.notes } : {}),
    ...(problems.length ? { problems } : {}),
    objects: ordered.map((o) => ({ ...wire(o), size: o.bytes.length, crc: o.bytes.length ? bkCrc(o.bytes) : 0, data: base64(o.bytes), ...(o.raw ? { raw: true, problem: o.problem || "not checked" } : {}) })),
  };
}
// Parse and check a whole file before anything is sent. Returns { version, source, firmware, created, objects: Map key -> {id, size, crc, bytes}, problems, notes,
// hasPatches (the file carries the patches as records: version 5 made by a unit with them) }.
export function readArchive(file) {
  if (typeof file === "string") { try { file = JSON.parse(file); } catch { throw new Error("This is not a backup file (it is not valid JSON)."); } }
  if (!file || typeof file !== "object" || !Array.isArray(file.objects)) throw new Error("This is not a L/RRY backup file.");
  if (file.format !== FORMAT) throw new Error("This is not a L/RRY backup file.");
  let source, items;
  const version = file.version;
  if (version === 1) {
    if (!/L\/?RRY/i.test(String(file.firmware || ""))) throw new Error("This is an FM-1 backup of another firmware, not a L/RRY one: its objects mean other things. It was not read.");
    items = readBackup(file).objects;                  // the installer's file: its own checks (ids, sizes, CRC)
    source = "lrry-backup v1";
  } else if (version === VERSION) {
    source = FORMAT; items = file.objects;
  } else throw new Error(version > VERSION ? `This backup is version ${version}; this editor reads up to version ${VERSION}. Use a newer editor.` : "This backup has an unknown version.");
  const objects = new Map();
  for (const o of items) {
    if (!o || !Number.isInteger(o.id)) throw new Error("A backup object has no id.");
    const patch = o.id === PATCH_ID;
    if (patch && version === 1) throw new Error(`This backup is version 1, which has no patch records (id ${PATCH_ID}): it is damaged.`);
    if (patch && !(Number.isInteger(o.slot) && o.slot >= 0 && o.slot < PATCH_SLOTS)) throw new Error("A patch object has no valid slot.");
    const key = patch ? patchKey(o.slot) : o.id, name = patch ? `Patch ${objectLabel(key).slice(6)}` : `Object ${o.id}`;   // (the message names)
    if (!patch && !KNOWN_IDS.includes(o.id)) throw new Error(`Unknown object id ${o.id} in this backup.`);
    if (objects.has(key)) throw new Error(patch ? `${name} is in the file twice.` : `Object ${o.id} is in the file twice.`);
    let bytes = o.bytes;
    if (!bytes) {
      if (!Number.isInteger(o.size) || o.size < 0 || o.size > MAX_OBJ || !Number.isInteger(o.crc) || o.crc < 0 || o.crc > 0xffffffff ||
          typeof o.data !== "string" || o.data.length !== 4 * Math.ceil(o.size / 3) || !B64.test(o.data)) throw new Error(`${name} is damaged.`);
      bytes = Uint8Array.from(atob(o.data), (c) => c.charCodeAt(0));
      if (bytes.length !== o.size || (o.size ? bkCrc(bytes) : 0) !== o.crc) throw new Error(`${name} failed its checksum: the file is damaged.`);
    }
    if (o.raw === true) {                              // 0.2.25: an object the backup could not check, carried as it was read (a restore skips it unless asked)
      if (patch && bytes.length > PATCH_MAX) throw new Error(`${name} is damaged.`);
      objects.set(key, { id: key, size: bytes.length, crc: bytes.length ? bkCrc(bytes) : 0, bytes, raw: true, problem: String(o.problem || "not checked") });
      continue;
    }
    const why = checkObject(key, bytes);
    if (why) throw new Error(`${name}: ${why}.`);
    objects.set(key, { id: key, size: bytes.length, crc: bytes.length ? bkCrc(bytes) : 0, bytes });
  }
  for (const g of GROUPS) {                            // a group is whole or absent; the patches are any subset
    if (g.dynamic) continue;
    const n = g.ids.filter((id) => objects.has(id)).length;
    if (n && n !== g.ids.length) throw new Error(`The ${g.label.toLowerCase()} in this file are incomplete.`);
  }
  if (!objects.has(0) || !objects.has(1) || (!objects.get(0).size && !objects.get(0).raw) || (!objects.get(1).size && !objects.get(1).raw)) throw new Error("This backup has no current music or no settings: it is not complete.");
  const problems = [...objects.values()].filter((o) => o.raw).map((o) => ({ id: o.id, problem: o.problem }));
  const hasPatches = version >= 5 && (file.patchRecords === true || [...objects.keys()].some(isPatchKey));
  const notes = Array.isArray(file.notes) ? file.notes.map(String) : [];
  return { version, source, firmware: String(file.firmware || ""), created: String(file.created || ""),
           objects, problems, notes, hasPatches };
}

// ---- the unit
const NOTES = { 1: "The unit refused the request", 2: "The unit found the data invalid", 3: "The unit is playing. Stop playback on the unit and try again",
                4: "The unit could not write its flash memory", 5: "The backup session on the unit expired. Start again" };
const rcCheck = (rc) => { if (rc) throw Object.assign(new Error(NOTES[rc] || `The unit answered error ${rc}`), { rc }); };
export const CHUNK = 256;
// LIST -> Map id -> {size, crc}; only the ids a L/RRY backup holds are kept (the patches are not in it: LIST page)
export function parseList(a) {
  if (a[0] !== 1) throw new Error("Unexpected answer from the unit");
  rcCheck(a[1]);
  const n = a[2];
  if (a.length !== 3 + n * 11) throw new Error("The unit sent an incomplete list");
  const m = new Map();
  for (let i = 0; i < n; i++) {
    const p = 3 + i * 11, id = a[p];
    if (!KNOWN_IDS.includes(id)) throw new Error(`The unit lists an object (${id}) this editor does not know. Use a newer editor.`);
    const size = bkR32(a, p + 1), crc = bkR32(a, p + 6);
    if (size > MAX_OBJ || (!size && crc)) throw new Error("The unit lists an object that is too large");
    if (LRRY_IDS.includes(id)) m.set(id, { size, crc });
  }
  return m;
}
// LIST page (1..4) -> Map patch key -> {size, crc}: per saved patch of the page's 32 slots, slot (the id byte), size u32, crc u32, in slot order
export function parsePage(a, page) {
  if (a[0] !== 1) throw new Error("Unexpected answer from the unit");
  rcCheck(a[1]);
  const n = a[2];
  if (n > PATCH_PAGE || a.length !== 3 + n * 11) throw new Error("The unit sent an incomplete list of patches");
  const m = new Map(); let last = -1;
  for (let i = 0; i < n; i++) {
    const p = 3 + i * 11, slot = a[p], size = bkR32(a, p + 1), crc = bkR32(a, p + 6);
    if (slot < PATCH_PAGE * (page - 1) || slot >= PATCH_PAGE * page || slot <= last) throw new Error(`The unit lists a patch (slot ${slot}) that does not belong on page ${page}.`);
    if (size < REC_FIX || size > PATCH_MAX) throw new Error("The unit lists a patch record of a size this editor does not know. Use a newer editor.");
    m.set(patchKey(slot), { size, crc }); last = slot;
  }
  return m;
}
// the plain LIST, and with caps bit 5 the four pages of patches merged into the same Map under their keys (the pages need the plain LIST before)
export async function listUnit(request, caps = null) {
  const list = parseList(await request([BACKUP_CMD.LIST, []], { timeout: 4000, retries: 0 }));
  if ((caps ?? 0) & CAPS_PATCH_RECORDS)
    for (let page = 1; page <= PATCH_PAGES; page++)
      for (const [k, v] of parsePage(await request([BACKUP_CMD.LIST, [page]], { timeout: 4000, retries: 0 }), page)) list.set(k, v);
  return list;
}

// Read everything the unit lists (the patterns only when its firmware has them; the patches one by one, from the pages, when it has caps bit 5). 0.2.25 (owner: one object
// object the editor did not accept stopped the whole backup): an object that cannot be read whole, changes while it is read or fails the editor's check is NOT a reason to
// stop. Its bytes (as far as they were read) go into the file flagged raw, with the reason in the file's `problems`; everything else is saved
// as usual. A restore skips a raw object unless the user asks for it (planRestore opt.includeRaw). Only a refused LIST stops the backup.
export async function captureBackup(request, info, onProgress = () => {}) {
  const list = await listUnit(request, info.caps), ids = [...LRRY_IDS.filter((id) => list.has(id)), ...[...list.keys()].filter(isPatchKey).sort((a, b) => a - b)];
  if (!list.has(0) || !list.has(1)) throw new Error("The unit does not list its music and settings: is it running L/RRY?");
  const total = ids.reduce((n, id) => n + list.get(id).size, 0); let done = 0; const got = [];
  const readOne = async (id, size) => {
    const bytes = new Uint8Array(size), patch = isPatchKey(id), wire = patch ? PATCH_ID : id;
    for (let off = 0; off < size; off += CHUNK) {
      const n = Math.min(CHUNK, size - off);
      const a = await request([BACKUP_CMD.GET, [wire, ...bkU32(off), n & 127, n >>> 7, ...(patch ? [patchSlot(id)] : [])]], { timeout: 1500, retries: 1 });
      if (a[1] === 3) throw Object.assign(new Error(NOTES[3]), { rc: 3, fatal: true });   // (playing: nothing more can be read)
      rcCheck(a[1]);
      if (a[0] !== wire || bkR32(a, 2) !== off || (a[7] | a[8] << 7) !== n) throw new Error("Unexpected answer from the unit");
      bytes.set(bkUnpack(a.slice(9), n), off);
      done += n; onProgress(Math.min(done, total), total);
    }
    return bytes;
  };
  for (const id of ids) {
    const { size, crc } = list.get(id);
    let bytes = null, problem = null;
    try {
      bytes = await readOne(id, size);
      if ((size ? bkCrc(bytes) : 0) !== crc) problem = "it changed on the unit while it was read (checksum)";
      else { const why = checkObject(id, bytes); if (why) problem = `this editor does not recognise it (${why})`; }
    } catch (e) {
      if (e.fatal) throw e;
      problem = `it could not be read (${e.message})`; bytes = bytes || new Uint8Array(0);
    }
    got.push(problem ? { id, bytes: bytes || new Uint8Array(0), raw: true, problem } : { id, bytes });
  }
  if (got.every((o) => o.raw)) throw new Error(`Nothing could be read from the unit: ${got[0]?.problem ?? "no answer"}.`);
  const records = ((info.caps ?? 0) & CAPS_PATCH_RECORDS) !== 0;
  const file = objectsToFile(got, info, { patchRecords: records, notes: records ? [] : ["This unit's firmware cannot back up patches one at a time (it needs L/RRY with INFO caps bit 5): this file has no patches."] });
  readArchive(file);                                   // what was read must pass the same checks a restore applies (raw objects are carried as they are)
  return file;
}
// the lines that tell the user which objects are in a file only as raw data
export const rawLines = (problems, objects = null) => (problems || []).map((p) => `Object ${p.id} (${objectLabel(p.id, objects?.get(p.id)?.bytes)}) could not be checked: ${p.problem}. It is saved as raw data; a restore skips it unless you ask for it.`);

// What a restore would do. sel: Set of group keys. list: listUnit(request, caps) now (the patches included). caps: INFO caps (null unknown). Returns
// { steps: [{id, size, crc, bytes, group}], excluded: [{key, label, reason}], skipped: [keys of the patches the unit holds as the file does], caps }; nothing is sent. A patch step is
// {id: 40, slot, key, size, crc, bytes, group: "patches"}: a PUT of the record, or (size 0) of nothing, which removes the slot's record. The patches are made EXACTLY the file's: one PUT
// for each patch whose size or CRC differs on the unit (an identical one is not written again) and a removal for each slot the unit has saved and the file has not.
// opt.includeRaw (0.2.25): also send the objects the backup could not check (the unit checks them at commit and refuses what it cannot load).
export function planRestore(archive, list, caps, sel, opt = {}) {
  const steps = [], excluded = [], skipped = [];
  for (const g of GROUPS) {
    if (!sel.has(g.key)) continue;
    let reason = null;
    if (g.key === "patches") {
      if (!archive.hasPatches) reason = "not in this file";
      else if (!((caps ?? 0) & g.caps)) reason = "this unit's firmware cannot restore patches one at a time (update it first)";
    } else if (g.caps && ((caps ?? 0) & g.caps) !== g.caps) reason = "this unit's firmware cannot restore them (update it first)";
    else if (!g.ids.every((id) => archive.objects.has(id))) reason = "not in this file";
    else if ((g.key === "settings" || g.key === "music") && list.get(g.ids[0])?.size !== archive.objects.get(g.ids[0]).size) reason = "the file was made by another L/RRY version (its size differs from the unit's)";
    if (reason) { excluded.push({ key: g.key, label: g.label, reason }); continue; }
    if (g.dynamic) {
      const inFile = idsOf(g, archive.objects);
      for (const key of inFile) {
        const o = archive.objects.get(key), label = `${g.label}: ${objectLabel(key, o.bytes)}`;
        if (o.raw && (!opt.includeRaw || !o.size)) { excluded.push({ key: g.key, id: key, label, reason: `it could not be checked when the backup was made (${o.problem}); the unit keeps what it holds there` }); continue; }
        const now = list.get(key);
        if (now && now.size === o.size && now.crc === o.crc) { skipped.push(key); continue; }
        steps.push({ id: PATCH_ID, slot: patchSlot(key), key, size: o.size, crc: o.crc, bytes: o.bytes, group: g.key });
      }
      for (const key of [...list.keys()].filter(isPatchKey))
        if (!archive.objects.has(key)) steps.push({ id: PATCH_ID, slot: patchSlot(key), key, size: 0, crc: 0, bytes: new Uint8Array(0), group: g.key });
      continue;
    }
    for (const id of g.ids) {
      const o = archive.objects.get(id);
      if (o.raw && !opt.includeRaw) { excluded.push({ key: g.key, id, label: `${g.label}: object ${id} (${objectLabel(id)})`, reason: `it could not be checked when the backup was made (${o.problem}); the unit keeps what it holds there` }); continue; }
      steps.push({ id, size: o.size, crc: o.crc, bytes: o.bytes, group: g.key });
    }
  }
  const rank = (s) => (s.key !== undefined ? s.slot : 200 + RESTORE_ORDER.indexOf(s.id));   // the patches first, by slot
  steps.sort((a, b) => rank(a) - rank(b));
  return { steps, excluded, skipped, caps };
}
// Send the steps, one object at a time (begin, 256-byte pieces, commit: the unit checks the CRC and the content, then writes; the old copy
// stays valid until the new one is complete). A patch is a PUT of id 40 with its slot byte at the begin; every patch is its own atomic sequence. Stops at the first error.
// Never aborts silently: the result says what was written (a patch by its key).
export async function runRestore(request, plan, onProgress = () => {}) {
  const written = [], total = plan.steps.reduce((n, s) => n + s.size, 0); let done = 0;
  const put = async (args) => { const a = await request([BACKUP_CMD.PUT, args], { timeout: 6000, retries: 0 }); rcCheck(a[2]); };
  for (const s of plan.steps) {
    const at = s.key ?? s.id;
    try {
      await put([0, s.id, ...bkU32(s.size), ...bkU32(s.crc), ...(s.key !== undefined ? [s.slot] : [])]);
    } catch (e) { return { written, failed: { id: at, message: e.message, rc: e.rc } }; }
    try {
      for (let off = 0; off < s.size; off += CHUNK) {
        const piece = s.bytes.subarray(off, off + CHUNK);
        await put([1, s.id, ...bkU32(off), ...bkPack(piece)]);
        done += piece.length; onProgress(done, total);
      }
      await put([2, s.id]);
    } catch (e) {
      await put([3, s.id]).catch(() => {});
      return { written, failed: { id: at, message: e.message, rc: e.rc } };
    }
    written.push(at);
  }
  return { written, failed: null };
}
// After a restore: a fresh LIST (the patch pages too). The patch and pattern objects must equal the file's (size and CRC; a removed patch must be gone). The music and the settings are
// checked by the unit at commit but may read back in the unit's own normal form (an older record is brought up to date), so they are not compared.
export async function verifyRestore(request, plan) {
  const list = await listUnit(request, plan.caps), same = [], differ = [], notCompared = [];
  for (const s of plan.steps) {
    if (s.id === 0 || s.id === 1) { notCompared.push(s.id); continue; }
    const at = s.key ?? s.id, now = list.get(at);
    ((s.key !== undefined && !s.size ? !now : now && now.size === s.size && now.crc === s.crc) ? same : differ).push(at);
  }
  return { same, differ, notCompared };
}
export const fileName = (prefix, d = new Date()) => `${prefix}-${d.getFullYear()}-${String(d.getMonth() + 1).padStart(2, "0")}-${String(d.getDate()).padStart(2, "0")}-${String(d.getHours()).padStart(2, "0")}${String(d.getMinutes()).padStart(2, "0")}.json`;
