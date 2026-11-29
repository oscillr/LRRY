// SPDX-License-Identifier: GPL-3.0-only
// The Backup page's logic (editor/lrrybackup.js) against a simulated unit (editor/mockunit.js): INFO, the "lrry-backup" file round trip,
// every refusal before a write, the restore order and what is reported, the safety backup, the verify and the installer's file.
import { PATCH_ID, VERSION, GROUPS, LRRY_IDS, RESTORE_ORDER, patchKey, patchSlot, isPatchKey, objectLabel, parseInfo, parseList, parsePage, readArchive, objectsToFile, captureBackup, planRestore, runRestore,
         verifyRestore, describe, checkObject, listUnit, fileName, rawLines } from "./editor/lrrybackup.js";
import { MockUnit, buildPatchRecord, buildPatternObject } from "./editor/mockunit.js";
import { buildRecord, parseRecord, storeDefaults, PTF, XB_DEFS } from "./editor/patchrecord.js";
import { CMD } from "./editor/proto.js";
import { readFileSync } from "node:fs";
import { bkCrc, bkPack, bkManifest, bkU32, readBackup, captureBackup as installerCapture, restoreBackup as restoreInst, parseInfo as parseInfoInst } from "./fm1backup.js";

let fails = 0;
const ok = (c, what) => { console.log(`${what.padEnd(100)} ${c ? "ok" : "FAIL"}`); if (!c) fails++; };
const athrows = async (f, re) => { try { await f(); return false; } catch (e) { return re ? re.test(e.message) : true; } };
const throwsMsg = (f, re) => { try { f(); return false; } catch (e) { return re.test(e.message); } };
const all = new Set(GROUPS.map((g) => g.key));
const clone = (x) => JSON.parse(JSON.stringify(x));
const same = (a, b) => a.length === b.length && a.every((v, i) => v === b[i]);
const nothing = new Uint8Array(0);
const patchRows = (u) => [...u.patches.keys()].sort((a, b) => a - b).map((k) => `${k}:${bkCrc(u.patchBytes(k))}`).join();   // the unit's saved patches: slot and CRC of the record
const bytesOf = (a) => new Map([...a.objects].map(([id, o]) => [id, o.bytes]));

// ---- INFO and the list
{
  const u = new MockUnit();
  const info = parseInfo(await u.request([1, []]));
  ok(info.version === "L/RRY 0.2.25 bet" && info.caps === 63 && info.patchCap === 128, "INFO: version, backup caps 63 (bit 2: pattern slots, bit 4: 128 patches, bit 5: patch records), patch capacity 128");
  ok(parseInfo(await new MockUnit({ caps: 3 }).request([1, []])).caps === 3, "INFO: a unit without bit 2 reports caps 3");
  const wire = await u.request([65, []]);
  ok(wire[0] === 1 && wire[1] === 0 && wire[2] === 5 && Array.from({ length: 5 }, (_, i) => wire[3 + 11 * i]).join() === "0,1,21,22,23", "LIST (caps 63): 5 ids, 0 1 21 22 23 (editor_backup.c ED_BK_IDS); the patch chunk ids 6 7 9..12 27..31 35..39 are not listed");
  const list = await listUnit((r, o) => u.request(r, o));
  ok(same([...list.keys()].sort((a, b) => a - b), LRRY_IDS) && list.get(21).size > 8 && list.get(2) === undefined, "LIST: the 5 objects other than patches (the music, the settings, the pattern slots)");
  const full = await listUnit((r, o) => u.request(r, o), 63);
  ok(same([...full.keys()].filter(isPatchKey), [1000, 1001, 1005, 1064]) && full.size === 9 && full.get(patchKey(0)).size === u.patchBytes(0).length && full.get(patchKey(0)).crc === bkCrc(u.patchBytes(0)), "LIST + pages: the four saved patches (slots 0 1 5 64) are merged into the same Map under their keys, with the record's size and CRC");
  const pg = await u.request([65, [1]]);
  ok(pg[0] === 1 && pg[1] === 0 && pg[2] === 3 && pg[3] === 0 && pg.length === 3 + 3 * 11 && (await u.request([65, [3]]))[2] === 1 && (await u.request([65, [2]]))[2] === 0, "LIST page 1: 3 patches (slot, size u32, crc u32), page 3 holds slot 64, page 2 none");
  ok((await u.request([65, [0]]))[1] === 1 && (await u.request([65, [5]]))[1] === 1, "LIST page 0 and 5: rc 1");
  const fresh = new MockUnit();
  ok((await fresh.request([65, [1]]))[1] === 5, "LIST page before the plain LIST: rc 5 (stale)");
  await fresh.request([65, []]); fresh.playing = true;
  ok((await fresh.request([65, [1]]))[1] === 3, "LIST page while playing: rc 3");
  const c7 = await listUnit((r, o) => new MockUnit({ caps: 7 }).request(r, o));
  ok(c7.size === 5 && !c7.has(13) && !c7.has(27), "LIST of a unit with caps 7 (an older firmware): the 5 objects of today, the other ids it lists are left out");
  const old = await listUnit((r, o) => new MockUnit({ caps: 3 }).request(r, o));
  ok(old.size === 2 && !old.has(13) && !old.has(21), "LIST of a 0.2.13 unit (16 ids, six of them patch chunks an older firmware lists): music and settings only here, no multis, no patterns");
  const o31 = new MockUnit({ caps: 31 }), l31 = await listUnit((r, o) => o31.request(r, o), 31);
  ok(l31.size === 5 && [...l31.keys()].every((k) => !isPatchKey(k)) && (await o31.request([65, [1]]))[1] === 1, "LIST of a unit with caps 31 (no bit 5): the chunk ids it lists are ignored, no patches, a page answers rc 1");
  ok(throwsMsg(() => parseList([1, 3, 0]), /playing/), "LIST while playing (rc 3): says to stop playback");
  ok(throwsMsg(() => parseList([1, 0, 1, 99, ...bkU32(0), ...bkU32(0)]), /newer editor/), "LIST: an unknown object id is refused");
  const pgOk = [1, 0, 1, 40, ...bkU32(50), ...bkU32(7)];
  ok(parsePage(pgOk, 2).get(patchKey(40)).size === 50 && throwsMsg(() => parsePage(pgOk, 1), /page 1/) && throwsMsg(() => parsePage([1, 0, 1, 40, ...bkU32(19), ...bkU32(7)], 2), /size/) && throwsMsg(() => parsePage([1, 0, 1, 40, ...bkU32(586), ...bkU32(7)], 2), /size/)
     && throwsMsg(() => parsePage([1, 0, 2, 40, ...bkU32(50), ...bkU32(7), 40, ...bkU32(50), ...bkU32(7)], 2), /page 2/) && throwsMsg(() => parsePage(pgOk.slice(0, 10), 2), /incomplete/) && throwsMsg(() => parsePage([1, 5, 0], 1), /expired|Start again/),
     "LIST page: a slot off the page, out of order, a size outside 20..583, a short reply and rc 5 are refused");
}

// ---- checks of single objects
{
  const pa = buildPatternObject(0, { 0: { name: "X" } }), pc = buildPatchRecord({ name: "P", cat: 2 });
  ok(checkObject(21, pa) === null && checkObject(patchKey(3), pc) === null && checkObject(21, new Uint8Array(0)) === null, "objects: a good pattern object, a patch record and an empty pattern object pass");
  const t = (id, b, f) => { const c = b.slice(); f(c); return checkObject(id, c) !== null; };
  const music = new MockUnit({ seed: false }).objs.get(0);
  ok(checkObject(0, music) === null && t(0, music, (c) => { c[63] = 4; }) && t(0, music, (c) => { c[67] = 4; }) && t(0, music, (c) => { c[67] = 5; }) && t(0, music, (c) => { c[67] = 6; }) && t(0, music, (c) => { c[66] = 122; }) && t(0, music, (c) => { c[0] ^= 1; }) && checkObject(0, music.slice(0, 3000)) !== null
     && /older L\/RRY version/.test(checkObject(0, music.map((x, i) => i === 63 ? 4 : x))),
     "objects: the music of one part and revision 8 passes; one of four parts (byte 63), revision 4, 5 or 6 (byte 67), another P_COUNT, a bad magic or size is refused, the old one with a clear reason");
  const at = 8 + 11;   // (the second slot's record would be later; the first slot's record starts at 8: rlen 2, flags, LEN, DIV, SWING, GATE, nlen, name ...)
  ok(t(21, pa, (c) => { c[0] ^= 1; }) && t(21, pa, (c) => { c[8 + 3] = 0; }) && t(21, pa, (c) => { c[8 + 8] = 3; }) && t(21, pa, (c) => { c[8 + 2] = 4; }) &&
     t(21, pa, (c) => { c[6] = 10; }) && t(21, pa, (c) => { c[4]--; }) && t(21, pa, (c) => { c[8 + 6] = 0; }) && checkObject(21, pa.slice(0, 300)) !== null && checkObject(23, pa) !== null && checkObject(21, new Uint8Array(0)) === null,
     "objects: a pattern object with a bad magic, LEN, name, flag bits, slot count, length, GATE or size, or another object's slot count, is refused; length 0 (the defaults again) passes");
  ok(checkObject(21, (() => { const c = pa.slice(); c[3] = 0x32; return c; })()) === "a pattern slot object of an older firmware (16 slots)", "objects: a PTS2 object of the 16-slot firmware is refused with that reason");
  const v = storeDefaults(0); v[45] = 60; v[46] = 20;
  const pv = buildRecord({ name: "VALUES", values: v }), ex = buildRecord({ name: "XBLOCK", values: v, ext: XB_DEFS.map((d, k) => (k === 6 ? 10 : d - 64)), endb: { amount: 50, values: new Map([[9, 5]]) } });
  const k = patchKey(7);
  ok(checkObject(k, ex) === null && checkObject(k, pv) === null && (ex[4] & PTF.XB), "objects: a patch record with values, and one with the extension block and End B, pass");
  ok(t(k, pc, (c) => { c[2] = 3; }) && t(k, pc, (c) => { c[3] = 1; }) && t(k, pc, (c) => { c[0]++; }) && t(k, pc, (c) => { c[4] &= ~PTF.CB; }) && t(k, pc, (c) => { c[7] = 0; }) && t(k, pc, (c) => { c[8] = 7; }) && t(k, pc, (c) => { c[18] = 65; c[10] = 0; })
     && checkObject(k, pc.slice(0, 19)) !== null && checkObject(k, nothing) !== null && checkObject(k, new Uint8Array(567)) !== null,
     "objects: a patch record with a slot or revision byte not 0, a wrong length field, no CB flag, no name, a control character or a gap in its name, a size under 20, 0 or over 583 is refused");
  ok(t(k, pv, (c) => { c[c.length - 1] = 200; }) && t(k, pv, (c) => { c[20] = 127; }) && t(k, pv, (c) => { c[19]++; }) && t(k, ex, (c) => { c[21] = 2; }) && t(k, ex, (c) => { c[20]++; }) && t(k, ex, (c) => { c[4] &= ~PTF.XB; }),
     "objects: a patch record with a value byte over 191, a parameter id that does not exist, a wrong value count, an extension block of version 2, a block length off by one or the flag cleared is refused");
  ok(checkObject(40, pc) !== null && checkObject(6, pc) !== null, "objects: the bare wire id 40 and an id the unit does not list (6) are no objects of a backup");
  ok(checkObject(0, new Uint8Array(3840)) !== null && checkObject(1, new Uint8Array(584)) !== null && checkObject(2, new Uint8Array(0)) !== null, "objects: music / settings without their magic, and a retired id, are refused");
  ok(objectLabel(patchKey(6), pc) === "patch #07 P" && objectLabel(patchKey(127)) === "patch #128" && objectLabel(6) === "object 6" && patchSlot(patchKey(9)) === 9 && !isPatchKey(40) && !isPatchKey(1128) && isPatchKey(1127), "labels: patch #NN NAME from the slot (1-based, as the Patches page) and the record");
}

// ---- capture, file, round trip
const A = new MockUnit();
const info = parseInfo(await A.request([1, []]));
const seen = []; const rqA = (r, o) => A.request(r, o);
const file = await captureBackup(rqA, info, (d, t) => seen.push([d, t]));
const archive = readArchive(JSON.stringify(file));
ok(file.format === "lrry-backup" && file.version === 5 && VERSION === 5 && file.firmware === info.version && file.objects.length === 9 && file.patchRecords === true && !Number.isNaN(Date.parse(file.created)), "file: format lrry-backup, version 5, firmware, date, 9 objects (5 others and the 4 saved patches)");
ok(file.objects.slice(5).every((o, i) => o.id === 40 && o.slot === [0, 1, 5, 64][i] && o.size >= 20 && o.size <= 583) && file.objects.slice(0, 5).every((o) => o.id !== 40) && archive.hasPatches && !archive.notes.length, "file: the patches are {id: 40, slot, size, crc, data} objects, sorted by slot, after the other objects");
ok(seen.at(-1)[0] === seen.at(-1)[1] && seen.length > 10, "capture: progress ends at the total");
ok(LRRY_IDS.every((id) => same(archive.objects.get(id).bytes, A.objs.get(id) || new Uint8Array(0))) && [...A.patches.keys()].every((k) => same(archive.objects.get(patchKey(k)).bytes, A.patchBytes(k))) && archive.objects.size === 9,
   "round trip: capture -> JSON -> bytes equal the unit's objects, empty ones as 0, and each patch equals the record the unit gives out");
const d = describe(bytesOf(archive));
ok(d.patches.map((p) => `${p.slot}:${p.name}:${p.category}`).join() === "0:WARM PAD:PAD,1:SUB BASS:BASS,5:BELL:KEYS,64:HIGH LEAD:LEAD", "preview: patch names and categories by slot");
ok(d.patterns.length === 32 && d.patterns[2].label === "P03" && d.patterns[2].name === "PAT THREE" && d.patterns[2].length === 12 && d.patterns[31].label === "P32" && d.patterns[31].name === "SEVEN EIGHT" && d.patterns[31].length === 14 && d.patterns[0].name === "MORODER OCT", "preview: 32 pattern slots by name and length (P03 PAT THREE 12, P32 SEVEN EIGHT 14)");
ok(await athrows(() => captureBackup((r, o) => { const x = new MockUnit(); x.playing = true; return x.request(r, o); }, info), /playing/), "capture while the unit plays: refused with a plain message");
{
  const u = new MockUnit(); let n = 0;
  const f2 = await captureBackup(async (r, o) => { const a = await u.request(r, o); if (r[0] === 66 && ++n === 3) u.objs.get(0)[3000] ^= 1; return a; }, info);
  const a2 = readArchive(JSON.stringify(f2));
  ok(f2.problems?.length === 1 && f2.problems[0].id === 0 && /changed/.test(f2.problems[0].problem) && a2.objects.get(0).raw && a2.objects.size === 9 && rawLines(a2.problems)[0].startsWith("Object 0 (the current music) could not be checked"),
     "capture (0.2.25): an object that changes during the read is kept as raw data with a warning line; the backup goes on");
}
{   // more than 32 patches: the four pages, every patch read in pieces of 256 (a record of up to 583 bytes needs three)
  const U = new MockUnit({ seed: false }), want = [];
  for (let slot = 0; slot < 128; slot += 3) {            // 43 patches over all four pages; a few with the extension block and End B
    const more = slot % 9 === 0 ? { ext: XB_DEFS.map((d, k) => (k === slot % 15 ? d - 64 + 3 : d - 64)), endb: { amount: 30, values: new Map(Array.from({ length: 32 }, (_, i) => [i + 1, i - 10])) } } : {};
    U.setRecord(slot, buildPatchRecord({ name: `PATCH ${slot}`, cat: slot % 9, values: storeDefaults().map((v, i) => (i === 50 + slot % 20 ? v + 1 : v)), ...more })); want.push(slot);
  }
 
  const rq = (r, o) => U.request(r, o), pagesSeen = [], gets = [];
  const f = await captureBackup(async (r, o) => { if (r[0] === 65 && r[1].length) pagesSeen.push(r[1][0]); if (r[0] === 66 && r[1][0] === 40) gets.push(r[1].length); return rq(r, o); }, info);
  const a = readArchive(JSON.stringify(f)), keys = [...a.objects.keys()].filter(isPatchKey);
  ok(want.length === 43 && same(pagesSeen, [1, 2, 3, 4]) && same(keys, want.map(patchKey)) && want.every((k) => same(a.objects.get(patchKey(k)).bytes, U.patchBytes(k))) && gets.every((n) => n === 9) && gets.length >= 43,
     "capture: 43 patches over the four LIST pages (1..4), each read with GET 40 (9 byte requests with the slot), every record equals the unit's");
  {   // a record of over 256 bytes (the extension block, End B with 60 values and 100 values off their default) is read in two pieces
    const vv = storeDefaults().map((v, i) => (i >= 20 && i < 120 ? (v >= 100 ? v - 1 : v + 1) : v));
    U.setRecord(126, buildPatchRecord({ name: "BIGGEST", values: vv, ext: XB_DEFS.map((d) => d - 64 + 1), endb: { amount: 70, values: new Map(Array.from({ length: 60 }, (_, i) => [i, i])) } }));
    const g = []; const f2 = await captureBackup(async (r, o) => { if (r[0] === 66 && r[1][8] === 126) g.push(r[1][6] | r[1][7] << 7); return rq(r, o); }, info), a2 = readArchive(JSON.stringify(f2));
    ok(a2.objects.get(patchKey(126)).size > 256 && g.length === 2 && g[0] === 256 && same(a2.objects.get(patchKey(126)).bytes, U.patchBytes(126)) && parseRecord(a2.objects.get(patchKey(126)).bytes).ok, `capture: a ${a2.objects.get(patchKey(126)).size} byte record is read in two pieces (256 and the rest) and equals the unit's`);
    U.patches.delete(126);
  }
  const seen = []; await captureBackup(rq, info, (d, t) => seen.push([d, t]));
  const total = [...(await listUnit(rq, 63)).values()].reduce((n, o) => n + o.size, 0);
  ok(seen.at(-1)[0] === total && seen.at(-1)[1] === total, "capture: progress counts the bytes of the patches too and ends at the total");
}
{   // a patch that changes while it is read: kept raw with the problem noted, the rest saved
  const U = new MockUnit(); let n = 0;
  const f = await captureBackup(async (r, o) => {
    if (r[0] === 66 && r[1][0] === 40 && r[1][8] === 5 && ++n === 1) { const b = U.patchBytes(5); b[6] = (b[6] + 1) % 9; U.setRecord(5, b); }   // (the category changed on the unit's panel after the LIST)
    return U.request(r, o);
  }, info);
  const a = readArchive(JSON.stringify(f)), p5 = a.objects.get(patchKey(5));
  ok(f.problems?.length === 1 && f.problems[0].id === 40 && f.problems[0].slot === 5 && /changed/.test(f.problems[0].problem) && p5.raw && a.problems[0].id === patchKey(5) && !a.objects.get(patchKey(0)).raw
     && rawLines(a.problems, a.objects)[0].startsWith("Object 1005 (patch #06 ") && a.objects.size === 9,
     "capture: a patch that changes on the unit while it is read is kept as raw data with a warning line naming it; the other patches and objects are saved");
  const V = new MockUnit({ seed: false });
  const pl = planRestore(a, await listUnit((r, o) => V.request(r, o), 63), 63, new Set(["patches"])), pi = planRestore(a, await listUnit((r, o) => V.request(r, o), 63), 63, new Set(["patches"]), { includeRaw: true });
  ok(!pl.steps.some((s) => s.slot === 5) && pl.excluded.some((x) => x.id === patchKey(5) && /could not be checked/.test(x.reason)) && pi.steps.some((s) => s.slot === 5) && pl.steps.length === 3, "restore plan: the raw patch is skipped (and said so) unless the user asks for it");
}
{   // a unit without caps bit 5 gives no patches, and the result says so
  const U = new MockUnit({ caps: 31 }), inf = parseInfo(await U.request([1, []]));
  const f = await captureBackup((r, o) => U.request(r, o), inf), a = readArchive(JSON.stringify(f));
  ok(f.version === 5 && f.patchRecords === false && !f.objects.some((o) => o.id === 40) && a.hasPatches === false && /cannot back up patches one at a time/.test(f.notes?.[0] ?? "") && a.notes.length === 1 && a.objects.size === 5,
     "capture: a unit without caps bit 5 (an older firmware) gives no patches; the file says so (a note, patchRecords false) and holds the rest");
}

// ---- reading files: every refusal comes before any write
{
  const bad = (f) => { const c = clone(file); f(c); return c; };
  ok(throwsMsg(() => readArchive("{ nope"), /JSON/), "file: not JSON");
  ok(throwsMsg(() => readArchive({ format: "something", objects: [] }), /not a L\/RRY/), "file: another format");
  ok(throwsMsg(() => readArchive(bad((c) => { c.version = 6; })), /newer editor/), "file: a newer version is refused with a plain message");
  ok(throwsMsg(() => readArchive(bad((c) => { c.version = 2; })), /unknown version/) && throwsMsg(() => readArchive(bad((c) => { c.version = 4; })), /unknown version/), "file: versions 2 to 4 of the lrry-backup format are not read");
  ok(throwsMsg(() => readArchive(bad((c) => { const o = c.objects.find((x) => x.id === 21); o.crc = (o.crc ^ 1) >>> 0; })), /checksum/), "file: a damaged object (CRC) is refused");
  ok(throwsMsg(() => readArchive(bad((c) => { const o = c.objects.find((x) => x.id === 21); o.data = o.data.slice(0, -4); })), /damaged/), "file: a truncated object is refused");
  ok(throwsMsg(() => readArchive(bad((c) => { c.objects.push(c.objects[2]); })), /twice/), "file: an object listed twice is refused");
  ok(throwsMsg(() => readArchive(bad((c) => { c.objects[2].id = 99; })), /Unknown object/), "file: an unknown id is refused");
  ok(throwsMsg(() => readArchive(bad((c) => { c.objects = c.objects.filter((o) => o.id !== 22); })), /incomplete/), "file: a group with a missing object (patterns without id 22) is refused");
  ok(throwsMsg(() => readArchive(bad((c) => { c.objects = c.objects.filter((o) => o.id !== 0); })), /no current music/), "file: a file without the current music is refused");
  const evil = clone(file); const m = evil.objects.find((o) => o.id === 21), raw = Uint8Array.from(atob(m.data), (c) => c.charCodeAt(0)); raw[0] ^= 1;
  m.data = btoa(String.fromCharCode(...raw)); m.crc = bkCrc(raw);
  ok(throwsMsg(() => readArchive(evil), /Object 21: /), "file: a good CRC over a bad pattern object is still refused (content check)");
  const retired = clone(file); retired.objects.push({ id: 2, size: 4, crc: 1, data: "AAAAAA==" });
  ok(throwsMsg(() => readArchive(retired), /Unknown object/), "file: an object id the unit does not list (2) is refused");
  const fel = { format: "lrry-backup", version: 1, firmware: "FM-1 1.6.1", created: "x", objects: [] };
  ok(throwsMsg(() => readArchive(fel), /FM-1 backup of another firmware/), "file: a backup of another firmware is refused (other id meanings)");
}

// ---- restore
const rows = (u) => LRRY_IDS.map((id) => `${id}:${u.objs.has(id) ? bkCrc(u.objs.get(id)) : 0}`).join() + "|" + patchRows(u);
const KEYS = [1000, 1001, 1005, 1064];
{
  const B = new MockUnit({ seed: false });                       // a unit that lost its data
  const rq = (r, o) => B.request(r, o);
  const list = await listUnit(rq, 63);
  const plan = planRestore(archive, list, 63, all);
  ok(same(plan.steps.map((s) => s.key ?? s.id), [...KEYS, ...RESTORE_ORDER]) && plan.excluded.length === 0 && plan.skipped.length === 0 && plan.steps.slice(0, 4).every((s) => s.id === 40 && s.slot === patchSlot(s.key) && s.size >= 20 && s.group === "patches"),
     "plan: all groups, order patches (by slot, id 40 with the slot) -> patterns -> settings -> current music last");
  const wire = []; const prog = [];
  const r = await runRestore(async (q, o) => { if (q[0] === 67) wire.push(q[1].slice(0, 2).join() + (q[1][0] === 0 && q[1][1] === 40 ? ":" + q[1][12] + ":" + q[1].length : "")); return rq(q, o); }, plan, (dn, t) => prog.push(dn / t));
  ok(r.failed === null && r.written.length === 9 && prog.at(-1) === 1, "restore: all 9 objects written (4 patches, 5 others), progress reaches 100 %");
  ok(wire.filter((w) => w.startsWith("0,40")).join() === "0,40:0:13,0,40:1:13,0,40:5:13,0,40:64:13" && wire.indexOf("2,40") < wire.indexOf("0,21") && wire.filter((w) => w === "2,40").length === 4,
     "restore: each patch is begin (13 bytes: 0, 40, size, crc, slot) / data / commit [2, 40]; the slot byte is sent at begin; patches before the patterns");
  const v = await verifyRestore(rq, plan);
  ok(v.differ.length === 0 && v.same.length === 7 && same(v.same.slice(0, 4), KEYS) && same(v.notCompared, [1, 0]), "verify: patches and patterns equal the file (size, CRC, from a fresh list with the pages); settings and music accepted by the unit's check");
  ok(LRRY_IDS.every((id) => B.objs.has(id) === (A.objs.get(id)?.length > 0)) && LRRY_IDS.every((id) => (B.objs.get(id) || nothing).length === (A.objs.get(id) || nothing).length) && patchRows(B) === patchRows(A), "restore: the unit now holds exactly the backed-up objects and patch records");
  const w = B.log.filter((x) => x.startsWith("write ")).map((x) => (x.startsWith("write patch") ? 1000 + +x.slice(12) : +x.slice(6)));
  ok(same(w.slice(0, 4), KEYS) && w.at(-1) === 0 && w.at(-2) === 1 && w.indexOf(21) < w.indexOf(1) && w.indexOf(1064) < w.indexOf(21), "restore: the writes the unit made are in that order");
  const again = planRestore(archive, await listUnit(rq, 63), 63, new Set(["patches"]));
  ok(again.steps.length === 0 && again.skipped.join() === KEYS.join(), "plan: patches the unit already holds (same size and CRC) are skipped, not written again");
}
{   // a restore over a unit with other data: the pattern object is the file's; extra patches on the unit are removed
  const C = new MockUnit(); C.objs.set(22, buildPatternObject(1, { 0: { name: "OLDPAT" } }));
  C.setRecord(9, buildPatchRecord({ name: "MINE ONLY" })); C.setRecord(100, buildPatchRecord({ name: "ALSO MINE" })); C.setRecord(5, buildPatchRecord({ name: "OTHER BELL" }));
  const rq = (r, o) => C.request(r, o);
  const plan = planRestore(archive, await listUnit(rq, 63), 63, all);
  const puts = plan.steps.filter((s) => s.key !== undefined);
  ok(same(puts.map((s) => s.slot), [5, 9, 100]) && same(puts.map((s) => s.size > 0), [true, false, false]) && plan.skipped.join() === "1000,1001,1064" && puts.filter((s) => !s.size).every((s) => s.id === 40 && s.crc === 0 && s.bytes.length === 0),
     "plan: one PUT for the patch that differs (slot 5), one PUT of length 0 for each slot the unit has saved and the file has not (9, 100); the identical ones (0, 1, 64) are skipped");
  const r = await runRestore(rq, plan);
  const v = await verifyRestore(rq, plan);
  ok(r.failed === null && bkCrc(C.objs.get(22)) === bkCrc(A.objs.get(22)) && v.differ.length === 0 && patchRows(C) === patchRows(A) && !C.patches.has(9) && !C.patches.has(100) && C.log.includes("remove patch 9") && C.log.includes("remove patch 100"),
     "restore: the pattern object (never empty) is the file's, patches the file lacks are removed, the unit's saved patches end up exactly the file's, verify equal");
  const none = readArchive(JSON.stringify(objectsToFile([...archive.objects.values()].filter((o) => !isPatchKey(o.id)), info, { patchRecords: true })));
  const pn = planRestore(none, await listUnit(rq, 63), 63, new Set(["patches"]));
  ok(none.hasPatches && pn.steps.length === 4 && pn.steps.every((s) => !s.size), "plan: a file of a unit with no saved patch (patchRecords true) removes every patch of the unit");
}
{   // group selection and honest exclusions
  const D = new MockUnit({ seed: false });
  const rq = (r, o) => D.request(r, o);
  const list = await listUnit(rq, 63);
  const p1 = planRestore(archive, list, 63, new Set(["patches"]));
  ok(same(p1.steps.map((s) => s.key), KEYS), "plan: only the chosen group (patches) is written");
  const p2 = planRestore(archive, list, 3, all);
  ok(p2.excluded.map((e) => e.key).join() === "patches,patterns" && p2.steps.every((s) => s.id < 13) && p2.excluded[0].reason === "this unit's firmware cannot restore patches one at a time (update it first)" && /update/.test(p2.excluded[1].reason),
     "plan: a unit without caps bits 2 and 5: patches (\"cannot restore patches one at a time (update it first)\") and patterns left out, with the reason");
  const p2c = planRestore(archive, list, 31, all);
  ok(p2c.excluded.map((e) => e.key).join() === "patches" && p2c.steps.every((s) => s.key === undefined) && p2c.steps.length === 5, "plan: a unit with caps 31 (everything but bit 5): only the patches are left out");
  const p3 = planRestore(archive, list, null, all);
  ok(p3.excluded.length === 2, "plan: a unit that reported no caps is treated as not able");
  const odd = readArchive(file); odd.objects.get(1).size = 600;
  ok(planRestore(odd, list, 63, new Set(["settings"])).excluded[0]?.reason.includes("another L/RRY version"), "plan: a settings object of another size than the unit's is left out");
  ok(GROUPS[0].key === "patches" && GROUPS[0].dynamic && GROUPS[0].caps === 32 && GROUPS.slice(1).every((g) => !g.dynamic && g.ids.length > 0), "groups: patches is dynamic (caps bit 5), the others keep their ids");
}
{   // errors while writing: reported, the object aborted, nothing after it written, what was written is named
  const E = new MockUnit({ seed: false }); E.fail = { id: 21, op: 1, rc: 4 };
  const rq = (r, o) => E.request(r, o);
  const plan = planRestore(archive, await listUnit(rq, 63), 63, all);
  const r = await runRestore(rq, plan);
  ok(r.failed?.id === 21 && /flash/.test(r.failed.message) && r.written.join() === "1000,1001,1005,1064" && bkCrc(E.objs.get(21)) === bkCrc(new MockUnit({ seed: false }).objs.get(21)) &&   /* (object 21 as it was: a pattern object is never absent) */ bkCrc(E.objs.get(0)) === bkCrc(new MockUnit({ seed: false }).objs.get(0)) && E.staged === null, "restore: a flash error in object 21 stops there, the four patches are named as written, nothing after");
  const P = new MockUnit({ seed: false }); P.fail = { id: 40, op: 2, rc: 4 };
  const rp = await runRestore((r2, o) => P.request(r2, o), planRestore(archive, await listUnit((r2, o) => P.request(r2, o), 63), 63, all));
  ok(rp.failed?.id === 1000 && rp.failed.rc === 4 && rp.written.length === 0 && P.patches.size === 0 && P.staged === null && /patch #01/.test(objectLabel(rp.failed.id)), "restore: a flash error at the commit of the first patch stops there (rc 4, the failed patch named by its key), nothing written");
  const F = new MockUnit({ seed: false });
  const rq2 = (r, o) => F.request(r, o);
  const plan2 = planRestore(archive, await listUnit(rq2, 63), 63, all);
  F.playing = true;
  const r2 = await runRestore(rq2, plan2);
  ok(r2.failed?.rc === 3 && /Stop playback/.test(r2.failed.message) && r2.written.length === 0 && F.objs.size === 5 && F.patches.size === 0, "restore while the unit plays (rc 3): nothing written, the message says stop playback");
  const G = new MockUnit({ seed: false, caps: 3 });                // the page would not offer it; if the unit refuses at begin it is reported, never skipped
  const plan3 = planRestore(archive, await listUnit((r, o) => G.request(r, o)), 7, new Set(["patterns"]));
  const r3 = await runRestore((r, o) => G.request(r, o), plan3);
  ok(r3.failed?.id === 21 && r3.failed.rc === 1 && r3.written.length === 0, "restore: an object the unit refuses at begin (rc 1) is reported as failed, not skipped");
  const Q = new MockUnit({ seed: false, caps: 31 }), pq = planRestore(archive, await listUnit((r, o) => Q.request(r, o)), 63, new Set(["patches"]));
  const rq3 = await runRestore((r, o) => Q.request(r, o), pq);
  ok(rq3.failed?.id === 1000 && rq3.failed.rc === 1 && Q.patches.size === 0, "restore: a patch PUT sent to a unit without caps bit 5 is refused at begin (rc 1) and reported");
  const H = new MockUnit({ seed: false }); H.fail = { id: 22, op: 2, rc: 2 };
  const plan4 = planRestore(archive, await listUnit((r, o) => H.request(r, o), 63), 63, all);
  const r4 = await runRestore((r, o) => H.request(r, o), plan4);
  ok(r4.failed?.id === 22 && r4.written.includes(21) && !r4.written.includes(1) && !r4.written.includes(0) && bkCrc(H.objs.get(0)) === bkCrc(new MockUnit({ seed: false }).objs.get(0)), "restore: the unit refusing a commit (rc 2) stops before the settings and the music");
}
{   // the unit's own rules for PUT 40, over the wire
  const U = new MockUnit({ seed: false }), rq = (r, o) => U.request(r, o), rec = buildPatchRecord({ name: "WIRE" }), crc = bkCrc(rec);
  const begin = (size, c, slot, tail = []) => rq([67, [0, 40, ...bkU32(size), ...bkU32(c), slot, ...tail]]);
  ok((await begin(19, 0, 3))[2] === 1 && (await begin(586, 0, 3))[2] === 1 && (await begin(20, 0, 128))[2] === 1 && (await begin(20, 0, 3, [0]))[2] === 1 && (await rq([67, [0, 40, ...bkU32(20), ...bkU32(0)]]))[2] === 1 && (await begin(rec.length, crc, 3))[2] === 0,
     "PUT 40 begin: a size 1..19 or over 583, a slot over 127 and a request of 12 or 14 bytes answer rc 1; size 20..583 with a slot is accepted");
  await rq([67, [3, 40]]);
  const piece = async (off, n) => rq([67, [1, 40, ...bkU32(off), ...bkPack(rec.subarray(off, off + n))]]);
  await begin(rec.length, crc ^ 1, 3); await piece(0, rec.length);
  ok((await rq([67, [2, 40]]))[2] === 2 && U.patches.size === 0, "PUT 40: a wrong CRC at commit is rc 2, nothing written");
  const junk = rec.slice(); junk[4] &= ~PTF.CB; await begin(junk.length, bkCrc(junk), 3); await rq([67, [1, 40, ...bkU32(0), ...bkPack(junk)]]);
  ok((await rq([67, [2, 40]]))[2] === 2 && U.patches.size === 0, "PUT 40: a record the store would not read (no CB flag) is rc 2 at commit, nothing written");
  await begin(rec.length, crc, 77); await piece(0, rec.length);
  ok((await rq([67, [2, 40]]))[2] === 0 && U.patches.has(77) && same(U.patchBytes(77), rec) && (await rq([67, [2, 40]]))[2] === 5, "PUT 40: a good record goes into the slot of the begin (no slot in its bytes), a second commit is stale (rc 5)");
  U.playing = true;
  ok((await begin(0, 0, 77))[2] === 3, "PUT 40 while playing: rc 3");
  U.playing = false;
  await begin(0, 0, 77);
  ok((await rq([67, [2, 40]]))[2] === 0 && !U.patches.has(77), "PUT 40 of size 0 removes the slot's record (its sound is back)");
  await rq([65, []]);
  const get = (slot, off, n, extra = []) => rq([66, [40, ...bkU32(off), n & 127, n >> 7, slot, ...extra]]);
  U.setRecord(4, rec);
  await rq([65, []]);
  const g1 = await get(4, 0, rec.length);
  ok(g1[0] === 40 && g1[1] === 0 && g1.length === 9 + Math.ceil(rec.length / 7) * 8 - (7 - rec.length % 7) % 7 && (await get(6, 0, 10))[1] === 1 && (await get(200, 0, 10))[1] === 1 && (await get(4, 0, 0))[1] === 1 && (await get(4, 5, rec.length))[1] === 1
     && (await get(4, 0, 10, [0]))[1] === 1 && (await rq([66, [40, ...bkU32(0), 10, 0]]))[1] === 1 && (await get(4, 0, 257))[1] === 1,
     "GET 40: a saved slot answers (the reply has no slot); a slot with no record, a slot over 127, count 0, a count past the end, 10 bytes and 8 bytes requests answer rc 1");
  ok((await rq([66, [6, ...bkU32(0), 10, 0]]))[1] === 1 && (await rq([66, [27, ...bkU32(0), 10, 0]]))[1] === 1 && (await rq([67, [0, 6, ...bkU32(0), ...bkU32(0)]]))[2] === 1 && (await rq([67, [0, 39, ...bkU32(0), ...bkU32(0)]]))[2] === 1,
     "GET and PUT of the old patch chunk ids (6, 27 ...) answer rc 1 on a unit with caps bit 5");
}
{   // verify notices a difference
  const I = new MockUnit({ seed: false });
  const rq = (r, o) => I.request(r, o);
  const plan = planRestore(archive, await listUnit(rq, 63), 63, all);
  await runRestore(rq, plan);
  I.setRecord(5, buildPatchRecord({ name: "SOMEONE ELSE" }));
  I.objs.get(21)[10] ^= 1;
  ok((await verifyRestore(rq, plan)).differ.join() === "1005,21", "verify: an object and a patch that differ from the file are named");
  const rm = planRestore(readArchive(JSON.stringify(objectsToFile([...archive.objects.values()].filter((o) => !isPatchKey(o.id)), info, { patchRecords: true }))), await listUnit(rq, 63), 63, new Set(["patches"]));
  await runRestore(rq, rm);
  I.setRecord(9, buildPatchRecord({ name: "BACK AGAIN" }));
  ok((await verifyRestore(rq, rm)).differ.join() === "" && (await verifyRestore(rq, { ...rm, steps: [{ ...rm.steps[0], slot: 9, key: 1009 }] })).differ.join() === "1009", "verify: a removed patch is checked to be gone");
}
{   // the safety backup: a capture of the unit as it is, readable and restorable
  const J = new MockUnit();
  J.setRecord(9, buildPatchRecord({ name: "MINE ONLY" }));   // (a unit with other data than the file; its pattern objects are never absent, as on the unit)
  const safety = await captureBackup((r, o) => J.request(r, o), info);
  const before = rows(J);
  await runRestore((r, o) => J.request(r, o), planRestore(archive, await listUnit((r, o) => J.request(r, o), 63), 63, all));
  ok(rows(J) !== before && !J.patches.has(9), "safety: the restore changed the unit");
  await runRestore((r, o) => J.request(r, o), planRestore(readArchive(safety), await listUnit((r, o) => J.request(r, o), 63), 63, all));
  ok(rows(J).split(",").slice(2).join() === before.split(",").slice(2).join() && J.patches.has(9), "safety: restoring the safety backup brings back patches and patterns exactly");
}
{   // the whole path of a record with the extension block and End B (32 values): build -> PATCH_RAW write -> read back -> backup -> restore onto a fresh unit -> bytes equal
  const { rawWrite, rawRead } = await import("./editor/librarian.js");
  const { Unit } = await import("./editor/unit.js"), { MockLink } = await import("./editor/mockunit.js");
  const ext = XB_DEFS.map((d, k) => d - 64 + (k < 16 ? 2 : 0)), endb = { amount: 40, values: new Map(Array.from({ length: 32 }, (_, i) => [i < 26 ? i * 4 : 128 + (i - 26), i * 4 - 60])) };
  const rec = buildRecord({ name: "XB + END B", cat: 4, values: storeDefaults().map((v, i) => (i === 60 ? v + 2 : v)), ext, endb });
  ok((rec[4] & PTF.XB) && rec[20] === 94 && parseRecord(rec).endb.values.size === 32, "xblock path: the record has the block (95 bytes: L 94, 16 of the 64 slots off their default as tag 1 pairs, End B tag 4 with 32 values)");
  const src = new MockUnit({ seed: false }), u = new Unit(new MockLink(src)); await u.connect();
  await rawWrite(u, 9, rec);
  const back = await rawRead(u, 9);
  ok(same(back, rec) && same(src.patchBytes(9), rec), "xblock path: PATCH_RAW write on the unit and read back: the bytes are equal");
  const f = await captureBackup((r, o) => src.request(r, o), info), a = readArchive(JSON.stringify(f));
  ok(same(a.objects.get(patchKey(9)).bytes, rec) && a.objects.size === 6 && f.objects.some((o) => o.id === 40 && o.slot === 9 && o.size === rec.length), "xblock path: the backup holds the record bytes under {id: 40, slot: 9}");
  const dst = new MockUnit({ seed: false }), rd = (r, o) => dst.request(r, o);
  const run = await runRestore(rd, planRestore(a, await listUnit(rd, 63), 63, all));
  const v = await verifyRestore(rd, planRestore(a, await listUnit(rd, 63), 63, all));
  ok(run.failed === null && same(dst.patchBytes(9), rec) && v.differ.length === 0 && parseRecord(dst.patchBytes(9)).endb.values.size === 32, "xblock path: restored onto a fresh unit the bytes are equal, End B and all, verify equal");
  const dst2 = new MockUnit({ seed: false }), u2 = new Unit(new MockLink(dst2)); await u2.connect();
  ok(same(await rawRead(u2, 9) ?? new Uint8Array(0), new Uint8Array(0)), "xblock path: (the fresh unit held nothing there before)");
  const mid = new MockUnit({ seed: false }), rm = (r, o) => mid.request(r, o);
  await runRestore(rm, planRestore(a, await listUnit(rm, 63), 63, all));
  const u3 = new Unit(new MockLink(mid)); await u3.connect();
  ok(same(await rawRead(u3, 9), rec), "xblock path: the restored record reads back through PATCH_RAW too");
  const damaged = rec.slice(); damaged[20]++;
  ok(await athrows(() => rawWrite(u, 10, damaged)) && !src.patches.has(10), "xblock path: PATCH_RAW refuses a record whose block length is off by one at commit (nothing written)");
  ok(checkObject(patchKey(9), damaged) !== null && throwsMsg(() => readArchive(JSON.stringify(objectsToFile([...a.objects.values()].map((o) => (o.id === patchKey(9) ? { id: o.id, bytes: damaged } : o)), info))), /Patch #10/), "xblock path: a record whose block length is off by one is refused when a file is read (Patch #10)");
}

// ---- older firmware and older files
{
  const K = new MockUnit({ caps: 3 });                           // 0.2.13: 16 ids (six of them patch chunks), no patterns
  const f13 = await captureBackup((r, o) => K.request(r, o), parseInfo(await K.request([1, []])));
  const a13 = readArchive(f13);
  ok(f13.objects.length === 2 && f13.version === 5 && !a13.objects.has(13) && !a13.hasPatches && !describe(bytesOf(a13)).has.patches && /cannot back up patches/.test(a13.notes[0]),
     "0.2.13 unit: the backup holds settings and music only (no patches: it cannot give them one at a time, and the file says so), ");
  const L = new MockUnit();
  L.setRecord(9, buildPatchRecord({ name: "NEWER ONE" }));
  const p21 = bkCrc(L.objs.get(21)), pr = patchRows(L);
  const plan = planRestore(a13, await listUnit((r2, o) => L.request(r2, o), 63), 63, all);
  const r = await runRestore((r2, o) => L.request(r2, o), plan);
  ok(r.failed === null && plan.excluded.map((e) => e.key).join() === "patches,patterns" && plan.excluded.every((e) => e.reason === "not in this file") && same(r.written, [1, 0]) && bkCrc(L.objs.get(21)) === p21 && patchRows(L) === pr,
     "a 0.2.13 file onto a new unit: settings and music restored; patches and patterns left as they are (a file without patch records never empties the unit's patches)");
}
{   // an id the firmware does not list is refused in a version 5 file
  ok(throwsMsg(() => readArchive(JSON.stringify({ ...clone(file), objects: [...clone(file).objects, { id: 6, size: 0, crc: 0, data: "" }] })), /Unknown object id 6/) && throwsMsg(() => readArchive(JSON.stringify({ ...clone(file), objects: [...clone(file).objects, { id: 39, size: 0, crc: 0, data: "" }] })), /Unknown object id 39/), "file: a version 5 file with an id 6 or 39 is refused");
}
{   // a version 5 file: every refusal about the patches comes before any write
  const bad = (f) => { const c = clone(file); f(c); return c; }, P = (c, slot = 0) => c.objects.find((o) => o.id === 40 && o.slot === slot);
  const rewrite = (c, f, slot = 0) => { const o = P(c, slot), raw = Uint8Array.from(atob(o.data), (x) => x.charCodeAt(0)); f(raw); o.data = btoa(String.fromCharCode(...raw)); o.crc = bkCrc(raw); o.size = raw.length; };
  ok(readArchive(JSON.stringify(file)).objects.size === 9, "file v5: the good file reads (9 objects)");
  ok(throwsMsg(() => readArchive(bad((c) => { c.objects.push(clone(P(c, 1))); P(c, 1).slot = 1; c.objects.at(-1).slot = 1; })), /Patch #02 is in the file twice/), "file v5: a slot listed twice is refused");
  ok(throwsMsg(() => readArchive(bad((c) => { P(c).slot = 128; })), /valid slot/) && throwsMsg(() => readArchive(bad((c) => { delete P(c).slot; })), /valid slot/) && throwsMsg(() => readArchive(bad((c) => { P(c).slot = "1"; })), /valid slot/), "file v5: a patch without a slot, with a slot over 127 or not a number is refused");
  ok(throwsMsg(() => readArchive(bad((c) => { P(c).crc = (P(c).crc ^ 1) >>> 0; })), /Patch #01 failed its checksum/) && throwsMsg(() => readArchive(bad((c) => { P(c).data = P(c).data.slice(0, -4); })), /Patch #01 is damaged/), "file v5: a patch with a wrong CRC or a truncated one is refused, naming the patch");
  ok(throwsMsg(() => readArchive(bad((c) => rewrite(c, (r) => { r[2] = 5; }))), /Patch #01: .*slot and revision/) && throwsMsg(() => readArchive(bad((c) => rewrite(c, (r) => { r[3] = 1; }))), /Patch #01: .*slot and revision/), "file v5: a good CRC over a record with a slot or revision byte is refused (the records of a backup have both 0)");
  ok(throwsMsg(() => readArchive(bad((c) => rewrite(c, (r) => { r[0]++; }))), /Patch #01: damaged patch record/) && throwsMsg(() => readArchive(bad((c) => rewrite(c, (r) => { r[4] &= ~PTF.CB; }))), /damaged patch record/) && throwsMsg(() => readArchive(bad((c) => rewrite(c, (r) => { r[7] = 7; }))), /damaged patch record/)
    , "file v5: a record with a wrong length field, no CB flag or a control character in the name is refused");
  ok(throwsMsg(() => readArchive(bad((c) => rewrite(c, (r) => { /* too short */ }, 0) || (P(c).size = 0, P(c).data = "", P(c).crc = 0))), /Patch #01/) && throwsMsg(() => readArchive(bad((c) => rewrite(c, () => {}, 0) || (() => { const r = new Uint8Array(584); r[0] = 584 & 255; r[1] = 584 >> 8; P(c).data = btoa(String.fromCharCode(...r)); P(c).size = 584; P(c).crc = bkCrc(r); })())), /Patch #01/),
     "file v5: a patch of size 0 or of 584 bytes is refused (only saved patches, 20 to 583 bytes)");
  const xb = readArchive(JSON.stringify(file));
  ok(throwsMsg(() => readArchive(bad((c) => rewrite(c, (r) => { r[4] ^= PTF.XB; }))), /Patch #01/), "file v5: the extension flag that does not match the record (set with no block behind it, or cleared over a block) is refused");
  ok(throwsMsg(() => readArchive(bad((c) => { c.version = 5; c.objects.find((o) => o.id === 40).id = 41; })), /Unknown object id 41/), "file v5: an object id 41 is unknown");
  ok(readArchive(JSON.stringify({ ...clone(file), objects: clone(file).objects.filter((o) => o.id !== 40) })).hasPatches === true && readArchive(JSON.stringify({ ...clone(file), patchRecords: undefined, objects: clone(file).objects.filter((o) => o.id !== 40) })).hasPatches === false, "file v5: patchRecords says a file without patches is the file of a unit with none; without the flag it leaves a unit's patches alone");
  ok(xb.objects.get(1000).size >= 20 && !xb.problems.length, "file v5: (no raw objects in the good file)");
}
{   // the installer's file of a L/RRY unit (lrry-backup v1, the five objects 0, 1, 21..23) is read by the editor
  const html = readFileSync(new URL("./install/index.html", import.meta.url), "utf8");
  const archiveInfo = new Function("parseInfo", html.match(/function archiveInfo\(a\) \{[\s\S]*?\n\}\n/)[0] + "return archiveInfo;")(parseInfoInst);   // the page's own function
  const U = new MockUnit(), link = (r, o) => U.request(r, o);
  const info = archiveInfo(await U.request([1, []]));
  ok(info.supported && info.caps === 63, "installer: archiveInfo accepts a L/RRY unit with song rows 0 and caps 63");
  const v1 = await installerCapture(link, info.version);
  ok(v1.format === "lrry-backup" && v1.version === 1 && readBackup(v1).objects.length === 5, "installer: capture lists the 5 objects and the file reads");
  const a1 = readArchive(v1);
  ok(a1.version === 1 && a1.source === "lrry-backup v1" && a1.objects.size === 5 && !a1.hasPatches, "v1 file (the installer's) is read by the editor: music, settings and the pattern slots, no patches");
  const lone = clone(v1); lone.firmware = "FM-1 1.6.1";
  ok(throwsMsg(() => readArchive(lone), /FM-1 backup of another firmware/), "v1 file of another firmware (without L/RRY) is refused");
  const N = new MockUnit({ seed: false });
  const plan = planRestore(a1, await listUnit((r, o) => N.request(r, o), 63), 63, all);
  ok(plan.excluded.length === 1 && plan.excluded[0].key === "patches" && plan.excluded[0].reason === "not in this file" && same(plan.steps.map((s) => s.id), RESTORE_ORDER), "v1 file: the patches are 'not in this file', everything else restores in order");
  const r = await runRestore((r2, o) => N.request(r2, o), plan), v = await verifyRestore((r2, o) => N.request(r2, o), plan);
  ok(r.failed === null && v.differ.length === 0 && bkCrc(N.objs.get(21)) === bkCrc(U.objs.get(21)), "v1 file: the editor's Restore of the installer's file succeeds and verifies");
  // the installer's own restore onto a fresh unit, then the editor's verify
  const T = new MockUnit({ seed: false });
  await restoreInst((r2, o) => T.request(r2, o), v1);
  ok([0, 1, 21, 22, 23].every((id) => same(T.objs.get(id) || nothing, U.objs.get(id) || nothing)), "installer: after its own restore every object equals the file");
}
{   // the unit of today lists 5 ids (0, 1, 21..23): the installer's capture takes that list
  const N = new MockUnit();
  const f = await installerCapture((r, o) => N.request(r, o), "L/RRY 0.1.0-test1");
  ok(f.objects.length === 5 && same(f.objects.map((o) => o.id), [0, 1, 21, 22, 23]) && readBackup(f).objects.length === 5, "installer: a unit with caps 63 lists 5 ids (0 1 21 22 23): its capture reads them (the patches are the Backup page's: id 40)");
}
ok(/^LRRY-backup-\d{4}-\d\d-\d\d-\d{4}\.json$/.test(fileName("LRRY-backup")), "file name: LRRY-backup-YYYY-MM-DD-HHMM.json");

console.log(fails ? `L/RRY BACKUP WEB TESTS FAILED (${fails})` : "lrry backup web tests passed");
process.exit(fails ? 1 : 0);
